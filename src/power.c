/* tsuchi --powerd: the power and idle daemon.
 *
 * It runs next to the launcher for the whole session (launch_frontend.sh
 * starts it) and keeps working while a game owns the screen, which the
 * launcher cannot: it only reads input, never grabs it.
 *
 *   POWER short      sleep (system.conf power_short: 0 sleep, 1 menu, 2 off)
 *   POWER held 1 s   power menu (in a game: save state, quit, then the menu)
 *   idle             backlight off after screen_off minutes, sleep after
 *                    sleep_after minutes; any input wakes the screen
 *   MENU + VOL+/-    brightness, everywhere (the stock firmware's combo)
 *   VOL+/- in game   volume (the launcher handles them itself otherwise)
 *   MENU alone       RetroArch menu, when hk_menu is "MENU alone"
 *   MENU + SELECT    quick menu: save state, screenshot, quit; the launcher
 *                    then shows its own pause menu (docs/ingame.md)
 *   HDMI cable       switch the output (hdmi=1), see tsuchi-hdmi
 *
 * Sleep follows muOS's suspend.sh (MustardOS/internal script/system/
 * suspend.sh): pause the game over RetroArch's network command port, display
 * and lights off, then /usr/sbin/tsuchi-sleep does audio, Wi-Fi, the RTC
 * alarm for "power off after N hours asleep" and the actual `mem` write. The
 * launcher learns about everything through its FIFO (/tmp/tsuchi.input). */
#define _GNU_SOURCE
#include "tsuchi.h"
#include "paths.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <linux/fb.h>
#include <linux/input.h>

#define MAXD 16
#define LONG_PRESS_MS 1000
#define WAKE_GRACE_MS 1500

static int fds[MAXD], nfd;
static volatile sig_atomic_t reload=1, quit, sleep_req;
static char cfgdir[256];
static uint64_t ms(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000; }
static void on_hup(int s){ (void)s; reload=1; }
static void on_term(int s){ (void)s; quit=1; }
/* SIGUSR1: the launcher's power menu asked for sleep */
static void on_usr1(int s){ (void)s; sleep_req=1; }
/* SIGUSR2: wake from standby (tsuchi-ctl wake, over SSH) */
static volatile sig_atomic_t wake_req;
static void on_usr2(int s){ (void)s; wake_req=1; }
static void plog(const char *fmt,...){
    char p[300]; snprintf(p,sizeof(p),"%s/powerd.log",cfgdir);
    FILE *f=fopen(p,"a"); if(!f) return;
    struct stat st; if(fstat(fileno(f),&st)==0&&st.st_size>256*1024){ fclose(f); f=fopen(p,"w"); if(!f) return; }
    time_t t=time(NULL); struct tm tm; localtime_r(&t,&tm);
    fprintf(f,"%02d:%02d:%02d ",tm.tm_hour,tm.tm_min,tm.tm_sec);
    va_list ap; va_start(ap,fmt); vfprintf(f,fmt,ap); va_end(ap); fputc('\n',f); fclose(f);
}

static void open_inputs(void){
    for(int i=0;i<nfd;i++) close(fds[i]); nfd=0;
    for(int i=0;i<32&&nfd<MAXD;i++){
        char p[32]; snprintf(p,sizeof(p),"/dev/input/event%d",i);
        int fd=open(p,O_RDONLY|O_NONBLOCK|O_CLOEXEC); if(fd<0) continue;
        fds[nfd++]=fd;
    }
}
static void drain(void){
    struct input_event ev[32];
    for(int i=0;i<nfd;i++) while(read(fds[i],ev,sizeof(ev))>0){}
}

/* TS_INGAME holds "<pid>" for RetroArch, "<pid> port" for a port script (the
 * launcher makes the pid a process-group leader). Returns the pid or 0. */
static int game_pid(int *port){
    if(port) *port=0;
    FILE *f=fopen(TS_INGAME,"r"); if(!f) return 0;
    int pid=0; char kind[16]="";
    if(fscanf(f,"%d %15s",&pid,kind)<1) pid=0;
    fclose(f);
    if(pid<=0||kill(pid,0)!=0) return 0;
    if(port) *port=!strcmp(kind,"port");
    return pid;
}
static int in_game(void){ return game_pid(NULL)>0; }
static int in_port(void){ int p=0; return game_pid(&p)>0&&p; }

/* Linux event code of the physical button that drives a logical button
 * (stock ANBERNIC layout, same table as input.c). */
static int phys_evcode(int lb){
    static const int codes[LB_COUNT]={
        BTN_SOUTH, BTN_EAST, BTN_NORTH, BTN_C, BTN_WEST, BTN_Z,
        BTN_SELECT, BTN_START, BTN_TL, BTN_TR
    };
    int p=hw_phys_for(lb);
    return p>=0&&p<LB_COUNT?codes[p]:0;
}


static void tell_launcher(const char *line){
    if(in_game()) return;
    int fd=open(TS_INPUT,O_WRONLY|O_NONBLOCK|O_CLOEXEC); if(fd<0) return;
    char b[96]; int n=snprintf(b,sizeof(b),"%s\n",line);
    if(write(fd,b,(size_t)n)<0){} close(fd);
}



/* Pause the running game for the launcher's quick menu. RetroArch saves the
 * state, takes a screenshot, then quits; the launcher comes back and opens
 * SCR_QUICKMENU. Ports have no state/command surface, so they are ignored. */
static void quickmenu_game(int pid){
    if(sysconf_get(SC_RUMBLE)) hw_rumble(40);
    plog("quick menu: save state + screenshot + quit %d",pid);
    FILE *f=fopen(TS_QUICKMENU,"w"); if(f) fclose(f);
    ra_command("SAVE_STATE",NULL,0); usleep(300000);
    ra_command("SCREENSHOT",NULL,0); usleep(300000);
    ra_command("SAVE_FILES",NULL,0); usleep(200000);
    ra_quit();
    usleep(500000);
    if(kill(-pid,SIGTERM)!=0) kill(pid,SIGTERM);
}

/* ------------------------------------------------------------- display */
static int disp_fd=-1;
static int bl_get(void){
    if(disp_fd<0) disp_fd=open("/dev/disp",O_RDWR|O_CLOEXEC);
    if(disp_fd<0) return -1;
    unsigned long args[4]={0,0,0,0};
    int v=ioctl(disp_fd,0x103,args);          /* DISP_LCD_GET_BRIGHTNESS */
    return v;
}
static void bl_set(int v){
    if(disp_fd<0) disp_fd=open("/dev/disp",O_RDWR|O_CLOEXEC);
    if(disp_fd<0) return;
    unsigned long args[4]={0,(unsigned long)(v<0?0:v>255?255:v),0,0};
    ioctl(disp_fd,0x102,args);                /* DISP_LCD_SET_BRIGHTNESS */
}
static void fb_blank(int on){
    int fd=open("/dev/fb0",O_RDWR|O_CLOEXEC); if(fd<0) return;
    ioctl(fd,FBIOBLANK,on?FB_BLANK_POWERDOWN:FB_BLANK_UNBLANK); close(fd);
}

/* The panel itself, through the display driver's debug interface, as muOS
 * does on the rg H700 boards (script/var/display.sh DISPLAY_WRITE). Each
 * write to start runs the whole panel sequence before returning (~0.9 s). */
#define DISPDBG "/sys/kernel/debug/dispdbg"
#define DISPSYS "/sys/class/disp/disp/attr/sys"
static int wr_str(const char *p,const char *s){
    int fd=open(p,O_WRONLY|O_CLOEXEC); if(fd<0) return -1;
    ssize_t n=write(fd,s,strlen(s)); close(fd); return n<0?-1:0;
}
static int dispdbg(const char *name,const char *cmd,const char *param){
    if(wr_str(DISPDBG "/name",name)||wr_str(DISPDBG "/command",cmd)||wr_str(DISPDBG "/param",param)) return -1;
    return wr_str(DISPDBG "/start","1\n");
}
/* 1: the LCD is the live output ("lcd output" in the driver status), 0: it
 * is off or HDMI has the screen, -1: no status to read */
static int lcd_live(void){
    FILE *f=fopen(DISPSYS,"r"); if(!f) return -1;
    char l[256]; int on=0;
    while(fgets(l,sizeof(l),f)) if(strstr(l,"lcd output")){ on=1; break; }
    fclose(f); return on;
}

static int screen_off, saved_bl=-1;
static void screen_set(int off){
    if(off==screen_off) return;
    if(off){
        saved_bl=bl_get(); if(saved_bl<=0) saved_bl=128;
        FILE *f=fopen(TS_SCREENOFF,"w"); if(f) fclose(f);
        bl_set(0); plog("screen off (backlight %d)",saved_bl);
    } else {
        bl_set(saved_bl>0?saved_bl:128);
        /* the launcher drops keys while this exists: the key that woke the
         * screen must not also press a button */
        usleep(150000); remove(TS_SCREENOFF); plog("screen on");
    }
    screen_off=off;
}

static void step_brightness(int d){
    int v=bl_get(); if(v<0) return;
    v+=d*16; if(v<20)v=20; if(v>255)v=255; bl_set(v);
    char b[40]; snprintf(b,sizeof(b),"brightness=%d",v); tell_launcher(b);
    ra_message("Brightness %d%%", (v-20)*100/235);
    FILE *f=fopen(TS_BRIGHTNESS,"w"); if(f){ fprintf(f,"%d\n",v); fclose(f); }
}
static void step_volume(int d){
    static int vol=-1;
    if(vol<0){ FILE *f=fopen(TS_VOLUME,"r"); if(!f||fscanf(f,"%d",&vol)!=1) vol=70; if(f)fclose(f); }
    vol+=d*5; if(vol<0)vol=0; if(vol>100)vol=100;
    char cmd[120]; snprintf(cmd,sizeof(cmd),"amixer -c 0 sset 'digital volume' %d%% >/dev/null 2>&1",vol);
    if(system(cmd)){}
    ra_message("Volume %d%%", vol);
    FILE *f=fopen(TS_VOLUME,"w"); if(f){ fprintf(f,"%d\n",vol); fclose(f); }
}

static int bat_read(int *pct, int *charging){
    if(pct) *pct=-1;
    if(charging) *charging=0;
    static const char *caps[]={
        "/sys/class/power_supply/axp2202-battery/capacity",
        "/sys/class/power_supply/battery/capacity",
        NULL
    };
    for(int i=0;caps[i];i++){
        FILE *f=fopen(caps[i],"r"); if(!f) continue;
        int v=-1; if(fscanf(f,"%d",&v)!=1) v=-1;
        fclose(f);
        if(v>=0&&v<=100){ if(pct) *pct=v; break; }
    }
    static const char *sts[]={
        "/sys/class/power_supply/axp2202-battery/status",
        "/sys/class/power_supply/battery/status",
        NULL
    };
    for(int i=0;sts[i];i++){
        FILE *f=fopen(sts[i],"r"); if(!f) continue;
        char b[32]=""; if(!fgets(b,sizeof(b),f)) b[0]=0;
        fclose(f);
        if(strstr(b,"Charging")||strstr(b,"Full")){ if(charging) *charging=1; break; }
        if(b[0]) break;
    }
    return (pct && *pct>=0) ? 0 : -1;
}

static int soc_temp_c(void){
    FILE *f=fopen("/sys/class/thermal/thermal_zone0/temp","r");
    if(!f) return -1;
    int v=-1; if(fscanf(f,"%d",&v)!=1) v=-1;
    fclose(f);
    if(v<=0) return -1;
    return v>1000 ? v/1000 : v;
}

/* Live in-game status toast over RetroArch's OSD (MENU + X): clock, battery,
 * charging state, and SoC temperature without needing a display compositor. */
static void show_ingame_status(void){
    time_t now=time(NULL); struct tm tm; localtime_r(&now,&tm);
    char clk[20]="";
    clock_format(tm.tm_hour,tm.tm_min,sysconf_get(SC_HOUR12),clk,sizeof(clk));
    int pct=-1, chg=0;
    bat_read(&pct,&chg);
    int temp=soc_temp_c();
    char msg[96];
    if(pct>=0 && temp>0)
        snprintf(msg,sizeof(msg),"%s  |  Battery %d%%%s  |  %dC",clk,pct,chg?" CHG":"",temp);
    else if(pct>=0)
        snprintf(msg,sizeof(msg),"%s  |  Battery %d%%%s",clk,pct,chg?" CHG":"");
    else
        snprintf(msg,sizeof(msg),"%s",clk);
    ra_message("%s",msg);
}

/* Clamshell lid state on SP models (RG35XX SP, RG34XX SP, RG SP):
 * 1 = closed, 0 = open, -1 = not a clamshell or sensor unavailable.
 * Vendor H700 SP kernels expose hallkey = 0 when closed, 1 when open. */
static int lid_closed(void){
    if(!device_profile()->has_lid) return -1;
    static const char *paths[]={
        "/sys/class/power_supply/axp2202-battery/hallkey",
        "/sys/class/switch/hall/state",
        NULL
    };
    for(int i=0;paths[i];i++){
        FILE *f=fopen(paths[i],"r"); if(!f) continue;
        char b[32]=""; if(!fgets(b,sizeof(b),f)) b[0]=0; fclose(f);
        if(!b[0]) continue;
        int v=atoi(b);
        return (i==0)?(v==0?1:0):(v>0?1:0);
    }
    return -1;
}

/* ---------------------------------------------------------------- sleep */
/* Standby (sleep_mode=0): everything you can see or hear is off, but the
 * system keeps running, so Wi-Fi and SSH stay up and an agent can still
 * reach the device (the Wi-Fi driver has no wake-on-WLAN, so a suspended
 * device cannot answer at all). Any button, lid-open, or `tsuchi-ctl wake`
 * ends it. Returns 3 when the "power off after N hours" deadline ended it. */
static int standby_wait(void){
    FILE *f=fopen(TS_SCREENOFF,"w"); if(f) fclose(f);   /* the launcher drops the waking key */
    f=fopen(TS_STANDBY,"w"); if(f) fclose(f);
    int port=0, pid=game_pid(&port);
    if(pid&&port) kill(-pid,SIGSTOP);     /* a port has no pause command */
    hw_cpu_apply(0);
    drain(); wake_req=0;
    int off_h=sysconf_get(SC_OFF_AFTER_SLEEP), rc=0;
    int lid_prev=lid_closed();
    uint64_t t0=ms(), deadline=off_h>0?t0+(uint64_t)off_h*3600000u:0;
    while(!quit&&!wake_req){
        struct pollfd pf[MAXD]; for(int i=0;i<nfd;i++){ pf[i].fd=fds[i]; pf[i].events=POLLIN; pf[i].revents=0; }
        int key=0;
        if(poll(pf,(nfds_t)nfd,500)>0) for(int i=0;i<nfd;i++){
            if(!(pf[i].revents&POLLIN)) continue;
            struct input_event ev[32]; ssize_t n;
            while((n=read(fds[i],ev,sizeof(ev)))>0)
                for(int k=0;k<(int)(n/(ssize_t)sizeof(ev[0]));k++){
                    if(ev[k].type==EV_KEY&&ev[k].value==1) key=1;
                    else if(ev[k].type==EV_SW&&ev[k].code==SW_LID&&ev[k].value==0) key=1;
                }
        }
        int lid_now=lid_closed();
        if(lid_prev==1&&lid_now==0){ plog("standby: woken by lid open"); key=1; }
        if(lid_now>=0) lid_prev=lid_now;
        if(key) break;
        if(deadline&&ms()>=deadline){
            plog("standby %dh: powering off",off_h);
            if(pid&&!port){
                ra_command("SAVE_FILES",NULL,0); usleep(250000);
                ra_quit(); usleep(400000);
            }
            sync();
            if(system("/usr/sbin/poweroff >/dev/null 2>&1 &")){}
            rc=3; break;
        }
    }
    if(wake_req) plog("standby: woken by tsuchi-ctl");
    wake_req=0;
    hw_cpu_apply(sysconf_get(SC_CPU));
    if(pid&&port&&rc!=3) kill(-pid,SIGCONT);
    remove(TS_STANDBY);
    plog("standby %d s",(int)((ms()-t0)/1000));
    return rc;
}

static uint64_t woke_at;
static void do_sleep(const char *why){
    plog("sleep (%s)",why);
    if(sysconf_get(SC_RUMBLE)) hw_rumble(60);
    int game=in_game()&&!in_port(), unpause=0;
    if(game){
        if(sysconf_get(SC_AUTO_SAVE)){
            ra_command("SAVE_STATE",NULL,0); usleep(350000);
            ra_command("SAVE_FILES",NULL,0); usleep(150000);
        }
        char st[64]=""; ra_command("GET_STATUS",st,sizeof(st));
        if(strstr(st,"PLAYING")){ ra_command("PAUSE_TOGGLE",NULL,0); unpause=1; }
    }
    int standby=sysconf_get(SC_SLEEP_MODE)==0;
    int bl=screen_off?saved_bl:bl_get(); if(bl<=0) bl=128;
    bl_set(0);
    /* Standby keeps the system (and Wi-Fi/SSH) up, so only the backlight
     * needs to go off. Disabling the panel here was the source of wakes that
     * came back black: the vendor kernel re-inits the panel during resume and
     * sometimes leaves it with power on but no picture. Full suspend still
     * takes the panel down, because the kernel will power it off anyway. */
    int panel=0;
    if(!standby){
        fb_blank(1);
        /* Take the panel down ourselves for suspend-to-RAM, as muOS does.
         * Left enabled, the kernel powers it off in its suspend and runs the
         * panel init again in the middle of device resume. */
        panel=lcd_live()==1&&dispdbg("lcd0","disable","0")==0;
    }
    hw_led_off();
    sync();

    if(standby){ if(standby_wait()==3) return; }
    else {
    char env_cfg[300]; snprintf(env_cfg,sizeof(env_cfg),"TSUCHI_CONFIG=%s",cfgdir);
    char env_off[64]; snprintf(env_off,sizeof(env_off),"TSUCHI_OFF_AFTER_H=%d",sysconf_get(SC_OFF_AFTER_SLEEP));
    pid_t pid=fork();
    if(pid==0){
        char *envp[]={env_cfg,env_off,"PATH=/usr/sbin:/usr/bin:/sbin:/bin",NULL};
        if(access("/usr/sbin/tsuchi-sleep",X_OK)==0)
            execle("/bin/sh","sh","/usr/sbin/tsuchi-sleep",(char*)NULL,envp);
        /* an older rootfs without the script: plain suspend-to-RAM */
        int fd=open("/sys/power/state",O_WRONLY); if(fd>=0){ if(write(fd,"mem",3)<0){} close(fd); }
        _exit(0);
    }
    if(pid>0){ int st=0; while(waitpid(pid,&st,0)<0&&errno==EINTR){}
        /* 3: woken by the "power off after N hours" alarm, shutdown is under
         * way; leave the screen dark */
        if(WIFEXITED(st)&&WEXITSTATUS(st)==3){ plog("off after sleep"); return; } }
    }

    /* awake again: panel on (its enable leaves the backlight at 0), then the
     * framebuffer, then the backlight with a nudge, which is muOS's RESUME */
    int live=-1;
    if(panel){
        /* The vendor kernel brings the panel back up by itself in the middle
         * of resume, whether or not it was disabled, so the enable alone did
         * nothing. And that in-resume init does not always take: after a
         * 54 min sleep woken with POWER (22:44 in powerd.log) the screen
         * stayed black with the panel output on, the backlight at 150 and
         * its PWM enabled at the right duty. Run the whole panel sequence
         * again now that every device is back; the backlight is still 0, so
         * nothing flashes. */
        uint64_t t=ms();
        if(!standby&&lcd_live()==1&&dispdbg("lcd0","disable","0")) plog("wake: lcd0 disable failed");
        if(dispdbg("lcd0","enable","0")) plog("wake: lcd0 enable failed");
        for(int i=0;i<20&&(live=lcd_live())==0;i++) usleep(50000);
        plog("wake: panel %s %d ms",standby?"enable":"re-init",(int)(ms()-t));
    }
    fb_blank(0);
    bl_set(bl>8?bl-1:16); usleep(30000); bl_set(bl);   /* nudge: some panels wake dark otherwise */
    {   /* what the hardware says, for a wake that comes back dark: the
         * driver's number alone has always read right */
        char pwm[160]="?"; FILE *f=fopen("/sys/kernel/debug/pwm","r");
        if(f){ char l[160]; while(fgets(l,sizeof(l),f)) if(strstr(l,"(lcd")){
                   char *o=pwm; for(char *p=l;*p&&*p!='\n'&&o<pwm+sizeof(pwm)-1;p++)
                       if(!(*p==' '&&o>pwm&&o[-1]==' ')) *o++=*p;
                   *o=0; break; }
               fclose(f); }
        plog("wake: panel %s, backlight %d, %s",panel?(live==1?"on":"NOT on"):"untouched",bl_get(),pwm);
    }
    screen_off=0; remove(TS_SCREENOFF);
    hw_led_apply(sysconf_get(SC_LED),sysconf_get(SC_LED_BRIGHT),(px_t)sysconf_get(SC_LED_RGB));
    if(unpause) ra_command("PAUSE_TOGGLE",NULL,0);
    tell_launcher("redraw");
    drain();
    woke_at=ms();
    plog("awake");
}

/* A port has no save-state command: ask its whole process group to quit,
 * then make sure (ports leave gptokeyb and friends behind otherwise). */
static void quit_port(int pid){
    plog("power menu from a port: SIGTERM to group %d",pid);
    FILE *f=fopen(TS_POWERMENU,"w"); if(f) fclose(f);
    if(kill(-pid,SIGTERM)!=0) kill(pid,SIGTERM);
    /* Wait on the whole group, not the leader: the leader is the launch
     * shell, which dies at once, so the game got SIGKILL right away and no
     * chance to save. */
    for(int i=0;i<30&&kill(-pid,0)==0;i++) usleep(100000);
    if(kill(-pid,0)==0){ plog("port group %d still alive: SIGKILL",pid); kill(-pid,SIGKILL); }
}

static void power_menu(void){
    if(sysconf_get(SC_RUMBLE)) hw_rumble(40);
    int port=0, pid=game_pid(&port);
    if(pid&&port) quit_port(pid);
    else if(pid){
        /* Leave the game safely, the launcher opens the menu when it is back. */
        plog("power menu from a game: save state + quit");
        FILE *f=fopen(TS_POWERMENU,"w"); if(f) fclose(f);
        ra_command("SAVE_STATE",NULL,0); usleep(700000);
        ra_command("SAVE_FILES",NULL,0); usleep(200000);
        ra_quit();
        usleep(500000);
        if(kill(-pid,SIGTERM)!=0) kill(pid,SIGTERM);
    } else tell_launcher("powermenu");
}

/* ----------------------------------------------------------------- HDMI */
static int hdmi_state(void){
    static const char *paths[]={"/sys/class/extcon/hdmi/cable.0/state","/sys/class/extcon/hdmi/state","/sys/class/switch/hdmi/state",NULL};
    for(int i=0;paths[i];i++){
        FILE *f=fopen(paths[i],"r"); if(!f) continue;
        char b[32]=""; if(!fgets(b,sizeof(b),f)) b[0]=0; fclose(f);
        char *eq=strchr(b,'='); return atoi(eq?eq+1:b)>0;
    }
    return -1;
}
static void hdmi_switch(int on){
    if(access("/usr/sbin/tsuchi-hdmi",X_OK)!=0) return;
    plog("hdmi %s",on?"on":"off");
    char cmd[64]; snprintf(cmd,sizeof(cmd),"/usr/sbin/tsuchi-hdmi %s >/dev/null 2>&1",on?"on":"off");
    if(system(cmd)==0) tell_launcher("display");
}

int powerd_main(const char *config){
    snprintf(cfgdir,sizeof(cfgdir),"%s",config);
    { FILE *f=fopen(TS_POWERD_PID,"r"); int pid=0;
      if(f){ if(fscanf(f,"%d",&pid)!=1)pid=0; fclose(f); }
      if(pid>0&&pid!=getpid()&&kill(pid,0)==0){ fprintf(stderr,"powerd: already running (%d)\n",pid); return 0; } }
    { FILE *f=fopen(TS_POWERD_PID,"w"); if(f){ fprintf(f,"%d\n",getpid()); fclose(f); } }
    signal(SIGHUP,on_hup); signal(SIGUSR1,on_usr1); signal(SIGUSR2,on_usr2); signal(SIGTERM,on_term); signal(SIGINT,on_term); signal(SIGPIPE,SIG_IGN);
    open_inputs();
    /* We are starting fresh with the panel on. A previous daemon that was
     * killed/restarted during screen-off or standby can leave these flags in
     * /tmp; the launcher reads TS_SCREENOFF and would swallow every face-button
     * press until this boot ends. */
    remove(TS_SCREENOFF); remove(TS_STANDBY); screen_off=0;
    plog("powerd start, %d input nodes",nfd);

    uint64_t last_act=ms(), power_down=0, last_scan=ms(), last_hdmi=0, last_lid=0, last_bat=0;
    int long_fired=0, menu_down=0, menu_combo=0, hdmi_last=-2, lid_last=lid_closed();
    int low_warned=0, crit_warned=0;
    long stamp=0;
    while(!quit){
        if(reload||sysconf_stamp(cfgdir)!=stamp){ reload=0; stamp=sysconf_stamp(cfgdir); sysconf_load(cfgdir); }
        struct pollfd pf[MAXD]; for(int i=0;i<nfd;i++){ pf[i].fd=fds[i]; pf[i].events=POLLIN; pf[i].revents=0; }
        int r=poll(pf,(nfds_t)nfd,250);
        uint64_t now=ms();
        if(r>0) for(int i=0;i<nfd;i++){
            if(pf[i].revents&(POLLERR|POLLHUP|POLLNVAL)){ last_scan=0; continue; }
            if(!(pf[i].revents&POLLIN)) continue;
            struct input_event ev[32]; ssize_t n;
            while((n=read(fds[i],ev,sizeof(ev)))>0){
                for(int k=0;k<(int)(n/(ssize_t)sizeof(ev[0]));k++){
                    struct input_event *e=&ev[k];
                    if(e->type==EV_SW && e->code==SW_LID){
                        if(e->value==1 && now-woke_at>=WAKE_GRACE_MS){
                            do_sleep("lid"); last_act=now=ms();
                        } else if(e->value==0 && screen_off){
                            screen_set(0); last_act=now;
                        }
                        continue;
                    }
                    if(e->type==EV_ABS){
                        /* sticks idle around the centre; only count real moves */
                        static int lastv[64];
                        if(e->code<64&&abs(e->value-lastv[e->code])>40){ lastv[e->code]=e->value; last_act=now; if(screen_off) screen_set(0); }
                        continue;
                    }
                    if(e->type!=EV_KEY) continue;
                    last_act=now;
                    if(screen_off&&e->value==1&&e->code!=KEY_POWER){ screen_set(0); continue; }
                    if(e->code==KEY_POWER){
                        if(e->value==1){ power_down=now; long_fired=0; }
                        else if(e->value==0&&power_down){
                            uint64_t held=now-power_down; power_down=0;
                            if(long_fired||now-woke_at<WAKE_GRACE_MS) continue;
                            if(held<LONG_PRESS_MS){
                                int act=sysconf_get(SC_POWER_SHORT);
                                if(screen_off) screen_set(0);
                                else if(act==0) do_sleep("power key");
                                else if(act==1) power_menu();
                                last_act=now=ms();   /* time moved on while asleep */
                            }
                        }
                        continue;
                    }
                    int is_menu=e->code==BTN_TL2||e->code==BTN_MODE||e->code==KEY_MENU;
                    if(is_menu){
                        if(e->value==1){ menu_down=1; menu_combo=0; }
                        else if(e->value==0){
                            /* MENU tapped on its own in a game: RetroArch menu */
                            if(!menu_combo&&in_game()&&!in_port()&&sysconf_get(SC_HK_MENU)==0) ra_command("MENU_TOGGLE",NULL,0);
                            menu_down=0;
                        }
                        continue;
                    }
                    /* MENU + SELECT: hand the game over to the launcher's quick menu */
                    if(e->value==1&&menu_down&&!menu_combo&&!in_port()&&
                       e->code==phys_evcode(LB_SELECT)){
                        int qpid=game_pid(NULL);
                        if(qpid){ menu_combo=1; quickmenu_game(qpid); continue; }
                    }
                    /* MENU + X: live in-game clock, battery & temperature OSD toast */
                    if(e->value==1&&menu_down&&!menu_combo&&in_game()&&!in_port()&&
                       e->code==phys_evcode(LB_X)){
                        menu_combo=1; show_ingame_status(); continue;
                    }
                    if(e->value==1&&menu_down) menu_combo=1;
                    if(e->code==KEY_VOLUMEUP||e->code==KEY_VOLUMEDOWN){
                        if(e->value==0) continue;
                        int d=e->code==KEY_VOLUMEUP?1:-1;
                        if(menu_down) step_brightness(d);
                        else if(in_game()) step_volume(d);
                    }
                }
            }
        }
        if(sleep_req){ sleep_req=0; do_sleep("menu"); last_act=now=ms(); }
        /* Clamshell Hall sensor polling fallback (vendor SP kernels expose hallkey sysfs). */
        if(device_profile()->has_lid && now-last_lid>=500){
            last_lid=now;
            int lc=lid_closed();
            if(lc==1 && lid_last==0 && now-woke_at>=WAKE_GRACE_MS){
                lid_last=1; do_sleep("lid"); last_act=now=ms();
                int after=lid_closed(); if(after>=0) lid_last=after;
            } else if(lc>=0){
                if(lc==0 && lid_last==1 && screen_off) screen_set(0);
                lid_last=lc;
            }
        }
        /* In-game low-battery OSD warning & critical auto-save protection. */
        if(now-last_bat>=30000){
            last_bat=now;
            int pct=-1, chg=0;
            if(in_game()&&!in_port()&&bat_read(&pct,&chg)==0){
                int thr=sysconf_get(SC_LOW_BAT);
                if(chg){
                    low_warned=0; crit_warned=0;
                } else if(pct<=5 && !crit_warned){
                    crit_warned=1; low_warned=1;
                    if(sysconf_get(SC_RUMBLE)) hw_rumble(120);
                    ra_message("Critical battery %d%% - saving state",pct);
                    ra_command("SAVE_STATE",NULL,0);
                    ra_command("SAVE_FILES",NULL,0);
                    plog("critical battery %d%% in game: auto-saved state",pct);
                } else if(thr>0 && pct<=thr && !low_warned){
                    low_warned=1;
                    if(sysconf_get(SC_RUMBLE)) hw_rumble(60);
                    ra_message("Low battery %d%%",pct);
                    plog("low battery %d%% in game",pct);
                } else {
                    if(thr>0 && pct>thr+3) low_warned=0;
                    if(pct>8) crit_warned=0;
                }
            }
        }
        /* long press fires while the key is still held */
        if(power_down&&!long_fired&&now-power_down>=LONG_PRESS_MS&&now-woke_at>=WAKE_GRACE_MS){
            long_fired=1; power_menu(); last_act=ms();
        }
        /* idle */
        int so=sysconf_get(SC_SCREEN_OFF), sl=sysconf_get(SC_SLEEP_AFTER);
        /* Fresh clock: `now` was read before this pass handled its keys, and
         * a sleep in between sets last_act after waking. now-last_act then
         * wrapped (uint64) to ~2^64 ms, past every timeout, so each wake was
         * followed at once by "screen off" + "sleep (idle)": the device
         * seemed not to wake on the first press. */
        now=ms();
        uint64_t idle=now>last_act?now-last_act:0;
        if(so>0&&!screen_off&&idle>=(uint64_t)so*60000) screen_set(1);
        if(sl>0&&idle>=(uint64_t)sl*60000){ do_sleep("idle"); last_act=ms(); }
        /* hot-plugged pads (Bluetooth, USB) */
        if(now-last_scan>10000){ last_scan=now; open_inputs(); }
        /* HDMI */
        if(now-last_hdmi>2000){
            last_hdmi=now;
            int h=hdmi_state();
            if(h>=0&&h!=hdmi_last&&!in_game()){
                if(hdmi_last!=-2||h==1){ if(sysconf_get(SC_HDMI)||h==0) hdmi_switch(h); }
                hdmi_last=h;
            }
        }
    }
    remove(TS_POWERD_PID);
    return 0;
}

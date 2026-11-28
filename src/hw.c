/* Hardware settings: everything system.conf controls that is not drawing.
 *
 * Paths and protocols come from muOS's RG CubeXX device profile
 * (MustardOS/internal device/rgcubexx-h/config) and its tools, which run on
 * the same vendor kernel we boot:
 *   colour temperature  /sys/class/disp/disp/attr/color_temperature (-255..255)
 *   vibration motor     /sys/class/power_supply/axp2202-battery/moto
 *   RGB lights          MCU on /dev/ttyS5, 115200 8N1, power via .../mcu_pwr
 *                       (frame layout from muOS murgb.c, serial backend)
 *   HDMI hot-plug       /sys/class/extcon/hdmi/cable.0/state
 *   CPU                 cpufreq policy (ondemand by default, 288 MHz-1.8 GHz)
 */
#define _GNU_SOURCE
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <termios.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>

static int write_str(const char *path,const char *s){
    int fd=open(path,O_WRONLY|O_CLOEXEC); if(fd<0) return -1;
    ssize_t n=write(fd,s,strlen(s)); close(fd); return n<0?-1:0;
}
static int read_str(const char *path,char *out,int n){
    FILE *f=fopen(path,"r"); if(!f){ out[0]=0; return -1; }
    if(!fgets(out,n,f)) out[0]=0; fclose(f);
    char *nl=strpbrk(out,"\r\n"); if(nl)*nl=0; return 0;
}

/* ------------------------------------------------------------------ CPU */
const char *hw_cpu_name(int m){ static const char *n[]={"省电","均衡","性能"}; return n[m<0?0:m>2?2:m]; }
void hw_cpu_apply(int mode){
    const char *base="/sys/devices/system/cpu/cpufreq/policy0";
    char p[160]; struct stat st;
    if(stat(base,&st)!=0) base="/sys/devices/system/cpu/cpu0/cpufreq";
    char avail[256]="", maxf[32]="", minf[32]="";
    snprintf(p,sizeof(p),"%s/scaling_available_governors",base); read_str(p,avail,sizeof(avail));
    snprintf(p,sizeof(p),"%s/cpuinfo_max_freq",base); read_str(p,maxf,sizeof(maxf));
    snprintf(p,sizeof(p),"%s/cpuinfo_min_freq",base); read_str(p,minf,sizeof(minf));
    const char *gov = mode==2 ? "performance" : mode==0 ? (strstr(avail,"conservative")?"conservative":"ondemand") : "ondemand";
    if(avail[0]&&!strstr(avail,gov)) gov=strstr(avail,"schedutil")?"schedutil":"ondemand";
    snprintf(p,sizeof(p),"%s/scaling_governor",base); write_str(p,gov);
    /* Power saving also caps the clock at ~1 GHz: the emulators that need
     * more (PSP, N64, DC) are exactly the ones a user picks "性能" for. */
    long top=atol(maxf); if(top<=0) return;
    long cap = mode==0 ? (top>1008000?1008000:top) : top;
    char v[32]; snprintf(v,sizeof(v),"%ld",cap);
    snprintf(p,sizeof(p),"%s/scaling_max_freq",base); write_str(p,v);
    (void)minf;
}

/* ------------------------------------------------- colour temperature */
void hw_color_temp_apply(int v){
    if(v<-255)v=-255; if(v>255)v=255;
    char s[16]; snprintf(s,sizeof(s),"%d",v);
    write_str("/sys/class/disp/disp/attr/color_temperature",s);
}

/* ---------------------------------------------------------------- rumble */
void hw_rumble(int ms){
    const char *m="/sys/class/power_supply/axp2202-battery/moto";
    if(access(m,W_OK)!=0) return;
    write_str(m,"1"); usleep(ms*1000); write_str(m,"0");
}

/* ------------------------------------------------------------ RGB lights */
#define LED_TTY "/dev/ttyS5"
#define LED_PWR "/sys/class/power_supply/axp2202-battery/mcu_pwr"
static const uint32_t led_presets[]={0,0,0xFFFFFF,0xFF3030,0x3070FF,0x30E070,0xB050FF,0xFFB040};
const char *hw_led_name(int m){
    static const char *n[]={"关闭","跟随主题","白色","红色","蓝色","绿色","紫色","琥珀"};
    return n[m<0?0:m>=HW_LED_MODES?HW_LED_MODES-1:m];
}
int hw_led_present(void){ return access(LED_TTY,F_OK)==0; }
static void led_send(int bright,uint32_t right,uint32_t left){
    char pw[8]=""; read_str(LED_PWR,pw,sizeof(pw));
    int was_on=pw[0]=='1';
    if(!was_on) write_str(LED_PWR,"1\n");
    int fd=open(LED_TTY,O_WRONLY|O_NOCTTY|O_CLOEXEC); if(fd<0) return;
    struct termios tio;
    if(tcgetattr(fd,&tio)==0){
        cfmakeraw(&tio); cfsetispeed(&tio,B115200); cfsetospeed(&tio,B115200);
        tio.c_cflag|=CLOCAL|CREAD|CS8; tio.c_cflag&=~(PARENB|CSTOPB);
        tcsetattr(fd,TCSANOW,&tio);
    }
    if(!was_on) usleep(300000);          /* the MCU needs a moment after power-up */
    uint8_t buf[51]; int i=0;
    buf[i++]=1; buf[i++]=(uint8_t)(bright<0?0:bright>255?255:bright);
    for(int side=0;side<2;side++){
        uint32_t c=side?left:right;
        for(int k=0;k<8;k++){ buf[i++]=(c>>16)&255; buf[i++]=(c>>8)&255; buf[i++]=c&255; }
    }
    unsigned sum=0; for(int k=0;k<i;k++) sum+=buf[k];
    buf[i++]=(uint8_t)sum;
    if(write(fd,buf,(size_t)i)<0){}
    close(fd);
}
void hw_led_apply(int mode,int bright,px_t accent){
    if(!hw_led_present()) return;
    if(mode<=0||bright<=0){ led_send(0,0,0); write_str(LED_PWR,"0\n"); return; }
    uint32_t c = mode==1 ? (accent&0xffffff) : led_presets[mode<HW_LED_MODES?mode:2];
    led_send(bright,c,c);
}
void hw_led_off(void){ if(hw_led_present()){ led_send(0,0,0); write_str(LED_PWR,"0\n"); } }

/* --------------------------------------------------------------- time */
static const char *zones[]={
    "Asia/Shanghai","Asia/Hong_Kong","Asia/Taipei","Asia/Tokyo","Asia/Seoul",
    "Asia/Singapore","Asia/Bangkok","Asia/Kolkata","Asia/Dubai","Europe/Moscow",
    "Europe/Berlin","Europe/Paris","Europe/London","UTC","America/Sao_Paulo",
    "America/New_York","America/Chicago","America/Denver","America/Los_Angeles",
    "Pacific/Honolulu","Australia/Sydney","Pacific/Auckland",NULL};
static const char *zone_cn[]={
    "北京 / 上海","香港","台北","东京","首尔","新加坡","曼谷","印度","迪拜","莫斯科",
    "柏林","巴黎","伦敦","UTC","圣保罗","纽约","芝加哥","丹佛","洛杉矶","檀香山","悉尼","奥克兰"};
int hw_zone_count(void){ int n=0; while(zones[n])n++; return n; }
const char *hw_zone_label(int i){ return i>=0&&i<hw_zone_count()?zone_cn[i]:"?"; }
const char *hw_zone_id(int i){ return i>=0&&i<hw_zone_count()?zones[i]:"UTC"; }
/* The settings row draws this every frame: look it up once, then remember
 * what we set. */
static int zone_cache=-1;
int hw_zone_current(void){
    if(zone_cache>=0) return zone_cache;
    char z[96]="";
    if(read_str("/data/timezone",z,sizeof(z))!=0||!z[0]){
        FILE *p=popen("timedatectl show -p Timezone --value 2>/dev/null","r");
        if(p){ if(fgets(z,sizeof(z),p)){ char*nl=strpbrk(z,"\r\n"); if(nl)*nl=0; } pclose(p); }
    }
    if(!z[0]) snprintf(z,sizeof(z),"Asia/Shanghai");
    zone_cache=0;
    for(int i=0;zones[i];i++) if(!strcmp(zones[i],z)){ zone_cache=i; break; }
    return zone_cache;
}
int hw_zone_set(int i){
    zone_cache=i;
    char cmd[200]; snprintf(cmd,sizeof(cmd),"timedatectl set-timezone '%s' >/dev/null 2>&1",hw_zone_id(i));
    int rc=system(cmd);
    /* our own process: pick the new zone up for the clock in the header */
    char tz[120]; snprintf(tz,sizeof(tz),":/usr/share/zoneinfo/%s",hw_zone_id(i));
    setenv("TZ",tz,1); tzset();
    return rc;
}
int hw_time_set(const struct tm *t){
    char cmd[200];
    snprintf(cmd,sizeof(cmd),"date -s '%04d-%02d-%02d %02d:%02d:00' >/dev/null 2>&1 && "
             "(hwclock -w -u >/dev/null 2>&1 || hwclock -w >/dev/null 2>&1); "
             "timedatectl set-ntp false >/dev/null 2>&1; true",
             t->tm_year+1900,t->tm_mon+1,t->tm_mday,t->tm_hour,t->tm_min);
    return system(cmd);
}

/* ------------------------------------------------------- button mapping
 * Logical buttons (what the game sees) and the physical button that drives
 * each one, both named by the stock layout. km_* in system.conf hold the
 * physical button for each logical one; ab_swap/xy_swap apply on top. */
static const char *lb_names[LB_COUNT]={"A","B","X","Y","L1","R1","L2","R2","SELECT","START"};
static const char *lb_ra[LB_COUNT]={"a","b","x","y","l","r","l2","r2","select","start"};
/* RetroArch joypad index of each physical button, straight from the stock
 * ANBERNIC-keys profile: a=0 (BTN_SOUTH, the button printed A on the right),
 * b=1 (BTN_EAST), x=3 (BTN_NORTH), y=2 (BTN_C), l=4, r=5, l2=10, r2=11,
 * select=6, start=7. MENU's index is system.conf ra_menu_btn.
 *
 * This table is indexed by the *logical* button when no swap is configured;
 * hw_phys_for() applies A/B and X/Y swaps before the lookup.  Writing a=1
 * here (the old value) reversed A/B in every game while the launcher itself
 * stayed correct. */
static const int lb_ra_btn[LB_COUNT]={0,1,3,2,4,5,10,11,6,7};
const char *hw_lb_name(int lb){ return lb>=0&&lb<LB_COUNT?lb_names[lb]:"?"; }
int hw_phys_for(int lb){
    if(lb<0||lb>=LB_COUNT) return lb;
    int l=lb;
    if(sysconf_get(SC_AB_SWAP)&&(l==LB_A||l==LB_B)) l=l==LB_A?LB_B:LB_A;
    if(sysconf_get(SC_XY_SWAP)&&(l==LB_X||l==LB_Y)) l=l==LB_X?LB_Y:LB_X;
    int p=sysconf_get(SC_KM_A+l);
    return p>=0&&p<LB_COUNT?p:l;
}
/* physical -> logical (first logical button driven by it), -1 if none */
int hw_logical_for(int phys){
    for(int l=0;l<LB_COUNT;l++) if(hw_phys_for(l)==phys) return l;
    return -1;
}

/* Hotkeys inside games: MENU + a button. hk_* hold an option index:
 * 0 = MENU on its own (only for the game menu), 1..LB_COUNT = MENU + that
 * logical button, LB_COUNT+1 = off. */
static const struct { const char *label, *ra; int def; } hks[HK_COUNT]={
    {"游戏菜单","input_menu_toggle_btn",0},
    {"退出游戏","input_exit_emulator_btn",1+LB_START},
    {"即时存档","input_save_state_btn",1+LB_R1},
    {"即时读档","input_load_state_btn",1+LB_L1},
    {"快进","input_toggle_fast_forward_btn",1+LB_R2},
    {"显示帧率","input_fps_toggle_btn",1+LB_Y},
    {"截图","input_screenshot_btn",1+LB_L2},
};
const char *hw_hk_label(int h){ return h>=0&&h<HK_COUNT?hks[h].label:"?"; }
int hw_hk_default(int h){ return h>=0&&h<HK_COUNT?hks[h].def:0; }
void hw_hk_value(int opt,char *out,int n){
    if(opt==0) snprintf(out,n,"%s",tr("单按 MENU"));
    else if(opt>=1&&opt<=LB_COUNT) snprintf(out,n,"MENU + %s",lb_names[opt-1]);
    else snprintf(out,n,"%s",tr("关闭"));
}

/* <config>/retroarch-override.cfg, passed to RetroArch with --appendconfig
 * by play.sh: button mapping, hotkeys, and the network command port the
 * power daemon uses to pause/save before sleep. */
int hw_ra_override_write(const char *config){
    char path[512],tmp[520]; snprintf(path,sizeof(path),"%s/retroarch-override.cfg",config);
    snprintf(tmp,sizeof(tmp),"%s.tmp",path);
    FILE *f=fopen(tmp,"w"); if(!f) return -1;
    fprintf(f,"# Written by the TsuchiOS launcher (Settings > Controls). Edits are overwritten.\n");
    fprintf(f,"network_cmd_enable = \"true\"\nnetwork_cmd_port = \"55355\"\n");
    /* The launcher's game options page previews saves/<rom>.stateN.png. */
    fprintf(f,"savestate_thumbnail_enable = \"true\"\n");
    /* Quick resume: RetroArch writes <rom>.state.auto on exit and, when the
     * user asked for it, loads it at the next start (play.sh also does this
     * one-shot for the game options page). */
    fprintf(f,"savestate_auto_save = \"%s\"\n",sysconf_get(SC_AUTO_SAVE)?"true":"false");
    fprintf(f,"savestate_auto_load = \"%s\"\n",sysconf_get(SC_AUTO_RESUME)?"true":"false");
    for(int l=0;l<LB_COUNT;l++)
        fprintf(f,"input_player1_%s_btn = \"%d\"\n",lb_ra[l],lb_ra_btn[hw_phys_for(l)]);
    fprintf(f,"input_enable_hotkey_btn = \"%d\"\n",sysconf_get(SC_RA_MENU_BTN));
    for(int h=0;h<HK_COUNT;h++){
        int opt=sysconf_get(SC_HK_MENU+h);
        if(opt>=1&&opt<=LB_COUNT) fprintf(f,"%s = \"%d\"\n",hks[h].ra,lb_ra_btn[hw_phys_for(opt-1)]);
        else fprintf(f,"%s = \"nul\"\n",hks[h].ra);   /* MENU alone: the power daemon sends MENU_TOGGLE */
    }
    fprintf(f,"input_state_slot_decrease_btn = \"h0left\"\ninput_state_slot_increase_btn = \"h0right\"\n");
    fclose(f);
    return rename(tmp,path);
}

/* USB: BaseOS starts adbd unless /data/no-adb exists (read at boot). */
void hw_usb_apply(int mode){
    if(mode==1){ FILE *f=fopen("/data/no-adb","w"); if(f) fclose(f); }
    else remove("/data/no-adb");
}

void hw_apply_all(App *a){
    hw_cpu_apply(sysconf_get(SC_CPU));
    hw_color_temp_apply(sysconf_get(SC_COLOR_TEMP));
    /* the light MCU needs ~0.3 s after power-up: not on the boot path */
    sysconf_set(SC_LED_RGB,(int)(theme(a)->accent&0xffffff));
    pid_t p=fork();
    if(p==0){ if(fork()==0){ hw_led_apply(sysconf_get(SC_LED),sysconf_get(SC_LED_BRIGHT),theme(a)->accent); } _exit(0); }
    if(p>0) waitpid(p,NULL,0);
    hw_usb_apply(sysconf_get(SC_USB));
    hw_ra_override_write(a->config);
    sysconf_save(a->config);      /* writes the defaults out on first boot, for the daemon and scripts */
}

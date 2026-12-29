#define _GNU_SOURCE
#include "tsuchi.h"
#include "paths.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <linux/input.h>

/* KEY_MAX on the vendor 4.9 kernel is 0x2ff; App::pressed is sized for it. */
#define KEYCODE_MAX 767
#define MAX_DEV 12

static int fds[MAX_DEV];
static int nfds=0;
static int fifo_fd=-1;
static char fifo_buf[512];
static int fifo_len=0;
static char dev_names[MAX_DEV][64];
static int abs_min_x[MAX_DEV], abs_max_x[MAX_DEV], abs_has_x[MAX_DEV];
static int abs_min_y[MAX_DEV], abs_max_y[MAX_DEV], abs_has_y[MAX_DEV];
static uint8_t logged_unknown[KEYCODE_MAX/8+1];

static void probe_stick_axis(int idx, int fd){
    struct input_absinfo ai;
    abs_has_x[idx] = abs_has_y[idx] = 0;
    if(ioctl(fd, EVIOCGABS(ABS_X), &ai)==0 && ai.maximum > ai.minimum){
        abs_min_x[idx] = ai.minimum; abs_max_x[idx] = ai.maximum; abs_has_x[idx] = 1;
    }
    if(ioctl(fd, EVIOCGABS(ABS_Y), &ai)==0 && ai.maximum > ai.minimum){
        abs_min_y[idx] = ai.minimum; abs_max_y[idx] = ai.maximum; abs_has_y[idx] = 1;
    }
}

static int stick_dir(int val, int minv, int maxv, int cur){
    int mid = minv + (maxv - minv) / 2;
    int half = (maxv - minv) / 2;
    if(half < 16) return 0;
    int d = val - mid;
    int on = (half * 55) / 100;
    int off = (half * 35) / 100;
    if(cur < 0) return (d <= -off) ? -1 : (d >= on ? 1 : 0);
    if(cur > 0) return (d >= off) ? 1 : (d <= -on ? -1 : 0);
    if(d <= -on) return -1;
    if(d >= on) return 1;
    return 0;
}

static const char *code_name(int code){
    switch(code){
        case BTN_SOUTH:return "BTN_SOUTH"; case BTN_EAST:return "BTN_EAST";
        case BTN_C:return "BTN_C"; case BTN_NORTH:return "BTN_NORTH";
        case BTN_WEST:return "BTN_WEST"; case BTN_Z:return "BTN_Z";
        case BTN_TL:return "BTN_TL"; case BTN_TR:return "BTN_TR";
        case BTN_TL2:return "BTN_TL2"; case BTN_TR2:return "BTN_TR2";
        case BTN_SELECT:return "BTN_SELECT"; case BTN_START:return "BTN_START";
        case BTN_MODE:return "BTN_MODE";
        case KEY_UP:return "KEY_UP"; case KEY_DOWN:return "KEY_DOWN";
        case KEY_LEFT:return "KEY_LEFT"; case KEY_RIGHT:return "KEY_RIGHT";
        case KEY_ENTER:return "KEY_ENTER"; case KEY_SPACE:return "KEY_SPACE";
        case KEY_ESC:return "KEY_ESC"; case KEY_BACKSPACE:return "KEY_BACKSPACE";
        case KEY_VOLUMEUP:return "KEY_VOLUMEUP"; case KEY_VOLUMEDOWN:return "KEY_VOLUMEDOWN";
        case KEY_POWER:return "KEY_POWER"; case KEY_MENU:return "KEY_MENU";
        case KEY_HOME:return "KEY_HOME"; case KEY_BACK:return "KEY_BACK";
        default:return "?";
    }
}

static int name_to_key(const char *s){
    if(!strcmp(s,"up"))return K_UP; if(!strcmp(s,"down"))return K_DOWN;
    if(!strcmp(s,"left"))return K_LEFT; if(!strcmp(s,"right"))return K_RIGHT;
    if(!strcmp(s,"a"))return K_A; if(!strcmp(s,"b"))return K_B;
    if(!strcmp(s,"x"))return K_X; if(!strcmp(s,"y"))return K_Y;
    if(!strcmp(s,"l"))return K_L; if(!strcmp(s,"r"))return K_R;
    if(!strcmp(s,"l2"))return K_L2; if(!strcmp(s,"r2"))return K_R2;
    if(!strcmp(s,"start"))return K_START; if(!strcmp(s,"select"))return K_SELECT;
    if(!strcmp(s,"mode"))return K_MODE; if(!strcmp(s,"volup"))return K_VOLUP;
    if(!strcmp(s,"voldown"))return K_VOLDOWN; if(!strcmp(s,"esc"))return K_ESC;
    return 0;
}
/* A command is acknowledged only after the launcher handled it. The file is
 * read by osctl, so a remote agent can tell a lost key from a slow frame. */
static unsigned long fifo_ack_seq;
static void fifo_ack(const char *line){
    int fd=open(TS_ACK,O_WRONLY|O_CREAT|O_TRUNC,0600);
    if(fd<0) return;
    FILE*f=fdopen(fd,"w");
    if(!f){ close(fd); return; }
    fprintf(f,"%lu %s\n",++fifo_ack_seq,line);
    fclose(f);
}
static void fifo_process(App*a){
    for(;;){
        char *nl=memchr(fifo_buf,'\n',fifo_len); if(!nl)break;
        int len=(int)(nl-fifo_buf); char line[128]; if(len>127)len=127;
        memcpy(line,fifo_buf,len); line[len]=0;
        fifo_ack(line);   /* receipt, not completion: launch/open may block */
        /* Remote QA hook: "screen=net" jumps directly to a page (the FIFO is
         * only writable by root, and the device has no touch screen). */
        if(!strncmp(line,"screen=",7)){
            int sc=screen_from_name(line+7);
            if(sc>=0) ui_open_screen(a,sc);
            goto next;
        }
        if(!strncmp(line,"shot=",5)){ ui_screenshot(a,line+5); goto next; }
        if(!strncmp(line,"letter=",7)){ ui_letter_goto(a,line+7); goto next; }
        if(!strcmp(line,"history-clear")){ ui_history_clear(a); goto next; }
        if(!strcmp(line,"hidden-reload")){ ui_hidden_reload(a); goto next; }
        if(!strncmp(line,"launch=",7)){ ui_launch_query(a,line+7); goto next; }
        if(!strncmp(line,"open=",5)){ ui_open_app(a,line+5); goto next; }
        if(!strcmp(line,"state")){ ui_state_write(a); goto next; }
        /* from the power daemon (tsuchi --powerd) */
        if(!strcmp(line,"powermenu")){ ui_power_menu(a); goto next; }
        if(!strcmp(line,"redraw")){ a->dirty=1; a->fade_screen=-1; goto next; }
        if(!strncmp(line,"brightness=",11)){ int v=atoi(line+11); if(v>=20&&v<=255){ a->set.brightness=v; settings_save(a); a->dirty=1; ui_state_write(a); } goto next; }
        if(!strncmp(line,"volume=",7)){ ui_set_volume(a,atoi(line+7)); goto next; }
        if(!strncmp(line,"theme=",6)){ ui_set_theme(a,atoi(line+6)); goto next; }
        if(!strncmp(line,"lang=",5)){ ui_set_lang(a,atoi(line+5)); goto next; }
        if(!strncmp(line,"sort=",5)){ ui_set_sort(a,atoi(line+5)); goto next; }
        if(!strncmp(line,"contrast=",9)){ ui_set_contrast(a,atoi(line+9)); goto next; }
        if(!strncmp(line,"motion=",7)){ ui_set_motion(a,atoi(line+7)); goto next; }
        if(!strncmp(line,"text=",5)){ int on=atoi(line+5)?1:0; sysconf_set(SC_LARGE_TEXT,on); sysconf_save(a->config);
            text_scale_set(a,on?115:100); a->dirty=1; goto next; }
        if(!strcmp(line,"display")){ disp_shutdown(a); if(disp_init(a)==0){ a->fade_screen=-1; a->dirty=1; } goto next; }
        { int key=name_to_key(line); if(key){ ui_key(a,key,1); ui_key(a,key,0); } }
      next:;
        int used=(int)(nl-fifo_buf)+1; memmove(fifo_buf,fifo_buf+used,fifo_len-used); fifo_len-=used;
    }
}

/* Event numbering is not guaranteed across firmwares (BaseOS boots the vendor
 * kernel, but the stock OS and other CFWs can enumerate the nodes in another
 * order), so attach every node and let map_key() ignore the rest. The name is
 * logged because that is the only way to tell, from a card log, which pad the
 * launcher actually opened. */
static void open_devices(void){
    for(int i=0;i<MAX_DEV*2&&nfds<MAX_DEV;i++){
        char path[32]; snprintf(path,sizeof(path),"/dev/input/event%d",i);
        if(access(path,F_OK)!=0)continue;
        int fd=open(path,O_RDONLY|O_NONBLOCK);
        if(fd<0)continue;
        char name[64]={0};
        ioctl(fd,EVIOCGNAME(sizeof(name)-1),name);
        snprintf(dev_names[nfds],sizeof(dev_names[0]),"%s",name[0]?name:"?");
        probe_stick_axis(nfds,fd);
        fprintf(stderr,"input: %s [%s]\n",path,dev_names[nfds]);
        fds[nfds++]=fd;
    }
}

int input_init(App*a){
    a->input_fd=-1; a->hat_x=a->hat_y=0; a->stick_x=a->stick_y=0; memset(a->pressed,0,sizeof(a->pressed));
    nfds=0;
    open_devices();
    unlink(TS_ACK);   /* a restarted launcher starts a fresh receipt */
    mkfifo(TS_INPUT,0600);
    fifo_fd=open(TS_INPUT,O_RDWR|O_NONBLOCK);
    if(fifo_fd>=0&&nfds<MAX_DEV){ fds[nfds++]=fifo_fd; fprintf(stderr,"input fifo: %s\n",TS_INPUT); }
    if(nfds==0){ fprintf(stderr,"no input devices\n"); return -1; }
    a->input_fd=fds[0];
    fprintf(stderr,"input: %d devices\n",nfds);
    return 0;
}
/* Gamepad buttons by their stock-layout name (hw.c LB_*), so the button
 * mapping in 设置 > 控制 can re-route them; -1 for everything else. */
static int pad_button(int code){
    switch(code){
        case BTN_SOUTH: return LB_A;  case BTN_EAST: return LB_B;
        case BTN_C: return LB_Y;      case BTN_NORTH: return LB_X;
        case BTN_WEST: return LB_L1;  case BTN_Z: return LB_R1;
        case BTN_TL: return LB_SELECT; case BTN_TR: return LB_START;
        case BTN_SELECT: return LB_L2; case BTN_START: return LB_R2;
        default: return -1;
    }
}
static int lb_key(int lb){
    switch(lb){
        case LB_A: return K_A; case LB_B: return K_B; case LB_X: return K_X; case LB_Y: return K_Y;
        case LB_L1: return K_L; case LB_R1: return K_R;
        case LB_L2: return K_L2; case LB_R2: return K_R2;
        case LB_SELECT: return K_SELECT; case LB_START: return K_START;
        default: return 0;
    }
}
static int map_key(int code){
    int pb=pad_button(code);
    if(pb>=0){ int l=hw_logical_for(pb); return l>=0?lb_key(l):0; }
    switch(code){
        case BTN_SOUTH: return K_A;
        case BTN_EAST: return K_B;
        /* On the H700 the vendor kernel reports the top face button as BTN_C
         * and the left one as BTN_NORTH, the opposite of what the labels
         * suggest, so X/Y are swapped here to match the printed buttons. */
        case BTN_C: return K_Y;
        case BTN_NORTH: return K_X;
        case BTN_WEST: return K_L;
        case BTN_Z: return K_R;
        case BTN_TL: return K_SELECT;
        case BTN_TR: return K_START;
        case BTN_TL2: return K_MODE;
        case BTN_SELECT: return K_L;
        case BTN_START: return K_R;
        case BTN_MODE: return K_MODE;
        case BTN_DPAD_UP: return K_UP;
        case BTN_DPAD_DOWN: return K_DOWN;
        case BTN_DPAD_LEFT: return K_LEFT;
        case BTN_DPAD_RIGHT: return K_RIGHT;
        case KEY_UP: return K_UP;
        case KEY_DOWN: return K_DOWN;
        case KEY_LEFT: return K_LEFT;
        case KEY_RIGHT: return K_RIGHT;
        case KEY_ENTER: case KEY_SPACE: return K_A;
        case KEY_ESC: case KEY_BACKSPACE: return K_B;
        case KEY_MENU: return K_MODE;
        case KEY_VOLUMEUP: return K_VOLUP;
        case KEY_VOLUMEDOWN: return K_VOLDOWN;
        default: return 0;
    }
}
static void hat_key(App*a,int x,int y,int oldx,int oldy){
    if(oldx!=x){
        if(oldx<0) ui_key(a,K_LEFT,0);
        if(oldx>0) ui_key(a,K_RIGHT,0);
        if(x<0) ui_key(a,K_LEFT,1);
        if(x>0) ui_key(a,K_RIGHT,1);
    }
    if(oldy!=y){
        if(oldy<0) ui_key(a,K_UP,0);
        if(oldy>0) ui_key(a,K_DOWN,0);
        if(y<0) ui_key(a,K_UP,1);
        if(y>0) ui_key(a,K_DOWN,1);
    }
}
/* A game runs from inside a key handler (A -> ui_launch -> run_inline) while
 * the launcher keeps its event nodes open, so the kernel queues every button
 * pressed in the game for us as well. Replaying them afterwards is how quitting
 * a game started it again: the first queued A launched the selected game, whose
 * own A presses queued up for the next round. run_inline calls this once the
 * game is gone: everything queued is dropped, and input_poll stops working
 * through the batch it was in the middle of. The FIFO keeps its lines: those
 * are explicit commands (tsuchi-ctl), not stray presses. */
static unsigned input_gen;
void input_after_game(App*a){
    for(int i=0;i<nfds;i++){
        if(fds[i]==fifo_fd)continue;
        struct input_event junk[32];
        while(read(fds[i],junk,sizeof(junk))>0){}
    }
    memset(a->pressed,0,sizeof(a->pressed));
    a->hat_x=a->hat_y=0; a->stick_x=a->stick_y=0; a->held_key=0;
    input_gen++;
}
void input_poll(App*a,int timeout_ms){
    if(nfds==0){ usleep(timeout_ms*1000); return; }
    struct pollfd pf[MAX_DEV];
    for(int i=0;i<nfds;i++){ pf[i].fd=fds[i]; pf[i].events=POLLIN; pf[i].revents=0; }
    int r=poll(pf,nfds,timeout_ms); if(r<=0)return;
    unsigned gen=input_gen;
    for(int i=0;i<nfds;i++){
        if(input_gen!=gen)return;      /* a game ran: the rest is stale */
        if(!(pf[i].revents&POLLIN))continue;
        if(pf[i].fd==fifo_fd){
            char tmp[128]; ssize_t n=read(fifo_fd,tmp,sizeof(tmp));
            if(n>0){ if(fifo_len+(int)n>=(int)sizeof(fifo_buf))fifo_len=0; memcpy(fifo_buf+fifo_len,tmp,n); fifo_len+=(int)n; fifo_process(a); }
            continue;
        }
        struct input_event ev[32];
        for(;;){
            ssize_t n=read(fds[i],ev,sizeof(ev));
            if(n<=0)break;
            int cnt=(int)(n/sizeof(ev[0]));
            for(int k=0;k<cnt;k++){
                if(input_gen!=gen)return;
                struct input_event *e=&ev[k];
                if(e->type==EV_KEY){
                    if(e->code>KEYCODE_MAX)continue;
                    int key=map_key(e->code);
                    if(!key){
                        if(!(logged_unknown[e->code/8]&(1<<(e->code%8)))){
                            logged_unknown[e->code/8]|=(1<<(e->code%8));
                            fprintf(stderr,"input: unmapped code %d (%s) on %s\n",
                                    e->code,code_name(e->code),dev_names[i]);
                        }
                        continue;
                    }
                    /* The key that turned the screen back on is not a press.
                     * Remove the flag as we drop that one key: if the power
                     * daemon died or was restarted while the screen was off,
                     * the file would otherwise stay behind forever and every
                     * face-button press would be swallowed while the d-pad and
                     * the FIFO kept working. */
                    if(e->value==1&&access(TS_SCREENOFF,F_OK)==0){
                        remove(TS_SCREENOFF);
                        continue;
                    }
                    /* Do not gate a fresh press on the bookkeeping flag: if a
                     * release was ever missed (a game owned the pad, a resume
                     * came back mid-press, a SYN_DROPPED batch), the flag stays
                     * 1 and the next real press is silently ignored -- which
                     * reads exactly like "A/B/X/Y stopped working".  evdev
                     * sends 1 only for a new press and 2 for autorepeat, so
                     * acting on every 1 is safe. */
                    if(e->value==1){
                        a->pressed[e->code]=1;
                        /* Remote diagnosis without rebuilding: `touch
                         * /data/tsuchi/keydebug` and the next presses log the
                         * code, the mapped key and the page it landed on. */
                        if(access("/data/tsuchi/keydebug",F_OK)==0)
                            fprintf(stderr,"input: key code=%d -> key=%d screen=%d apps_sel=%d\n",
                                    e->code,key,(int)a->screen,a->apps_sel);
                        ui_key(a,key,1);
                    } else if(e->value==0){ if(a->pressed[e->code])a->pressed[e->code]=0; ui_key(a,key,0); }
                } else if(e->type==EV_ABS && (e->code==ABS_HAT0X || e->code==ABS_HAT0Y)){
                    int oldx=a->hat_x, oldy=a->hat_y;
                    if(e->code==ABS_HAT0X) a->hat_x=e->value; else a->hat_y=e->value;
                    hat_key(a,a->hat_x,a->hat_y,oldx,oldy);
                } else if(e->type==EV_ABS && e->code==ABS_X && abs_has_x[i]){
                    int oldx=a->stick_x;
                    int nx=stick_dir(e->value,abs_min_x[i],abs_max_x[i],oldx);
                    if(nx!=oldx){ a->stick_x=nx; hat_key(a,a->stick_x,a->stick_y,oldx,a->stick_y); }
                } else if(e->type==EV_ABS && e->code==ABS_Y && abs_has_y[i]){
                    int oldy=a->stick_y;
                    int ny=stick_dir(e->value,abs_min_y[i],abs_max_y[i],oldy);
                    if(ny!=oldy){ a->stick_y=ny; hat_key(a,a->stick_x,a->stick_y,a->stick_x,oldy); }
                }
            }
        }
    }
}

/* --keylog: dump raw events for a few seconds. Run over adb/SSH while the
 * launcher owns the display; both processes can read the same evdev node.
 * This is how a wrong button map is identified without guessing. */
void input_keylog(int seconds){
    int lfds[MAX_DEV], n=0;
    char knames[MAX_DEV][64];
    for(int i=0;i<MAX_DEV*2&&n<MAX_DEV;i++){
        char path[32]; snprintf(path,sizeof(path),"/dev/input/event%d",i);
        if(access(path,F_OK)!=0)continue;
        int fd=open(path,O_RDONLY|O_NONBLOCK);
        if(fd<0)continue;
        char name[64]={0};
        ioctl(fd,EVIOCGNAME(sizeof(name)-1),name);
        snprintf(knames[n],sizeof(knames[0]),"%s",name[0]?name:"?");
        fprintf(stderr,"keylog: %s [%s]\n",path,knames[n]);
        lfds[n++]=fd;
    }
    fprintf(stderr,"keylog: %d devices, %d seconds\n",n,seconds);
    time_t end=time(NULL)+seconds;
    while(time(NULL)<end){
        struct pollfd pf[MAX_DEV];
        for(int i=0;i<n;i++){ pf[i].fd=lfds[i]; pf[i].events=POLLIN; pf[i].revents=0; }
        if(poll(pf,n,250)<=0)continue;
        for(int i=0;i<n;i++){
            if(!(pf[i].revents&POLLIN))continue;
            struct input_event ev[32];
            ssize_t got;
            while((got=read(lfds[i],ev,sizeof(ev)))>0){
                int cnt=(int)(got/sizeof(ev[0]));
                for(int k=0;k<cnt;k++){
                    struct input_event *e=&ev[k];
                    if(e->type!=EV_KEY&&e->type!=EV_ABS)continue;
                    fprintf(stderr,"keylog: %s type=%d code=%d %s value=%d\n",
                            knames[i],e->type,e->code,
                            e->type==EV_KEY?code_name(e->code):"",e->value);
                }
            }
        }
    }
    for(int i=0;i<n;i++)close(lfds[i]);
}

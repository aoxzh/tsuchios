/* About page: OS/kernel/hardware version and the play-time panel. */
#include "tsuchi.h"
#include "ui_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <sys/sysinfo.h>
#include <time.h>

static void release_get(const char*path,const char*key,char*out,int n){
    out[0]=0; FILE*f=fopen(path,"r"); if(!f) return;
    char l[256]; size_t kl=strlen(key);
    while(fgets(l,sizeof(l),f)){
        if(strncmp(l,key,kl)||l[kl]!='=') continue;
        char*v=l+kl+1; size_t m=strcspn(v,"\r\n"); v[m]=0;
        if(m>=2&&v[0]=='"'&&v[m-1]=='"'){ v[m-1]=0; v++; }
        snprintf(out,n,"%s",v); break;
    }
    fclose(f);
}
/* "TsuchiOS 0.4.0 · BaseOS 1.5.3". The build hash is deliberately left to
 * `osctl info`: the info page has one 358 px column and must also stay legible
 * at 115% large text. */
static void os_version(char*out,int n){
    const char *demo=getenv("TSUCHI_DEMO_VERSION");
    if(demo&&*demo){ snprintf(out,n,"%s",demo); return; }
    char v[32],base[32];
    release_get("/etc/os-release","TSUCHIOS_VERSION",v,sizeof(v));
    release_get("/etc/baseos-release","BASEOS_VERSION",base,sizeof(base));
    if(!v[0]){
        if(base[0]) snprintf(out,n,"BaseOS %s",base); else snprintf(out,n,"未知");
        return;
    }
    if(base[0]) snprintf(out,n,"TsuchiOS %s · BaseOS %s",v,base);
    else snprintf(out,n,"TsuchiOS %s",v);
}
static void fmt_dur(unsigned s,char*out,int n){
    unsigned h=s/3600, m=(s%3600)/60;
    if(h) snprintf(out,(size_t)n,tr("%u 时 %02u 分"),h,m); else snprintf(out,(size_t)n,tr("%u 分"),m?m:(s?1:0));
}
static void draw_activity(App*a,Pal p){
    Canvas*c=&a->canvas; const int x=428, w=244;
    fill_round_alpha(c,410,116,282,474,14,p.text,8);
    stroke_round(c,410,116,282,474,14,p.text,20);
    draw_text(a,x,132,18,p.accent,"游戏时长");
    unsigned total=0; int played=0, top[6]; int nt=0;
    if(a->play_secs){
        for(int i=0;i<a->ngames;i++){
            if(!a->play_count[i]) continue;
            total+=a->play_secs[i]; played++;
        }
        /* six passes: most seconds first, ties by library order */
        for(nt=0;nt<6;nt++){
            int best=-1;
            for(int i=0;i<a->ngames;i++){
                if(!a->play_count[i]) continue;
                int used=0; for(int k=0;k<nt;k++) if(top[k]==i){ used=1; break; }
                if(!used&&(best<0||a->play_secs[i]>a->play_secs[best])) best=i;
            }
            if(best<0) break;
            top[nt]=best;
        }
    }
    if(!played){
        draw_text(a,x,176,17,p.dim,"还没有记录");
        draw_text(a,x,206,15,p.dim,"玩过的游戏会出现在这里");
        return;
    }
    char b[64],d[32]; fmt_dur(total,d,sizeof(d));
    draw_text(a,x,168,30,p.text,d);
    snprintf(b,sizeof(b),tr("共 %d 款游戏"),played); draw_text(a,x,210,15,p.dim,b);
    for(int k=0;k<nt;k++){
        int gi=top[k], y=256+k*52;
        fmt_dur(a->play_secs[gi],d,sizeof(d)); int dw=text_width(a,15,d);
        char t[160]; const char*tt=ui_fit_text(a,17,ui_disp_title(&a->games[gi]),w-dw-14,t,sizeof(t));
        draw_text(a,x,y,17,p.text,tt);
        draw_text(a,x+w-dw,y+2,15,p.dim,d);
        /* bar: share of the most played game */
        unsigned mx=a->play_secs[top[0]]?a->play_secs[top[0]]:1;
        int bw=(int)((unsigned long long)a->play_secs[gi]*(unsigned)w/mx); if(bw<4)bw=4;
        fill_round(c,x,y+28,w,4,2,mix(p.text,0,200));
        fill_round(c,x,y+28,bw,4,2,k?mix(p.accent,0,90):p.accent);
    }
}
void ui_draw_info(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_page_header(a,p,tr("关于"),NULL);
    fill_round_alpha(c,28,116,368,474,14,p.text,8);
    stroke_round(c,28,116,368,474,14,p.text,20);
    const DeviceProfile *dp=device_profile();
    char board[64]; snprintf(board,sizeof(board),"%s",dp->model[0]?dp->model:"H700");
    if(!strcmp(board,"H700")){
        FILE*f=fopen("/mnt/vendor/oem/board.ini","r");
        if(f){ if(fgets(board,sizeof(board),f)){ int n=strlen(board); while(n>0&&(board[n-1]=='\n'||board[n-1]=='\r'))board[--n]=0; } fclose(f); }
    }
    struct utsname u; uname(&u); struct sysinfo si; sysinfo(&si);
    /* No popen fallback here: a disconnected info page used to spawn
     * `hostname -I` on every frame. wifi.c refreshes the IP every 10 s. */
    char lines[13][96]; memset(lines,0,sizeof(lines));
    char ver[128]; os_version(ver,sizeof(ver));
    snprintf(lines[0],96,tr("型号: %s"),board);
    snprintf(lines[1],96,tr("系统: %s"),ver);
    snprintf(lines[2],96,tr("内核: %s"),u.release);
    snprintf(lines[3],96,"CPU: Allwinner H700 · 4× Cortex-A53");
    snprintf(lines[4],96,tr("内存: %llu MB 可用"),(unsigned long long)si.freeram*si.mem_unit/1048576ULL);
    snprintf(lines[5],96,tr("电池: %d%%"),a->battery);
    { int pw=a->fb_w>0?a->fb_w:720, ph=a->fb_h>0?a->fb_h:720, sw, sh;
      disp_logical_size(pw,ph,a->fb_rot,&sw,&sh);
      snprintf(lines[6],96,tr("屏幕: %d × %d @ 60Hz"),sw,sh); }
    snprintf(lines[7],96,tr("存储: SD 剩余 %.1f GB"),ui_free_gb("/mnt/sdcard"));
    snprintf(lines[8],96,tr("游戏: %d 款 / %d 机种"),a->ngames,a->nsys);
    snprintf(lines[9],96,tr("封面: %d / %d"),a->covers,a->ngames);
    snprintf(lines[10],96,tr("运行: %ld 小时 %ld 分"),si.uptime/3600,(si.uptime%3600)/60);
    if(a->wifi_ip[0]) snprintf(lines[11],96,"SSH: root@%s",a->wifi_ip);
    else snprintf(lines[11],96,"SSH: %s",tr("未连接"));
    snprintf(lines[12],96,"%s",tr("密码: baseos.conf 的 ssh_password"));
    for(int i=0;i<13;i++){
        /* Split "Label: value" so labels stay subtle while values stand out. */
        int ry=130+i*35;
        char fit[128];
        if(i==12){
            const char *s=ui_fit_text(a,14,lines[i],336,fit,sizeof(fit));
            draw_text(a,44,ry+4,14,p.dim,s);
            continue;
        }
        char *sep=strstr(lines[i],": ");
        if(sep){
            char kbuf[48];
            size_t kl=(size_t)(sep-lines[i]);
            if(kl>=sizeof(kbuf)) kl=sizeof(kbuf)-1;
            memcpy(kbuf,lines[i],kl); kbuf[kl]=0;
            const char *val=sep+2;
            int kw=text_width(a,16,kbuf);
            draw_text(a,44,ry,16,p.dim,kbuf);
            const char *vs=ui_fit_text(a,16,val,336-kw-12,fit,sizeof(fit));
            draw_text_right(a,380,ry,16,p.text,vs);
        } else {
            const char *s=ui_fit_text(a,16,lines[i],336,fit,sizeof(fit));
            draw_text(a,44,ry,16,p.text,s);
        }
    }
    draw_activity(a,p);
    draw_text_center(a,360,614,15,p.accent,tr("作者 @aoxzh · 关注 x.com/aoxzh"));
    static const char *hk[]={"Y","B"};
    static const char *hl[]={"固件检查","返回"};
    ui_footer_hints(a,p,664,hk,hl,2);
}

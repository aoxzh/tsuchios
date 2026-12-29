/* SSH page: status, host address and the change-password flow. All device
 * work goes through the card-side System/ssh-ctl.sh, so the same commands
 * work over SSH, ADB or the UI. */
#include "tsuchi.h"
#include "ui_internal.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* ---------------- SSH page / agent helpers ---------------- */
static int ssh_ctl(App*a,const char*args,char*out,size_t n){
    char path[320],cmd[560];
    ui_system_script(a,"ssh-ctl.sh",path,sizeof(path));
    if(out)out[0]=0;
    snprintf(cmd,sizeof(cmd),(out?"sh '%s' %s 2>/dev/null":"sh '%s' %s >/dev/null 2>&1"),path,args);
    if(!out) return system(cmd);
    FILE*f=popen(cmd,"r"); if(!f)return -1;
    size_t got=fread(out,1,n-1,f); out[got]=0; pclose(f);
    int L=(int)strlen(out); while(L>0&&(out[L-1]=='\n'||out[L-1]=='\r'||out[L-1]==' '))out[--L]=0;
    return 0;
}
/* The stock password is root and the config may not exist yet. Read the
 * system card here, once per refresh, not on every frame. */
static int ssh_password_is_default(void){
    const char*paths[]={"/mnt/system/baseos.conf","/mnt/sdcard/baseos.conf",
                        "/mnt/mmc/baseos.conf","/mnt/tf1/baseos.conf",NULL};
    for(int i=0;paths[i];i++){
        FILE*f=fopen(paths[i],"r"); if(!f) continue;
        char l[256]; int found=0, def=1;
        while(fgets(l,sizeof(l),f)){
            char*p=l; while(*p==' '||*p=='\t')p++;
            if(strncmp(p,"ssh_password",12)) continue;
            char*eq=strchr(p,'='); if(!eq) continue;
            char*v=eq+1; while(*v==' '||*v=='\t')v++;
            int n=(int)strlen(v);
            while(n>0&&(v[n-1]=='\n'||v[n-1]=='\r'||v[n-1]==' '||v[n-1]=='\t'))v[--n]=0;
            found=1; def=(!*v||!strcmp(v,"root")); break;
        }
        fclose(f);
        return found?def:1;
    }
    return 1;
}
void ui_draw_ssh(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    char host[64]="tsuchi";
    const char *dh=getenv("TSUCHI_DEMO_HOST");
    if(dh&&*dh) snprintf(host,sizeof(host),"%s",dh);
    else { gethostname(host,sizeof(host)-1); host[sizeof(host)-1]=0; }
    char sub[160]; snprintf(sub,sizeof(sub),"%s · %s.local%s%s",tr(a->ssh_on?"已开启":"已关闭"),
                            host,a->wifi_ip[0]?" · ":"",a->wifi_ip);
    ui_page_header(a,p,"SSH / 远程",sub);
    const char*labels[3]={"SSH 服务","地址","密码"};
    char v0[32],v1[64],v2[32];
    snprintf(v0,32,"%s",a->ssh_on?tr("开启"):tr("关闭"));
    if(a->wifi_ip[0]) snprintf(v1,64,"root@%s",a->wifi_ip);
    else snprintf(v1,64,"root@%s.local",host);
    snprintf(v2,32,"%s",a->ssh_on?"********":"—");
    const char*vals[3]={v0,v1,v2};
    for(int i=0;i<3;i++){
        int y=148+i*62; int sel=(i==a->ssh_sel);
        if(sel) ui_sel_row(a,28,y,664,52);
        else { fill_round_alpha(c,28,y,664,52,12,p.text,8); }
        draw_text(a,52,y+12,21,sel?p.text:p.dim,labels[i]);
        draw_text_right(a,670,y+13,20,sel?p.text:p.dim,vals[i]);
    }
    fill_round_alpha(c,28,356,664,118,14,p.text,8);
    stroke_round(c,28,356,664,118,14,a->ssh_default?p.accent:p.text,a->ssh_default?70:22);
    draw_text(a,48,374,16,p.dim,"密码来自 TF1 的 baseos.conf（ssh_password）。");
    draw_text(a,48,402,16,p.dim,"X 修改会写回卡一；改完立即生效，无需重启。");
    draw_text(a,48,434,16,a->ssh_default?p.accent:p.dim,
              a->ssh_default?tr("默认密码未修改 · X 修改"):tr("密码已修改"));
    static const char *hk[]={"A","X","B"};
    static const char *hl[]={"开关","改密码","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
void ui_ssh_connect_pass(App*a){
    ui_ssh_set_password(a,a->wifi_pass);
    a->wifi_pass_len=0; a->wifi_pass[0]=0;
    a->screen=SCR_SSH; a->dirty=1;
}
int ui_ssh_toggle(App*a){
    int rc=ssh_ctl(a,a->ssh_on?"off":"on",NULL,0);
    ui_ssh_refresh(a);
    ui_show_toast(a,a->ssh_on?"SSH 已开启":"SSH 已关闭");
    return rc;
}
int ui_ssh_set_password(App*a,const char*pass){
    char q[160],args[200];
    shell_quote(pass,q,sizeof(q));
    snprintf(args,sizeof(args),"pass %s",q);
    int rc=ssh_ctl(a,args,NULL,0);
    if(rc==0) ui_ssh_refresh(a);
    ui_show_toast(a,rc==0?"SSH 密码已更新":"密码更新失败（TF1 不可写？）");
    return rc;
}
void ui_ssh_refresh(App*a){
    char out[32]=""; ssh_ctl(a,"status",out,sizeof(out));
    a->ssh_on=!strncmp(out,"on",2);
    a->ssh_default=ssh_password_is_default();
    a->dirty=1;
}

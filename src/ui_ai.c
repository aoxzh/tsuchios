/* AI control guide and the first-run checklist. Both are pure pages: the
 * actual SSH/network actions are public entry points in their own modules. */
#include "tsuchi.h"
#include "ui_internal.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

static void ai_line(App*a,int x,int y,int size,px_t col,const char*s){ draw_text(a,x,y,size,col,tr(s)); }
void ui_draw_ai(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    char sub[128];
    snprintf(sub,sizeof(sub),"%s · %s",a->ssh_on?tr("SSH 已开启"):tr("SSH 已关闭"),
             a->wifi_ip[0]?a->wifi_ip:"tsuchi.local");
    ui_page_header(a,p,tr("AI 控制"),sub);
    int pg=a->ai_page<0?0:a->ai_page%4;
    if(pg==0){
        draw_text(a,40,138,28,p.text,tr("把这台掌机交给 AI"));
        draw_text(a,40,180,15,p.dim,tr("不用装 App：任何能 SSH 的电脑端 agent 都能控制它。"));
        const char*rows[]={
            "看屏幕、按键、翻页、启动游戏",
            "改设置、亮度、音量、主题、按键",
            "管理合集、收藏、存档、备份",
            "Wi-Fi / 蓝牙 / 休眠 / 唤醒 / 日志",
            "直接跑 shell（root），整个系统都开放",
        };
        for(int i=0;i<5;i++){
            fill_round(c,46,224+i*34,7,7,3,p.accent);
            ai_line(a,66,218+i*34,17,p.text,rows[i]);
        }
        fill_round(c,40,406,640,136,16,rgb(30,31,37)); stroke_round(c,40,406,640,136,16,p.text,40);
        ai_line(a,62,424,14,p.dim,"SSH 入口");
        char b[80]; snprintf(b,sizeof(b),"root@%s",a->wifi_ip[0]?a->wifi_ip:"tsuchi.local");
        draw_text(a,62,448,22,p.text,b);
        ai_line(a,62,482,13,p.dim,"密码在 TF1 卡的 baseos.conf：ssh_password");
        ai_line(a,62,508,13,p.dim,"系统 → SSH / 远程：开关、改密码、看地址");
    } else if(pg==1){
        draw_text(a,40,138,28,p.text,tr("三分钟上手"));
        const char*cmds[]={
            "ssh root@tsuchi.local",
            "osctl doctor                 # 先看状态",
            "osctl ai                     # AI 能力清单",
            "osctl ui screen home",
            "osctl shot /tmp/a.bmp        # 截图",
            "osctl ui launch \"火影\"",
            "osctl settings",
            "osctl collections list",
            "osctl power sleep",
        };
        for(int i=0;i<9;i++) draw_text(a,46,196+i*38,15,i<3?p.accent:p.text,cmds[i]);
        draw_text(a,40,566,13,p.dim,tr("提示：也可以把这些留给 agent，它会自己组合命令。"));
    } else if(pg==2){
        draw_text(a,40,138,28,p.text,tr("让 agent 自己来"));
        draw_text(a,40,180,15,p.dim,tr("把下面任一句直接发给它："));
        const char*asks[]={
            "先 osctl agents 读说明书，再 osctl doctor 看状态",
            "帮我找洛克人并启动",
            "截图看看现在在哪一页",
            "把亮度调到 60%，开夜间色温",
            "建一个“通勤”合集，把最近玩的加进去",
            "看看 /data/os/agent.log 你上次改了什么",
        };
        for(int i=0;i<6;i++){
            fill_round(c,46,222+i*44,7,7,3,p.accent);
            ai_line(a,66,214+i*44,16,p.text,asks[i]);
        }
        ai_line(a,40,522,13,p.dim,"改动会写进 /data/os/agent.log；动系统前先 osctl backup --saves。");
        ai_line(a,40,552,13,p.dim,"规则和边界：osctl agents（不要 fsck/mkfs/dd 卡、不要 rm -rf /mnt）。");
    } else {
        draw_text(a,40,138,28,p.text,tr("MCP 配置"));
        ai_line(a,40,178,13,p.dim,"Claude Desktop / Cursor 里注册一次：");
        const char*js[]={
            "{\"mcpServers\":{\"tsuchi\":{",
            "  \"command\":\"python\",",
            "  \"args\":[\"<repo>/tools/tsuchi-mcp/tsuchi_mcp.py\"],",
            "  \"env\":{\"TSUCHI_HOST\":\"tsuchi.local\"}}}}",
        };
        fill_round(c,34,206,652,116,12,rgb(20,21,26)); stroke_round(c,34,206,652,116,12,p.text,35);
        for(int i=0;i<4;i++) draw_text(a,48,220+i*25,13,p.text,js[i]);
        ai_line(a,40,346,13,p.dim,"工具：doctor info logs screenshot state press go_to");
        ai_line(a,40,372,13,p.dim,"launch open wifi settings collections power backup shell");
        ai_line(a,40,414,13,p.dim,"机器可读清单：osctl ai（JSON） · 说明书：osctl agents");
        ai_line(a,40,456,13,p.dim,"ADB 也能用：adb shell osctl doctor（无需网络）");
        draw_text_center(a,360,520,15,p.accent,tr("先让 agent 读 osctl agents，再让它动手"));
    }
    /* Four-page indicator pills above the footer bar. */
    int dx=360-(18+3*6+3*8)/2;
    for(int i=0;i<4;i++){
        int dw=(i==pg)?18:6;
        if(i==pg) fill_round(c,dx,628,dw,6,3,p.accent);
        else fill_round_alpha(c,dx,628,dw,6,3,p.text,60);
        dx+=dw+8;
    }
    char pn[24]; snprintf(pn,sizeof(pn),"%d / 4",pg+1);
    draw_text_right(a,680,670,15,p.dim,pn);
    if(pg==0){
        static const char *hk0[]={"A","←→","B"};
        static const char *hl0[]={"SSH 设置","翻页","返回"};
        ui_footer_hints(a,p,664,hk0,hl0,3);
    } else {
        static const char *hk[]={"←→","B"};
        static const char *hl[]={"翻页","返回"};
        ui_footer_hints(a,p,664,hk,hl,2);
    }
}
void ui_ai_key(App*a,int key){
    if(key==K_LEFT) a->ai_page=(a->ai_page+3)%4;
    else if(key==K_RIGHT) a->ai_page=(a->ai_page+1)%4;
    else if(key==K_A&&a->ai_page==0){ a->screen=SCR_SSH; ui_ssh_refresh(a); }
    else if(key==K_B) a->screen=SCR_APPS;
    a->dirty=1;
}
/* First-run checklist: the four things that make a new card usable. Shown
 * only when there is no settings.bin yet, so an existing install never sees
 * it again. */
static void setup_done(App*a){
    char p[600]; snprintf(p,sizeof(p),"%s/.setup-done",a->config);
    FILE*f=fopen(p,"w"); if(f){ fprintf(f,"ok\n"); fclose(f); }
    a->screen=SCR_APPS; a->dirty=1;
}
void ui_draw_setup(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_page_header(a,p,tr("首次设置"),tr("第一次开机，先设好这几样"));
    RuntimeInfo rt;
    runtime_probe(NULL, &rt);
    char v[6][64];
    snprintf(v[0],sizeof(v[0]),"%s",a->set.lang?"English":"中文");
    if(a->wifi) snprintf(v[1],sizeof(v[1]),"%s",a->wifi_ssid[0]?a->wifi_ssid:tr("已连接"));
    else if(!device_profile()->has_wifi) snprintf(v[1],sizeof(v[1]),"%s",tr("无内置"));
    else snprintf(v[1],sizeof(v[1]),"%s",tr("未连接"));
    time_t tt=time(NULL); struct tm tm; localtime_r(&tt,&tm);
    v[2][0]=0;
    clock_format(tm.tm_hour,tm.tm_min,sysconf_get(SC_HOUR12),v[2],(int)sizeof(v[2]));
    if(rt.ready) snprintf(v[3],sizeof(v[3]),tr("已就绪 · %d 个核心"),rt.core_count);
    else snprintf(v[3],sizeof(v[3]),"%s",tr("未安装 · 按 A 查看"));
    snprintf(v[4],sizeof(v[4]),tr("%d 款 / %d 机种"),a->ngames,a->nsys);
    snprintf(v[5],sizeof(v[5]),"%s",tr("开始使用"));
    const char*labels[6]={tr("语言"),tr("Wi-Fi"),tr("时间"),tr("模拟器核心"),tr("游戏库"),tr("完成")};
    px_t okc=rgb(78,200,128), warnc=rgb(235,168,72);
    for(int i=0;i<6;i++){
        int y=140+i*66, sel=(i==a->setup_sel);
        if(i==5){
            y+=6;
            fill_round(c,40,y,640,56,14,sel?p.accent:rgb(32,33,40));
            if(!sel) stroke_round(c,40,y,640,56,14,p.accent,120);
            draw_text(a,64,y+14,20,sel?rgb(20,20,24):p.accent,labels[i]);
            draw_text_right(a,652,y+16,18,sel?rgb(20,20,24):p.accent,v[i]);
        } else {
            fill_round(c,40,y,640,54,12,rgb(32,33,40));
            if(sel) ui_sel_row(a,40,y,640,54);
            else stroke_round(c,40,y,640,54,12,p.text,26);
            draw_text(a,64,y+14,20,sel?p.text:p.dim,labels[i]);
            px_t vc=sel?p.text:p.dim;
            if(i==3) vc=rt.ready?okc:warnc;
            draw_text_right(a,634,y+15,17,vc,v[i]);
            draw_text_right(a,660,y+14,18,sel?p.accent:p.dim,"\xE2\x80\xBA");
        }
    }
    draw_text_center(a,360,612,13,p.dim,tr("语言、网络、时间与模拟器状态都可以随时在设置或应用里查看。"));
    static const char *hk[]={"A","B"};
    static const char *hl[]={"打开","完成"};
    ui_footer_hints(a,p,664,hk,hl,2);
}
void ui_setup_key(App*a,int key){
    if(key==K_UP) a->setup_sel=(a->setup_sel+5)%6;
    else if(key==K_DOWN) a->setup_sel=(a->setup_sel+1)%6;
    else if(key==K_A){
        int s=a->setup_sel;
        if(s==0) ui_set_lang(a,!a->set.lang);
        else if(s==1){ a->setup_return=1; ui_net_scan(a); a->screen=SCR_NET; }
        else if(s==2){
            time_t tt=time(NULL); struct tm tm; localtime_r(&tt,&tm);
            a->time_v[0]=tm.tm_year+1900; a->time_v[1]=tm.tm_mon+1; a->time_v[2]=tm.tm_mday;
            a->time_v[3]=tm.tm_hour; a->time_v[4]=tm.tm_min;
            a->setup_return=1; a->time_sel=0; a->screen=SCR_TIME;
        }
        else if(s==3){ ui_cores_open(a, SCR_SETUP); return; }
        else if(s==4) a->screen=SCR_HOME;
        else setup_done(a);
    }
    else if(key==K_B) setup_done(a);
    a->dirty=1;
}

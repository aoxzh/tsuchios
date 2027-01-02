#define _GNU_SOURCE
#include "tsuchi.h"
#include "ui_internal.h"
#include "paths.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdarg.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <errno.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <sys/sysinfo.h>
#include <dirent.h>
#include <signal.h>
#include "stb_image.h"

/* Accessibility: "reduce motion" turns every carousel/fade/slide off. It is
 * read from settings.bin at ui_init and when the setting is toggled. */
static int motion_off;
static void tasks_open(App*a);
static void draw_tasks(App*a);
static void tasks_key(App*a,int key);
static void browse_open(App*a);
static void draw_browse(App*a);
static void browse_key(App*a,int key);
static void pm_open(App*a);
static void bios_open(App*a, int back);
static void added_open(App*a);
static void shots_open(App*a);
static void hidden_open(App*a);
static void draw_hidden(App*a);
static void hidden_key(App*a,int key);
static void library_open(App*a);
static void draw_library(App*a);
static void library_key(App*a,int key);
static void draw_pm(App*a);
static void sfx(App*a,const char*name){ sfx_play(a,name); }
static float anim_eval(Anim*an,double now){
    if(!an->active)return (float)an->to;
    double t=(now-an->start)/an->dur; if(t>=1){ an->active=0; return (float)an->to; }
    double e=1.0-pow(1.0-t,3.0); return (float)(an->from+(an->to-an->from)*e);
}
static void anim_start(Anim*an,float from,float to,double now,double dur){ if(motion_off){ an->from=an->to=to; an->active=0; return; } an->from=from; an->to=to; an->start=now; an->dur=dur; an->active=1; }
/* Move an animation to a new target without losing its current position. */
static void anim_to(Anim*an,float to,double now,double dur){
    if(motion_off){ an->to=to; an->active=0; return; }
    if(!an->active && fabsf((float)an->to-to)<0.5f) return;
    float cur=anim_eval(an,now);
    if(fabsf(cur-to)<0.5f){ an->active=0; an->from=an->to=to; return; }
    anim_start(an,cur,to,now,dur);
}
/* One selected-row treatment for every list page: a soft accent wash, an
 * accent outline and a solid left edge. Settings has its own (animated)
 * version; this keeps System/Net/Bluetooth/Apps/Themes/Books identical. */
/* Thin scrollbar for the list pages that used to give no clue there was
 * anything below the fold. Same look as Settings. */
static int rail_has_recent(App*a){ return a->nrecent>0; }
static int rail_coll_base(App*a){ return rail_has_recent(a)?1:0; }
static int rail_sys_base(App*a){ return rail_coll_base(a)+(a->ncoll>0?a->ncoll:0); }
static int rail_slot(App*a){
    if(a->recent_mode) return 0;
    if(a->coll_mode>=0&&a->ncoll>0) return rail_coll_base(a)+a->coll_mode;
    return a->sys_index+rail_sys_base(a);
}
static int rail_target(App*a){ return 360-(rail_slot(a)*84+42); }
static void apps_scan(App*a);
static void read_bt(App*a);
static void read_stats(App*a){
    char b[128]; int v;
    /* Demo values are for reproducible screenshots and UI tests only; a real
     * device never sets these. */
    const char *db=getenv("TSUCHI_DEMO_BATTERY");
    if(db&&*db) a->battery=atoi(db);
    else {
        static const char *bp[]={"/sys/class/power_supply/axp2202-battery/capacity","/sys/class/power_supply/battery/capacity",NULL};
        for(int i=0;bp[i];i++){
            FILE*f=fopen(bp[i],"r");
            if(f){ if(fscanf(f,"%d",&v)==1) a->battery=v; fclose(f); break; }
        }
    }
    const char *dw=getenv("TSUCHI_DEMO_WIFI");
    if(dw&&*dw){
        a->wifi=1;
        snprintf(a->wifi_ssid,sizeof(a->wifi_ssid),"%s","ExampleNet");
        snprintf(a->wifi_ip,sizeof(a->wifi_ip),"%s","192.0.2.42");
    } else {
        FILE*f=fopen("/sys/class/net/wlan0/operstate","r");
        if(f){ if(fgets(b,sizeof(b),f)){ a->wifi=strncmp(b,"up",2)==0; } fclose(f); }
    }
    read_bt(a);
}
void ui_init(App*a){
    motion_off=a->set.reduce_motion;
    text_scale_set(a, sysconf_get(SC_LARGE_TEXT)?115:100);
    build_bg(a);
    a->row_anim.active=0; a->row_anim.from=a->row_anim.to=0; a->list_top=0;
    a->rail_anim.active=0; a->rail_anim.from=a->rail_anim.to=rail_target(a);
    a->hl_anim.active=0; a->hl_anim.from=a->hl_anim.to=0;
    a->screen=SCR_APPS; a->settings_row=0; a->grid_page=a->sys_index/30; a->grid_sel=a->sys_index;
    a->apps_sel=0; a->apps_anim=0; a->system_sel=0; a->search_len=0; a->search_focus=0; a->search_key=0; a->nresults=0; a->confirm_back=SCR_APPS;
    a->installed_sel=0; a->fade_screen=-1; a->screen_fade=0; a->fade_active=0;
    a->toast[0]=0; a->toast_until=0; a->clock_min=-1; a->battery=0; a->wifi=0; a->last_stat=0;
    a->held_key=0; a->repeat_at=0;
    a->dirty=1;
    read_stats(a); wifi_read_ssid(a);
    apps_scan(a); ui_ssh_refresh(a);
    lang_apply(a);
    a->rail_anim.from=a->rail_anim.to=rail_target(a);
    if(a->list&&a->nlist>0) card_get(a,a->list[a->list_pos]);
}
/* Open a page by Screen id, through the same loader the menu uses. Remote
 * control ("screen=themes", osctl) must not just flip a->screen: pages with
 * their own scan (themes, switcher, scrape, saveshare) would be empty and the
 * others would keep stale selection state. */
void ui_open_screen(App*a,int sc){
    if(!a) return;
    switch(sc){
    case SCR_BT: bt_open(a); a->screen=sc; break;
    case SCR_SSH: ui_ssh_refresh(a); a->screen=sc; break;
    case SCR_BOOKS: ui_books_scan(a); a->screen=sc; break;
    case SCR_SWITCHER: ui_switcher(a); break;
    case SCR_THEMES: ui_themes(a); break;
    case SCR_SCRAPE: ui_scrape(a); break;
    case SCR_QUICKMENU: ui_quickmenu(a); break;
    case SCR_SAVESHARE: ui_saveshare(a); break;
    case SCR_TASKS: tasks_open(a); break;
    case SCR_BROWSE: browse_open(a); break;
    case SCR_PM: pm_open(a); break;
    case SCR_BIOS: bios_open(a, SCR_INSTALLED); break;
    case SCR_ADDED: added_open(a); break;
    case SCR_SHOTS: shots_open(a); break;
    case SCR_HIDDEN: hidden_open(a); break;
    case SCR_LIBRARY: library_open(a); break;
    case SCR_CHEEVOS: ui_cheevos_open(a); break;
    case SCR_CHEATS:
        if(a->list&&a->nlist>0&&a->opt_game<0) a->opt_game=a->list[a->list_pos];
        ui_cheats_open(a); break;
    case SCR_NETPLAY: ui_netplay_open(a); break;
    case SCR_SAVEMGR:
        if(a->list&&a->nlist>0&&(a->opt_game<0||a->opt_game>=a->ngames)) a->opt_game=a->list[a->list_pos];
        ui_savemgr_open(a, SCR_APPS); break;
    case SCR_PLAYLIST: ui_m3u_open(a); break;
    case SCR_PICK: ui_pick_open(a); break;
    case SCR_CORES: ui_cores_open(a, SCR_INSTALLED); break;
    case SCR_GAMEINFO:
        if(a->list&&a->nlist>0){ a->opt_game=a->list[a->list_pos]; ui_game_info(a); }
        else ui_show_toast(a,"没有选中的游戏");
        break;
    case SCR_GAMEOPTS:
        if(a->list&&a->nlist>0) ui_game_options(a);
        else ui_show_toast(a,"没有选中的游戏");
        break;
    case SCR_SETTINGS: a->screen=sc; ui_settings_jump(a,0); break;
    case SCR_AI: a->ai_page=0; a->screen=sc; break;
    case SCR_SETUP: a->setup_sel=0; a->screen=sc; break;
    case SCR_SEARCH:
        a->search_len=0; a->search_query[0]=0; a->nresults=0;
        a->search_focus=0; a->search_key=0; a->screen=sc; break;
    case SCR_INSTALLED: apps_scan(a); a->app_sel=0; a->screen=sc; break;
    case SCR_SYSTEMS: a->grid_sel=a->sys_index; a->grid_page=a->grid_sel/30; a->screen=sc; break;
    case SCR_KEYMAP: a->key_sel=0; a->screen=sc; break;
    case SCR_HOTKEYS: a->hk_sel=0; a->screen=sc; break;
    case SCR_TIME:{
        time_t t=time(NULL); struct tm tm; localtime_r(&t,&tm);
        a->time_v[0]=tm.tm_year+1900; a->time_v[1]=tm.tm_mon+1; a->time_v[2]=tm.tm_mday;
        a->time_v[3]=tm.tm_hour; a->time_v[4]=tm.tm_min; a->time_sel=0;
        a->screen=sc; break; }
    case SCR_POWER: ui_power_menu(a); break;
    case SCR_COLLPICK:
        if(a->list&&a->nlist>0){ a->opt_game=a->list[a->list_pos]; ui_collection_pick(a); }
        else ui_show_toast(a,"没有选中的游戏");
        break;
    case SCR_SYSTEM: a->system_sel=0; a->screen=sc; break;
    default: a->screen=sc; break;
    }
    a->dirty=1;
}
static void draw_rail(App*a,Pal p,double now){
    Canvas*c=&a->canvas; int off=(int)anim_eval(&a->rail_anim,now);
    fill_rect_alpha(c,28,147,SCREEN_W-56,1,p.text,20);
    int base=rail_has_recent(a);
    if(base){
        int x=off+42, sel=a->recent_mode;
        if(x>=-60&&x<=780){
            if(sel){ fill_round_alpha(c,x-38,54,76,74,16,p.accent,18); stroke_round(c,x-38,54,76,74,16,p.accent,165); }
            Icon*ic=icon_get(a,"sm_recent.png"); int sz=sel?58:48; int iy=sel?62:68;
            if(ic) draw_icon(c,ic,x-sz/2,iy,sz,sel?p.text:p.dim,sel?255:130);
            else ui_sys_badge(a,p,x-sz/2,iy,sz,"REC",sel);
            draw_text_center(a,x,131,sel?13:11,sel?p.accent:p.dim,"最近");
        }
    }
    for(int i=0;i<a->ncoll;i++){
        int x=off+(i+base)*84+42; if(x<-60||x>780)continue;
        int sel=(!a->recent_mode&&a->coll_mode==i);
        if(sel){ fill_round_alpha(c,x-38,54,76,74,16,p.accent,18); stroke_round(c,x-38,54,76,74,16,p.accent,165); }
        Icon*ic=icon_get(a,"sm_fav.png"); int sz=sel?58:48; int iy=sel?62:68;
        if(ic) draw_icon(c,ic,x-sz/2,iy,sz,sel?p.text:p.dim,sel?255:130);
        char nm[24]; int nn=(int)strlen(a->coll_name[i]);
        if(nn>12){ nn=12; while(nn>0&&((unsigned char)a->coll_name[i][nn]&0xC0)==0x80)nn--; }
        snprintf(nm,sizeof(nm),"%.*s",nn,a->coll_name[i]);
        draw_text_center(a,x,131,sel?13:11,sel?p.accent:p.dim,nm);
    }
    int sbase=base+a->ncoll;
    for(int i=0;i<a->nsys;i++){
        int x=off+(i+sbase)*84+42; if(x<-60||x>780)continue;
        System*s=&a->systems[i]; int sel=(!a->recent_mode&&a->coll_mode<0&&i==a->sys_index);
        if(sel){ fill_round_alpha(c,x-38,54,76,74,16,p.accent,18); stroke_round(c,x-38,54,76,74,16,p.accent,165); }
        Icon*ic=icon_get(a,s->icon); int sz=sel?58:48; int iy=sel?62:68;
        if(ic) draw_icon(c,ic,x-sz/2,iy,sz,sel?p.text:p.dim,sel?255:130);
        else ui_sys_badge(a,p,x-sz/2,iy,sz,s->id,sel);
        draw_text_center(a,x,131,sel?13:11,sel?p.accent:p.dim,s->id);
    }
}
/* ---------------- game list (home) ----------------
 * Stock firmware layout, done properly: names on the left, the selected
 * game's cover on the right at its own aspect ratio, and no cover at all when
 * the game has none. List positions are in pixels: row_anim scrolls the list,
 * hl_anim glides the highlight; both retarget mid-flight while a key repeats. */
#define BAND_TOP 148
#define BAND_BOT 648
#define PANEL_X 400
#define LIST_BOT (LIST_TOP+LIST_ROWS*ROW_H)
static int list_window(App*a){
    int top=a->list_top, margin=2;
    if(a->list_pos<top+margin) top=a->list_pos-margin;
    if(a->list_pos>top+LIST_ROWS-1-margin) top=a->list_pos-(LIST_ROWS-1-margin);
    int maxtop=a->nlist-LIST_ROWS; if(maxtop<0)maxtop=0;
    if(top>maxtop)top=maxtop; if(top<0)top=0;
    return top;
}
/* Snap the list to list_pos when something other than ui_move changed it
 * (system switch, search, favourites filter, another screen's highlight). */
static void list_sync(App*a){
    int top=list_window(a);
    if(top!=a->list_top || fabsf((float)a->row_anim.to-(float)(top*ROW_H))>0.5f){
        a->list_top=top; a->row_anim.active=0; a->row_anim.from=a->row_anim.to=top*ROW_H;
    }
    float hy=(float)(a->list_pos*ROW_H);
    if(fabsf((float)a->hl_anim.to-hy)>0.5f){ a->hl_anim.active=0; a->hl_anim.from=a->hl_anim.to=hy; }
}
/* Longest prefix of s (whole UTF-8 characters) that fits maxw, with an ellipsis. */
/* Up to two lines: the first breaks at the widest fitting character, the
 * second is ellipsized. Returns the number of lines. */
static int wrap2(App*a,int size,const char*s,int maxw,char l1[192],char l2[192]){
    if(text_width(a,size,s)<=maxw){ snprintf(l1,192,"%s",s); l2[0]=0; return 1; }
    int k=0;
    for(int i=1;s[i-1]&&i<190;i++){
        if(((unsigned char)s[i]&0xC0)==0x80) continue;
        memcpy(l1,s,i); l1[i]=0;
        if(text_width(a,size,l1)>maxw) break;
        k=i;
    }
    if(k<=0) k=1;
    memcpy(l1,s,k); l1[k]=0;
    const char*rest=s+k; while(*rest==' ')rest++;
    char tmp[192]; snprintf(l2,192,"%s",ui_fit_text(a,size,rest,maxw,tmp,sizeof(tmp)));
    return 2;
}
static void restore_bg(App*a,int x,int y,int w,int h){
    Canvas*c=&a->canvas;
    for(int yy=y;yy<y+h;yy++){ if(yy<0||yy>=SCREEN_H)continue;
        memcpy(c->p+(size_t)yy*c->stride+x,a->bg+(size_t)yy*SCREEN_W+x,(size_t)w*sizeof(px_t)); }
}
/* Fade list rows into the background over h pixels (dir +1 down from y0, -1 up). */
static void fade_edge(App*a,int x,int y0,int w,int h,int dir){
    Canvas*c=&a->canvas;
    for(int k=0;k<h;k++){
        int yy=dir>0?y0+k:y0-1-k; if(yy<0||yy>=SCREEN_H)continue;
        int al=255-(k*255/h);
        px_t*row=c->p+(size_t)yy*c->stride; const px_t*bg=a->bg+(size_t)yy*SCREEN_W;
        for(int xx=x;xx<x+w;xx++) row[xx]=mix(row[xx],bg[xx],al);
    }
}
static void draw_cover_panel(App*a,Pal p,Game*g){
    Canvas*c=&a->canvas; int gi=a->list[a->list_pos];
    Card*cd=card_get(a,gi);
    int has=game_has_cover(a,g)&&(cd||!card_settled(a,gi));
    const char*tt=ui_disp_title(g); char l1[192],l2[192];
    System*s=&a->systems[g->sys<(uint32_t)a->nsys?g->sys:0];
    char cnt[48]; snprintf(cnt,sizeof(cnt),"%d / %d",a->list_pos+1,a->nlist);
    int favorited=a->fav&&a->fav[gi];
    char pt[96]; playtime_text(a,gi,pt,sizeof(pt));
    int line2=favorited||a->set.fav_filter||pt[0];
    int ty;
    if(has){
        /* Centre cover + title + meta as one group in the panel, so a
         * landscape cover does not leave a hole above it. */
        int nl=wrap2(a,24,tt,COVER_W,l1,l2);
        int ch=cd?cd->h:225;
        int group=ch+20+nl*32+12+24+(line2?30:0);
        int cy=LIST_TOP+(LIST_ROWS*ROW_H-group)/2; if(cy<LIST_TOP)cy=LIST_TOP;
        if(cd){
            int cx=PANEL_X+(COVER_W-cd->w)/2;
            for(int k=4;k>=1;k--) fill_round_alpha(c,cx-k*2,cy-k*2+8,cd->w+k*4,cd->h+k*4,10+k*2,0,14);
            blit_565_clip(c,cx,cy,cd->w,cd->h,cd->card,cd->w,cd->h,10);
            stroke_round(c,cx,cy,cd->w,cd->h,10,rgb(255,255,255),26);
        } else {
            /* decoding: a quiet placeholder of a typical cover's shape */
            fill_round_alpha(c,PANEL_X,cy,COVER_W,225,10,p.text,10);
        }
        ty=cy+ch+20;
        draw_text(a,PANEL_X,ty,24,p.text,l1);
        if(nl>1) draw_text(a,PANEL_X,ty+32,24,p.text,l2);
        ty+=nl*32+12;
    } else {
        /* No artwork: the stock firmware shows nothing; give the space to the
         * name instead, with the system's icon as a faint mark. */
        Icon*ic=icon_get(a,s->icon);
        if(ic) draw_icon(c,ic,PANEL_X+COVER_W-120,LIST_TOP+40,110,p.text,40);
        ty=LIST_TOP+150;
        fill_round(c,PANEL_X,ty-18,32,3,1,p.accent);
        int nl=wrap2(a,30,tt,COVER_W,l1,l2);
        draw_text(a,PANEL_X,ty,30,p.text,l1);
        if(nl>1) draw_text(a,PANEL_X,ty+40,30,p.text,l2);
        ty+=nl*40+16;
    }
    char let[2]; let[0]=alpha_bucket(tt); let[1]=0;
    int w1=text_width(a,18,s->name), wdot=text_width(a,18,"  \xC2\xB7  "), wl=text_width(a,18,let);
    int x=PANEL_X;
    draw_text(a,x,ty,18,p.accent,s->name); x+=w1;
    draw_text(a,x,ty,18,p.dim,"  \xC2\xB7  "); x+=wdot;
    draw_text(a,x,ty,18,p.accent,let); x+=wl;
    draw_text(a,x,ty,18,p.dim,"  \xC2\xB7  "); x+=wdot;
    draw_text(a,x,ty,18,p.dim,cnt);
    int bx=PANEL_X;
    if(favorited){ draw_text(a,bx,ty+30,17,p.accent,"\xE2\x98\x85 \xE5\xB7\xB2\xE6\x94\xB6\xE8\x97\x8F"); bx+=text_width(a,17,"\xE2\x98\x85 \xE5\xB7\xB2\xE6\x94\xB6\xE8\x97\x8F")+14; }
    if(a->set.fav_filter){ draw_text(a,bx,ty+30,17,p.accent2,"\xE4\xBB\x85\xE6\x94\xB6\xE8\x97\x8F"); bx+=text_width(a,17,"\xE4\xBB\x85\xE6\x94\xB6\xE8\x97\x8F")+14; }
    if(pt[0]) draw_text(a,bx,ty+30,17,p.dim,pt);
}
static void draw_stage(App*a,Pal p,double now){
    Canvas*c=&a->canvas; Game*g=current_game(a);
    if(!g){
        if(a->nsys<=0){
            draw_text_center(a,360,270,26,p.text,"没有找到游戏");
            draw_text_center(a,360,312,17,p.dim,"把 ROM 放进卡里的 Roms/<机种>/ 目录");
            if(a->roms_hint[0]) draw_text_center(a,360,342,15,p.dim,a->roms_hint);
        }
        else if(a->coll_mode>=0){
            draw_text_center(a,360,286,26,p.text,tr("合集是空的"));
            draw_text_center(a,360,326,18,p.dim,tr("游戏页按 X → 合集 加入当前游戏"));
        }
        else if(a->set.fav_filter){
            draw_text_center(a,360,286,26,p.text,"还没有收藏");
            draw_text_center(a,360,326,18,p.dim,"游戏页里按 X → 收藏，或 START → 设置 关闭「只显示收藏」");
        } else {
            draw_text_center(a,360,286,26,p.dim,"暂无游戏");
            draw_text_center(a,360,326,18,p.dim,"这个机种下没有找到 ROM");
        }
        return;
    }
    list_sync(a);
    float scroll=anim_eval(&a->row_anim,now), hl=anim_eval(&a->hl_anim,now);
    /* highlight */
    int hy=LIST_TOP+(int)(hl-scroll);
    ui_sel_row(a,LIST_X,hy+4,LIST_W,ROW_H-8);
    /* rows */
    int first=(int)(scroll/ROW_H)-1; char buf[192];
    for(int i=first;i<=first+LIST_ROWS+2;i++){
        if(i<0||i>=a->nlist)continue;
        int y=LIST_TOP+(int)((float)(i*ROW_H)-scroll);
        if(y<=LIST_TOP-ROW_H||y>=LIST_BOT)continue;
        int gi=a->list[i]; Game*gg=&a->games[gi]; int sel=(i==a->list_pos);
        int fav=a->fav&&a->fav[gi];
        const char*t=ui_fit_text(a,21,ui_disp_title(gg),LIST_W-(fav?62:44),buf,sizeof(buf));
        draw_text(a,LIST_X+20,y+(ROW_H-21)/2-3,21,sel?p.text:p.dim,t);
        if(fav) draw_text_right(a,LIST_X+LIST_W-14,y+(ROW_H-16)/2-2,16,p.accent,"\xE2\x98\x85");
    }
    /* clip the scrolling rows to the list box, then soften its edges */
    restore_bg(a,0,BAND_TOP,LIST_X+LIST_W+16,LIST_TOP-BAND_TOP);
    restore_bg(a,0,LIST_BOT,LIST_X+LIST_W+16,BAND_BOT-LIST_BOT);
    if(scroll>0.5f) fade_edge(a,0,LIST_TOP,LIST_X+LIST_W+16,22,1);
    if((int)scroll/ROW_H+LIST_ROWS<a->nlist) fade_edge(a,0,LIST_BOT,LIST_X+LIST_W+16,22,-1);
    /* scrollbar */
    if(a->nlist>LIST_ROWS){
        int tx=LIST_X+LIST_W+8, ty0=LIST_TOP+6, th=LIST_ROWS*ROW_H-12;
        int thumb=th*LIST_ROWS/a->nlist; if(thumb<28)thumb=28;
        float maxs=(float)((a->nlist-LIST_ROWS)*ROW_H); float f=maxs>0?scroll/maxs:0; if(f<0)f=0; if(f>1)f=1;
        fill_round_alpha(c,tx,ty0,3,th,1,p.text,10);
        fill_round_alpha(c,tx,ty0+(int)((th-thumb)*f),3,thumb,1,p.accent,200);
    }
    draw_cover_panel(a,p,g);
}
static int hint_w(App*a,const char*key,const char*label){ int bw=text_width(a,15,key)+14; if(bw<30)bw=30; return bw+7+text_width(a,16,label); }
void ui_hints(App*a,Pal p,double now){
    (void)now; const char*keys[]={"A","B","X","Y","L/R","L2/R2","SELECT","START"};
    const char*labels[]={"开始","返回","选项","搜索","栏目","A-Z","随机","设置"};
    enum { NH=8, MAXW=696 };
    /* Fit the bar: shrink the gaps, then leave out "B back" (the least
     * needed hint) when a language's labels are too long for 720 px. */
    int skip=-1, gap=16, total=0;
    for(int pass=0;pass<3;pass++){
        if(pass==1) gap=8; if(pass==2) skip=1;
        total=0; int n=0;
        for(int i=0;i<NH;i++){ if(i==skip)continue; total+=hint_w(a,keys[i],labels[i]); n++; }
        total+=gap*(n-1);
        if(total<=MAXW) break;
    }
    int x=360-total/2;
    int y=676;
    for(int i=0;i<NH;i++){
        if(i==skip) continue;
        int bw=text_width(a,15,keys[i])+14; if(bw<30)bw=30;
        fill_round_alpha(&a->canvas,x,y,bw,24,7,p.text,14); stroke_round(&a->canvas,x,y,bw,24,7,p.text,30);
        draw_text_center(a,x+bw/2,y+3,15,p.text,keys[i]);
        draw_text(a,x+bw+7,y+4,16,p.dim,labels[i]);
        x+=hint_w(a,keys[i],labels[i])+gap;
    }
}
void ui_toast(App*a,Pal p,double now){
    if(now>=a->toast_until){ if(a->toast[0]){ a->toast[0]=0; a->dirty=1; } return; }
    double age=now-a->toast_start; if(age<0)age=0;
    double left=a->toast_until-now;
    float t=age<0.13?(float)(age/0.13):1.0f;
    if(left<0.18f){ float f=(float)(left/0.18); if(f<t)t=f; }
    if(motion_off) t=1.0f;
    if(t<0)t=0; if(t>1)t=1;
    int al=(int)(230*t);
    int y=620+(int)((1.0f-t)*8.0f);
    char fit[160];
    const char *msg=ui_fit_text(a,18,a->toast,600,fit,sizeof(fit));
    int tw=text_width(a,18,msg); int w=tw+48; if(w<190)w=190; int x=360-w/2;
    fill_round_alpha(&a->canvas,x,y,w,40,20,rgb(25,26,31),al);
    stroke_round(&a->canvas,x,y,w,40,20,p.accent,(int)(120*t));
    draw_text_center(a,360,y+10,18,mix(p.text,p.dim,(int)(90*(1.0f-t))),msg);
}
static void draw_home(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas; double now=now_sec();
    static int prof=0; static int nf=0; static double acc_bg,acc_rest,acc_all; static int acc_band;
    if(prof==0) prof=getenv("TSUCHI_PROF")?1:-1;
    double t0=now_sec();
    /* While only the card carousel moves, header/rail/hints are identical frame
     * to frame: repaint just the card band instead of the whole 720x720 buffer. */
    int band=((a->row_anim.active||a->hl_anim.active)&&!a->rail_anim.active&&!a->fade_active);
    if(band){
        for(int y=BAND_TOP;y<BAND_BOT;y++) memcpy(c->p+(size_t)y*c->stride,a->bg+(size_t)y*SCREEN_W,SCREEN_W*sizeof(px_t));
        double t1=now_sec();
        draw_stage(a,p,now);
        if(a->toast[0]) ui_toast(a,p,now);
        double t2=now_sec();
        acc_bg+=t1-t0; acc_rest+=t2-t1; acc_all+=t2-t0; acc_band++;
    } else {
        for(int y=0;y<SCREEN_H;y++) memcpy(c->p+(size_t)y*c->stride,a->bg+(size_t)y*SCREEN_W,SCREEN_W*sizeof(px_t));
        double t1=now_sec();
        ui_header(a,p); draw_rail(a,p,now); draw_stage(a,p,now); ui_hints(a,p,now); ui_toast(a,p,now);
        double t2=now_sec();
        acc_bg+=t1-t0; acc_rest+=t2-t1; acc_all+=t2-t0;
    }
    nf++;
    if(prof>0&&nf>=120){
        fprintf(stderr,"prof: total %.2f | bg %.2f rest %.2f | %d/%d banded\n",
            acc_all*1000/nf,acc_bg*1000/nf,acc_rest*1000/nf,acc_band,nf);
        acc_bg=acc_rest=acc_all=0; acc_band=0; nf=0;
    }
}
/* Re-sort the current list but keep the selected game under the cursor. */
static void set_sort(App*a,int mode){
    int gi=(a->list&&a->list_pos>=0&&a->list_pos<a->nlist)?a->list[a->list_pos]:-1;
    a->set.sort=mode; build_list(a);
    for(int k=0;k<a->nlist;k++) if(a->list[k]==gi){ a->list_pos=k; break; }
    a->list_top=a->list_pos-LIST_ROWS/2; if(a->list_top<0)a->list_top=0;
    settings_save(a); a->dirty=1;
}
static void draw_settings(App*a);
static void tasks_open(App*a);
static void draw_tasks(App*a);
static void tasks_key(App*a,int key);
static void draw_keymap(App*a);
static void draw_hotkeys(App*a);
static void draw_time(App*a);
static void draw_power(App*a);
static void settings_key(App*a,int key);
static void keymap_key(App*a,int key);
static void hotkeys_key(App*a,int key);
static void time_key(App*a,int key);
static void power_key(App*a,int key);
static void factory_reset(App*a);
static void open_confirm(App*a,int action,Screen back);
static int set_row_y(int row);
static int set_row_of(int id);
static void draw_grid(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_page_header(a,p,"选择机种",NULL);
    int x0=30,y0=132,cw=110,ch=96; int start=a->grid_page*30;
    for(int j=0;j<30;j++){
        int idx=start+j; if(idx>=a->nsys)break;
        int col=j%6,row=j/6; int x=x0+col*cw,y=y0+row*ch; int sel=(idx==a->grid_sel);
        if(sel){ fill_round_alpha(c,x+2,y+2,cw-8,ch-8,14,p.accent,24); stroke_round(c,x+2,y+2,cw-8,ch-8,14,p.accent,180); }
        else { fill_round_alpha(c,x+2,y+2,cw-8,ch-8,14,p.text,6); }
        System*s=&a->systems[idx]; Icon*ic=icon_get(a,s->icon);
        if(ic) draw_icon(c,ic,x+cw/2-24,y+10,48,sel?p.text:p.dim,sel?255:140);
        else ui_sys_badge(a,p,x+cw/2-24,y+10,48,s->id,sel);
        draw_text_center(a,x+cw/2,y+66,13,sel?p.accent:p.dim,s->id);
    }
    int pages=(a->nsys+29)/30; if(pages<1)pages=1;
    char b[64]; snprintf(b,sizeof(b),tr("第 %d / %d 页"),a->grid_page+1,pages);
    draw_text_center(a,360,632,15,p.dim,b);
    static const char *hk[]={"A","B","←→↑↓","L/R"};
    static const char *hl[]={"选择","返回","移动","翻页"};
    ui_footer_hints(a,p,664,hk,hl,4);
}
static void draw_confirm(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_dim(a,170);
    fill_round_alpha(c,164,264,392,216,26,0,90);
    fill_round(c,170,260,380,210,22,rgb(26,27,32)); stroke_round(c,170,260,380,210,22,p.text,36);
    const char*msg="", *sub="设备会立即执行，请确认已保存游戏进度";
    if(a->confirm_action==1)msg="回到原厂启动器？"; else if(a->confirm_action==2)msg="确定重启设备？";
    else if(a->confirm_action==4){ msg="恢复出厂设置？"; sub="清除设置、Wi-Fi 和按键，保留游戏、存档、收藏"; }
    else if(a->confirm_action==5){ msg="进入 U 盘模式？"; sub="重启后用数据线连电脑；弹出后重启回到系统"; }
    else if(a->confirm_action==6){ msg="清除游玩记录？"; sub="删除最近记录和游戏时长，保留游戏、存档、收藏"; }
    else if(a->confirm_action==7){ msg="启动这款游戏？"; sub="确认后才会开始"; }
    else if(a->confirm_action==8){ msg="恢复这个备份？"; sub="写回设置和密钥。不删游戏和存档"; }
    else if(a->confirm_action==9){ msg="删除这个即时存档？"; sub="只删这一槽和它的缩略图，不删记忆档"; }
    else msg="确定关机？";
    draw_text_center(a,360,284,24,p.text,msg);
    draw_text_center(a,360,326,16,p.dim,sub);
    const char*btns[2]={"取消","确认"};
    for(int i=0;i<2;i++){
        int x=220+i*160,y=386,w=120,h=38; int sel=(a->confirm_sel==i);
        fill_round(c,x,y,w,h,10,sel?p.accent:rgb(36,37,43));
        stroke_round(c,x,y,w,h,10,sel?p.accent:p.text,sel?255:70);
        draw_text_center(a,x+w/2,y+9,18,sel?rgb(20,20,24):p.text,btns[i]);
    }
    draw_text_center(a,360,444,14,p.dim,"←→ 选择   A 确认   B 取消");
}
/* ---------------- home app drawer / system / search ---------------- */
typedef struct { const char *label; const char *icon; int action; } Tile;
/* Home tiles are the launcher's own workflows, not OS plumbing: network,
 * Bluetooth, system info and the reader live under 系统 (or 应用), while the
 * four tiles that make TsuchiOS different -- recent games with auto saves,
 * save sharing, a one-press screenshot and themes -- get the front page. */
static const Tile APP_TILES[12]={
    {"游戏","sm_game.png",0},
    {"最近","sm_recent.png",6},
    {"搜索","sm_search.png",2},
    {"收藏","sm_fav.png",3},
    {"机种","sm_systems.png",1},
    {"存档","sm_files.png",7},
    {"截图","ap_image.png",8},
    {"详情","sm_info.png",9},
    {"应用","sm_apps.png",12},
    {"设置","sm_settings.png",4},
    {"系统","sm_system.png",5},
    {"电源","sm_power.png",11},
};
#define APP_TILE_N ((int)(sizeof(APP_TILES)/sizeof(APP_TILES[0])))
/* ---------------- apps: built-ins + discovered launch.sh folders --------- */
static void app_add(App*a,const char*name,const char*sub,const char*run,const char*icon){
    if(a->app_count>=48)return;
    int i=a->app_count++;
    snprintf(a->app_name[i],40,"%s",name);
    snprintf(a->app_sub[i],64,"%s",sub);
    snprintf(a->app_run[i],256,"%s",run);
    snprintf(a->app_icon[i],32,"%s",icon);
}
static void apps_scan(App*a){
    a->app_count=0; a->app_sel=0;
    app_add(a,"SSH 服务","远程登录 / 改密码","@ssh","sm_system.png");
    app_add(a,"AI 控制","SSH / MCP 控制这台掌机","@ai","sm_system.png");
    /* Theme packages stay in Settings > 主题管理 only: a second identical
     * entry on the home grid / app list was pure duplication. */
    app_add(a,"在线刮削","gamelist/截图缓存","@scrape","sm_search.png");
    app_add(a,"阅读","TXT 书籍 · 书架","@books","sm_reader.png");
    app_add(a,"存档共享","局域网 · 发送/接收存档","@saveshare","sm_settings.png");
    app_add(a,"游戏切换","最近玩过 · 自动存档","@switcher","sm_game.png");
    app_add(a,"最近加入","按文件时间，不是游玩记录","@added","sm_recent.png");
    app_add(a,"已隐藏","从列表拿掉的游戏，A 放回","@hidden","sm_game.png");
    app_add(a,"游戏库检查","同名、缺文件、失效记录","@library","sm_info.png");
    app_add(a,"存档管理","预览、删除、恢复槽位","@savemgr","sm_files.png");
    app_add(a,"多碟列表","为多碟游戏生成 .m3u","@m3u","sm_game.png");
    app_add(a,"随机挑选","全部 / 没玩过 / 玩得最少","@pick","sm_game.png");
    app_add(a,"设置向导","语言 / 网络 / 时间 / 游戏库","@setup","sm_settings.png");
    app_add(a,"截图","查看已保存的画面","@shot","ap_image.png");
    app_add(a,"模拟器核心","查看核心状态、安装指引与目录初始化","@cores","sm_game.png");
    app_add(a,"维护","检查、清缓存、重新扫描","@tasks","sm_settings.png");
    app_add(a,"网页状态","局域网状态页 · 8765","@web","sm_system.png");
    app_add(a,"目录","按文件夹浏览 ROM","@browse","sm_files.png");
    app_add(a,"PortMaster","运行时检查","@pm","sm_game.png");
    app_add(a,"固件检查","缺了哪些 BIOS","@bios","sm_info.png");
    app_add(a,"重启前端","重新加载 tsuchi","@reload","sm_power.png");
    /* Stock apps, each only when its program is on the card: the runtime that
     * make_runtime.sh extracts may hold RetroArch alone, and an entry that
     * cannot start is worse than none. Paths match System/stock-app.sh. */
    static const struct { const char *name,*sub,*run,*icon,*bin; } stock[]={
        {"RetroArch","原厂 32 位模拟器","@stock:retroarch","sm_retroarch.png","deep/retro/retroarch"},
        {"PPSSPP","PSP 模拟器","@stock:ppsspp","sm_ppsspp.png","deep/ppsspp/PPSSPPSDL"},
        {"Drastic","NDS 模拟器","@stock:drastic","sm_ppsspp.png","deep/drastic/drastic"},
        {"OpenBOR","清版动作引擎","@stock:openbor","sm_game.png","deep/openBOR/OpenBOR.dge"},
        {"音乐","本地音乐","@stock:music","sm_music.png","bin/music/ap.dge"},
        {"视频","本地视频","@stock:video","sm_video.png","bin/video/vp.dge"},
        {"电子书","TXT / EPUB","@stock:ebook","sm_ebook.png","bin/ebook/reader_sdcard.dge"},
        {"PDF","PDF 阅读","@stock:pdf","sm_pdf.png","bin/pdf/green"},
        {"文件管理","双面板文件管理器","@stock:files","sm_files.png","bin/fileM/dinguxCommand_zh.dge"},
        {"哔哩哔哩","wiliwili 客户端","@stock:bili","sm_bili.png","bin/wiliwili/wiliwili"},
    };
    static const char *stock_roots[]={"/mnt/system/stock","/mnt/vendor",NULL};
    for(size_t k=0;k<sizeof(stock)/sizeof(stock[0]);k++){
        for(int r=0;stock_roots[r];r++){
            char p[160]; snprintf(p,sizeof(p),"%s/%s",stock_roots[r],stock[k].bin);
            if(file_is_regular(p)){ app_add(a,stock[k].name,stock[k].sub,stock[k].run,stock[k].icon); break; }
        }
    }
    const char*roots[]={"/mnt/system/apps","/mnt/sdcard/apps","/mnt/sdcard/Roms/APPS",
                        "/mnt/system/Roms/APPS","/mnt/sdcard/APPS",NULL};
    for(int r=0;roots[r];r++){
        DIR*d=opendir(roots[r]); if(!d)continue;
        char names[32][64]; int nn=0; struct dirent*e;
        while((e=readdir(d))&&nn<32){
            if(e->d_name[0]=='.')continue;
            if(!strcmp(e->d_name,"Imgs")||!strcmp(e->d_name,"mod")||
               !strcmp(e->d_name,"mod_set")||!strcmp(e->d_name,"mod_tools"))continue;
            snprintf(names[nn++],64,"%s",e->d_name);
        }
        closedir(d);
        for(int i=1;i<nn;i++){
            char k[64]; snprintf(k,64,"%s",names[i]); int j=i-1;
            while(j>=0&&strcasecmp(names[j],k)>0){ snprintf(names[j+1],64,"%s",names[j]); j--; }
            snprintf(names[j+1],64,"%s",k);
        }
        for(int i=0;i<nn;i++){
            char dir[320],launch[360]; struct stat st;
            snprintf(dir,sizeof(dir),"%s/%s",roots[r],names[i]);
            if(stat(dir,&st)||!S_ISDIR(st.st_mode))continue;
            snprintf(launch,sizeof(launch),"%s/launch.sh",dir);
            if(!file_is_regular(launch)){ snprintf(launch,sizeof(launch),"%s/run.sh",dir); if(!file_is_regular(launch))continue; }
            app_add(a,names[i],"应用 · launch.sh",launch,"sm_apps.png");
        }
    }
}
void ui_system_script(App*a,const char*name,char*out,size_t n){
    char base[256]; path_dirname(a->assets,base,sizeof(base));
    snprintf(out,n,"%s/System/%s",base,name);
}

static void app_run(App*a,int i);
static void draw_installed(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    char sub[64]; snprintf(sub,sizeof(sub),tr("%d 个 · 内置 + 卡上 apps/"),a->app_count);
    ui_page_header(a,p,"应用",sub);
    int n=a->app_count;
    int start=0; if(a->app_sel>7)start=a->app_sel-7; if(start>n-8)start=n-8; if(start<0)start=0;
    for(int j=0;j<8;j++){
        int i=start+j; if(i>=n)break;
        int y=144+j*62; int sel=(i==a->app_sel);
        if(sel) ui_sel_row(a,28,y,664,54);
        Icon*ic=icon_get(a,a->app_icon[i]);
        if(ic) draw_icon(c,ic,48,y+7,40,p.text,sel?255:190);
        else fill_round(c,48,y+7,40,40,10,rgb(50,52,62));
        draw_text(a,104,y+6,20,sel?p.text:p.dim,a->app_name[i]);
        draw_text(a,104,y+32,12,p.dim,a->app_sub[i]);
    }
    ui_scrollbar(a,144,496,8,n,a->app_sel);
    static const char *hk[]={"A","↑↓","B"};
    static const char *hl[]={"启动","选择","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
static void app_shot(App*a){
    ui_screenshot(a,NULL);
}
static void run_cmd_inline(App*a,const char*cmd){
    if(a->disp_ok){ sfx_shutdown(a); disp_shutdown(a); }
    pid_t pid=fork();
    if(pid==0){ execl("/bin/sh","sh","-c",cmd,(char*)NULL); _exit(127); }
    if(pid>0){ int st=0; while(waitpid(pid,&st,0)<0&&errno==EINTR){} }
    if(disp_init(a)) fprintf(stderr,"app: display re-init failed\n");
    sfx_init(a); a->dirty=1;
}
static int task_sel, task_nlog;
static char task_log[8][TASK_LINE];
static void tasks_open(App*a){ task_sel=0; task_nlog=0; a->screen=SCR_TASKS; a->dirty=1; }
static int web_pid(void){
    FILE *f=fopen(TS_WEB_PID,"r"); int pid=0;
    if(f){ if(fscanf(f,"%d",&pid)!=1) pid=0; fclose(f); }
    if(pid>0&&kill(pid,0)==0) return pid;
    return 0;
}
static void web_toggle(App*a){
    int pid=web_pid();
    if(pid>0){ kill(pid,SIGTERM); unlink(TS_WEB_PID); ui_show_toast(a,"网页状态已关闭"); return; }
    char bin[256]; ssize_t n=readlink("/proc/self/exe",bin,sizeof(bin)-1);
    if(n<=0){ ui_show_toast(a,"网页状态启动失败"); return; }
    bin[n]=0;
    pid_t c=fork();
    if(c<0){ ui_show_toast(a,"网页状态启动失败"); return; }
    if(c==0){
        setsid();
        execl(bin,"tsuchi","--webdash",a->config,TS_STATE,"8765","0",(char*)NULL);
        _exit(127);
    }
    ui_show_toast(a,"网页状态已开启");
}
static void app_run(App*a,int i){
    if(i<0||i>=a->app_count)return;
    const char*run=a->app_run[i];
    if(!strncmp(run,"@stock:",7)){
        char script[320],cmd[420];
        ui_system_script(a,"stock-app.sh",script,sizeof(script));
        snprintf(cmd,sizeof(cmd),"sh '%s' %s",script,run+7);
        run_cmd_inline(a,cmd);
        return;
    }
    if(!strcmp(run,"@ssh")){ a->screen=SCR_SSH; a->ssh_sel=0; ui_ssh_refresh(a); a->dirty=1; return; }
    if(!strcmp(run,"@ai")){ a->ai_page=0; a->screen=SCR_AI; a->dirty=1; return; }
    if(!strcmp(run,"@switcher")){ ui_switcher(a); return; }
    if(!strcmp(run,"@themes")){ ui_themes(a); return; }
    if(!strcmp(run,"@scrape")){ ui_scrape(a); return; }
    if(!strcmp(run,"@books")){ ui_books_scan(a); a->screen=SCR_BOOKS; a->dirty=1; return; }
    if(!strcmp(run,"@saveshare")){ ui_saveshare(a); return; }
    if(!strcmp(run,"@setup")){ a->setup_sel=0; a->screen=SCR_SETUP; a->dirty=1; return; }
    if(!strcmp(run,"@tasks")){ tasks_open(a); return; }
    if(!strcmp(run,"@web")){ web_toggle(a); return; }
    if(!strcmp(run,"@browse")){ browse_open(a); return; }
    if(!strcmp(run,"@pm")){ pm_open(a); return; }
    if(!strcmp(run,"@bios")){ bios_open(a, SCR_INSTALLED); return; }
    if(!strcmp(run,"@added")){ added_open(a); return; }
    if(!strcmp(run,"@hidden")){ hidden_open(a); return; }
    if(!strcmp(run,"@library")){ library_open(a); return; }
    if(!strcmp(run,"@savemgr")){ ui_savemgr_open(a, SCR_INSTALLED); return; }
    if(!strcmp(run,"@m3u")){ ui_m3u_open(a); return; }
    if(!strcmp(run,"@pick")){ ui_pick_open(a); return; }
    if(!strcmp(run,"@shot")){ shots_open(a); return; }
    if(!strcmp(run,"@cores")){ ui_cores_open(a, SCR_INSTALLED); return; }
    if(!strcmp(run,"@reload")){ settings_save(a); fav_save(a); exit(0); }
    run_cmd_inline(a,run);
}
void ui_bios_open(App *a, int back){ bios_open(a, back); }
void ui_return_installed(App *a){
    if(a->app_count<=0) apps_scan(a);
    a->screen=SCR_INSTALLED;
    a->dirty=1;
}
void ui_fmt_bytes(long long bytes, char *out, int cap){
    if(!out||cap<=0) return;
    if(bytes<0) bytes=0;
    if(bytes>=1048576LL) snprintf(out,(size_t)cap,"%.1f MB",bytes/1048576.0);
    else if(bytes>=1024LL) snprintf(out,(size_t)cap,"%.0f KB",bytes/1024.0);
    else snprintf(out,(size_t)cap,"%lld B",bytes);
}
/* KEY=value from a release file (/etc/os-release, /etc/baseos-release),
 * quotes stripped; "" when missing */
static void json_escape(const char*in,char*out,size_t n){
    size_t o=0;
    for(const char*p=in;*p&&o+2<n;p++){
        if(*p=='"'||*p=='\\'){ out[o++]='\\'; out[o++]=*p; }
        else if((unsigned char)*p<0x20){ out[o++]=' '; }
        else out[o++]=*p;
    }
    out[o]=0;
}
void ui_state_write(App*a){
    const char*tmp=TS_STATE_TMP;
    FILE*f=fopen(tmp,"w"); if(!f)return;
    const char*sys=(a->nsys>0&&a->sys_index>=0&&a->sys_index<a->nsys)?a->systems[a->sys_index].id:"";
    const char*game="";
    if(a->nlist>0&&a->list&&a->list_pos>=0&&a->list_pos<a->nlist&&a->list[a->list_pos]<a->ngames)
        game=ui_disp_title(&a->games[a->list[a->list_pos]]);
    char g[160], ssid[160];
    json_escape(game,g,sizeof(g));
    json_escape(a->wifi_ssid,ssid,sizeof(ssid));
    char letter[2]="";
    if(a->nlist>0&&a->list&&a->list_pos>=0&&a->list_pos<a->nlist){
        int gi=a->list[a->list_pos];
        if(gi>=0&&gi<a->ngames) letter[0]=alpha_bucket(ui_disp_title(&a->games[gi]));
    }
    int br=(a->set.brightness-20)*100/235;
    if(br<0) br=0;
    if(br>100) br=100;
    fprintf(f,"{\"pid\":%d,\"screen\":\"%s\",\"apps\":%d,\"app\":%d,"
              "\"tile\":%d,\"ai_page\":%d,\"settings_row\":%d,"
              "\"system\":\"%s\",\"pos\":%d,\"game\":\"%s\",\"letter\":\"%s\","
              "\"wifi\":\"%s\",\"ip\":\"%s\",\"battery\":%d,\"volume\":%d,"
              "\"brightness\":%d,\"bt\":%d,\"ssh\":%d,"
              "\"theme\":%d,\"lang\":%d,\"sort\":%d,\"contrast\":%d,\"motion\":%d}\n",
            (int)getpid(),screen_name(a->screen),a->app_count,a->app_sel,
            a->apps_sel,a->ai_page,a->settings_row,
            sys,a->list_pos,g,letter,ssid,a->wifi_ip,a->battery,a->set.volume,
            br,a->bt_powered,a->ssh_on,
            a->set.theme,a->set.lang,a->set.sort,a->set.high_contrast,a->set.reduce_motion);
    fclose(f); rename(tmp,TS_STATE);
}
int ui_screenshot(App*a,const char*path){
    char p[320];
    if(path&&*path){ snprintf(p,sizeof(p),"%s",path); }
    else { mkdir("/mnt/sdcard/tsuchi",0755); mkdir("/mnt/sdcard/tsuchi/screenshots",0755);
           snprintf(p,sizeof(p),"/mnt/sdcard/tsuchi/screenshots/shot-%ld.bmp",(long)time(NULL)); }
    save_bmp(&a->canvas,p);
    int ok=access(p,F_OK)==0;
    ui_show_toast(a,ok?tr("截图: %s"):tr("截图失败: %s"),p);
    return ok?0:-1;
}
int ui_launch_query(App*a,const char*q){
    if(!q||!*q||!a->games||a->ngames<=0)return -1;
    for(int i=0;i<a->ngames;i++){
        const char*t=ui_disp_title(&a->games[i]);
        if(strcasestr(t,q)||strcasestr(a->games[i].title,q)||strcasestr(a->games[i].rom,q)){
            a->confirm_skip=1; ui_launch_game(a,i); return i;
        }
    }
    ui_show_toast(a,tr("没有找到: %s"),q);
    return -1;
}
int ui_open_app(App*a,const char*q){
    for(int i=0;i<a->app_count;i++) if(strcasestr(a->app_name[i],q)){ app_run(a,i); return i; }
    ui_show_toast(a,tr("没有这个应用: %s"),q);
    return -1;
}
static void read_bt(App*a){
    a->bt_state=0;
    FILE*f=popen("timeout 1 rfkill list bluetooth 2>/dev/null","r");
    if(f){ char line[128]; while(fgets(line,sizeof(line),f)){ if(strstr(line,"Soft blocked: no"))a->bt_state=1; } pclose(f); }
}
double ui_free_gb(const char*path){
    struct statvfs v; if(statvfs(path,&v))return 0.0;
    return (double)v.f_bavail*(double)v.f_frsize/1e9;
}
static void net_connect_pass(App*a){
    if(a->pass_kind==2){
        if(a->wifi_pass_len<=0){ ui_show_toast(a,"%s",tr("请输入合集名称")); return; }
        int idx=collection_create(a,a->wifi_pass);
        if(idx<0){ ui_show_toast(a,"%s",tr("合集已满或名称无效")); return; }
        const char*rom=a->games[a->opt_game].rom;
        if(!collection_has(a,idx,rom)) collection_toggle(a,idx,rom);
        a->collpick_sel=idx; a->screen=SCR_COLLPICK;
        a->wifi_pass_len=0; a->wifi_pass[0]=0; a->dirty=1;
        return;
    }
    /* The keyboard is shared with the SSH password (pass_kind=1).  Confirming
     * from that page must never reach the WiFi backend: an empty target used
     * to add a network with an empty SSID and then save_config, which
     * rewrote wpa_supplicant.conf and dropped the working network. */
    if(a->pass_kind!=0||!a->wifi_target[0]){ a->screen=SCR_NET; a->dirty=1; return; }
    if(a->wifi_pass_len<=0){ ui_show_toast(a,"请输入 WiFi 密码"); return; }
    int rc=wifi_connect_psk(a,a->wifi_target,a->wifi_pass);
    if(rc==0){
        ui_show_toast(a,tr("已连接 %s"),a->wifi_target);
        wifi_read_ssid(a); a->screen=SCR_NET;
    } else if(rc==2) ui_show_toast(a,"WiFi 还没就绪，请稍后再试");
    else ui_show_toast(a,"连接失败，请检查密码");
    a->wifi_pass_len=0; a->wifi_pass[0]=0; a->dirty=1;
}
typedef struct { int gi, score, tlen; } SearchHit;
static int search_hit_cmp(const void *pa,const void *pb){
    const SearchHit *a=(const SearchHit*)pa,*b=(const SearchHit*)pb;
    if(a->score!=b->score)return a->score<b->score?-1:1;
    if(a->tlen!=b->tlen)return a->tlen<b->tlen?-1:1;
    if(a->gi!=b->gi)return a->gi<b->gi?-1:1;
    return 0;
}
static int ascii_has_ci(const char *s, char q0){
    if(!s) return 0;
    unsigned char want=(unsigned char)q0;
    if(want>='A'&&want<='Z') want=(unsigned char)(want+32);
    for(; *s; s++){
        unsigned char c=(unsigned char)*s;
        if(c>='A'&&c<='Z') c=(unsigned char)(c+32);
        if(c==want) return 1;
    }
    return 0;
}
/* lower score = better: initials prefix > full pinyin prefix > title prefix >
 * initials substring > full pinyin substring > title substring */
static int search_score(App*a,int gi,const char*q,int n){
    const char *ini=(a->sini&&gi<a->search_count)?a->sini[gi]:NULL;
    const char *py=(a->spy&&gi<a->search_count)?a->spy[gi]:NULL;
    const char *title=ui_disp_title(&a->games[gi]);
    /* The query is ASCII. A title whose pinyin and letters never contain the
     * first query byte cannot match, so skip the substring scans. */
    if(n>0 && !ascii_has_ci(ini,q[0]) && !ascii_has_ci(py,q[0]) && !ascii_has_ci(title,q[0]))
        return -1;
    if(ini&&!strncmp(ini,q,n))return 0;
    if(py&&!strncmp(py,q,n))return 1;
    if(!strncasecmp(title,q,n))return 2;
    if(ini&&strstr(ini,q))return 3;
    if(py&&strstr(py,q))return 4;
    if(strcasestr(title,q))return 5;
    return -1;
}
static void search_update(App*a){
    a->nresults=0; a->search_sel=0;
    if(a->search_len<=0||!a->games||a->ngames<=0)return;
    search_build(a);   /* pinyin index for the live ROM list, built once */
    char q[32]; int n=a->search_len; if(n>28)n=28;
    for(int i=0;i<n;i++){ char c=a->search_query[i]; q[i]=(c>='A'&&c<='Z')?(char)(c+32):c; } q[n]=0;
    if(n<=0)return;
    static SearchHit hits[MAX_GAMES];
    int nh=0;
    for(int gi=0;gi<a->ngames;gi++){
        int hidden=a->hide&&a->hide[gi];
        int fav=a->fav&&a->fav[gi];
        if(!search_include(hidden,a->set.fav_filter,fav)) continue;
        int score=search_score(a,gi,q,n);
        if(score<0)continue;
        hits[nh].gi=gi; hits[nh].score=score;
        hits[nh].tlen=(int)strlen(ui_disp_title(&a->games[gi]));
        nh++;
    }
    if(nh>0){
        qsort(hits,(size_t)nh,sizeof(*hits),search_hit_cmp);
        int cap=(int)(sizeof(a->search_results)/sizeof(a->search_results[0]));
        int take=nh<cap?nh:cap;
        for(int i=0;i<take;i++)a->search_results[i]=hits[i].gi;
        a->nresults=take;
    }
}
void ui_search_set(App*a,const char*q){
    snprintf(a->search_query,sizeof(a->search_query),"%s",q?q:"");
    a->search_len=(int)strlen(a->search_query); search_update(a); a->search_sel=0;
}
static void draw_apps(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    for(int y=0;y<SCREEN_H;y++) memcpy(c->p+(size_t)y*c->stride,a->bg+(size_t)y*SCREEN_W,SCREEN_W*sizeof(px_t));
    ui_header(a,p);
    draw_text(a,40,52,34,p.text,"TsuchiOS");
    fill_round(c,40,94,48,3,1,p.accent);
    if(a->ngames>0){
        char stat[64];
        snprintf(stat,sizeof(stat),tr("%d 款 / %d 机种"),a->ngames,a->nsys);
        int sw=text_width(a,13,stat)+22;
        fill_round_alpha(c,680-sw,62,sw,26,13,p.text,14);
        stroke_round(c,680-sw,62,sw,26,13,p.text,26);
        draw_text_center(a,680-sw/2,67,13,p.dim,stat);
    }
    int x0=40,y0=116,cw=160,ch=146;
    for(int i=0;i<APP_TILE_N;i++){
        int col=i%4,row=i/4; int x=x0+col*cw,y=y0+row*ch; int sel=(i==a->apps_sel);
        double at=motion_off?1.0:(now_sec()-a->apps_anim)/0.13; if(at<0)at=0; if(at>1)at=1;
        int lift=sel?(int)(5.0*(1.0-pow(1.0-at,3.0))):0;
        int tx=x+(cw-138)/2, ty=y-lift;
        /* Soft shadow + quiet card; selection uses a soft outer glow and a
         * single crisp accent border instead of a double ring. */
        fill_round_alpha(c,tx-5,ty+6,148,128,20,0,58);
        if(sel) fill_round_alpha(c,tx-4,ty-3,146,132,21,p.accent,26);
        px_t top=theme(a)->tile_top, bot=theme(a)->tile_bot;
        if(sel){ top=mix(top,p.accent,44); bot=mix(bot,p.accent,20); }
        vgrad_round(c,tx,ty,138,124,18,top,bot);
        fill_round_alpha(c,tx+14,ty+4,110,1,1,p.text,sel?36:16);
        stroke_round(c,tx,ty,138,124,18,sel?p.accent:p.text,sel?230:28);
        Icon*ic=icon_get(a,APP_TILES[i].icon);
        if(ic) draw_icon(c,ic,tx+39,ty+14,60,sel?p.text:p.dim,sel?255:210);
        else fill_round(c,tx+44,ty+18,50,50,14,rgb(55,57,66));
        draw_text_center(a,tx+69,ty+88,18,sel?p.text:p.dim,APP_TILES[i].label);
    }
    /* The AI banner is the product's headline, so it is the one warm/accent
     * surface on the page, pinned under the grid and selectable as the 12th
     * item (down from the bottom row, up from the banner). */
    {
        int sel=(a->apps_sel==12), bx=40,by=562,bw=640,bh=74;
        fill_round_alpha(c,bx-4,by+4,bw+8,bh+4,20,0,56);
        if(sel) fill_round_alpha(c,bx-3,by-3,bw+6,bh+6,21,p.accent,36);
        px_t top=mix(theme(a)->tile_top,p.accent,sel?82:54);
        px_t bot=mix(theme(a)->tile_bot,p.accent,sel?46:28);
        vgrad_round(c,bx,by,bw,bh,18,top,bot);
        fill_round_alpha(c,bx+16,by+4,bw-32,1,1,p.text,sel?34:18);
        stroke_round(c,bx,by,bw,bh,18,p.accent,sel?240:125);
        fill_round(c,bx+16,by+15,44,44,13,p.accent);
        draw_text_center(a,bx+38,by+24,20,rgb(20,20,24),"AI");
        draw_text(a,bx+74,by+12,21,p.text,tr("AI 控制"));
        draw_text(a,bx+74,by+42,14,sel?p.text:mix(p.text,p.dim,140),
                  tr("SSH / MCP · 远程按键、截图、启动游戏"));
        draw_text_right(a,bx+bw-20,by+22,24,sel?p.text:p.dim,"›");
    }
    static const char *hk[]={"A","←→↑↓","B","Y","START"};
    static const char *hl[]={"打开","选择","游戏","搜索","设置"};
    ui_footer_hints(a,p,664,hk,hl,5);
    ui_toast(a,p,now_sec());
}
/* ---- AI guide page ------------------------------------------------------
 * A short, curated intro: what an agent can do, the three commands to try,
 * natural-language examples and the MCP registration snippet. The full
 * manual is `osctl agents`; this page is the door. */
static void draw_system(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    const DeviceProfile *dp=device_profile();
    ui_page_header(a,p,"系统",NULL);
    const char*labels[10]={"网络","蓝牙","显示","声音","时间","存储","关于","SSH / 远程","重启设备","关机"};
    char value[10][80]; memset(value,0,sizeof(value));
    snprintf(value[0],80,"%s",a->wifi?(a->wifi_ssid[0]?a->wifi_ssid:tr("已连接")):(dp->has_wifi?tr("未连接"):tr("无内置")));
    snprintf(value[1],80,"%s",(a->bt_powered||a->bt_state)?tr("开启"):(dp->has_bt?tr("关闭"):tr("无内置")));
    int br=(a->set.brightness-20)*100/235; if(br<0)br=0; if(br>100)br=100;
    snprintf(value[2],80,"%d%%",br);
    snprintf(value[3],80,"%d%%",a->set.volume);
    time_t tt=time(NULL); struct tm tm; localtime_r(&tt,&tm);
    clock_format(tm.tm_hour,tm.tm_min,sysconf_get(SC_HOUR12),value[4],80);
    snprintf(value[5],80,tr("SD 剩余 %.1f GB"),ui_free_gb("/mnt/sdcard"));
    snprintf(value[6],80,"%s",tr("查看"));
    snprintf(value[7],80,"%s",a->ssh_on?tr("已开启"):tr("已关闭"));
    snprintf(value[8],80,"%s",tr("执行")); snprintf(value[9],80,"%s",tr("执行"));
    for(int i=0;i<10;i++){
        int y=124+i*51; int sel=(i==a->system_sel);
        int is_sub=(i==0||i==1||i==4||i==5||i==6||i==7);
        if(sel) ui_sel_row(a,28,y,664,44);
        draw_text(a,48,y+10,20,sel?p.text:p.dim,labels[i]);
        if(i==2||i==3){
            int pct=(i==2)?br:a->set.volume;
            if(pct<0)pct=0; if(pct>100)pct=100;
            int bx=504, bw=96, fw=bw*pct/100;
            fill_round_alpha(c,bx,y+19,bw,6,3,p.text,sel?36:22);
            if(fw>0) fill_round(c,bx,y+19,fw<6?6:fw,6,3,sel?p.accent:p.dim);
            draw_text_right(a,670,y+10,18,sel?p.text:p.dim,value[i]);
        } else if(is_sub){
            draw_text_right(a,652,y+10,18,sel?p.text:p.dim,value[i]);
            draw_text_right(a,674,y+9,18,sel?p.accent:p.dim,"\xE2\x80\xBA");
        } else {
            draw_text_right(a,670,y+10,18,sel?p.text:p.dim,value[i]);
        }
    }
    static const char *hk[]={"A","←→","B"};
    static const char *hl[]={"执行","调整","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
/* Right column of the info page: total play time and the most played games,
 * from the per-game counters (data.c, playtime.txt). */
/* ---------------- game options (X on the home screen) ----------------
 * Start / per-game core / favourite. muOS calls this Content Options. The
 * core choice is stored in <config>/game-cores.txt; play.sh reads the same
 * file, so the launcher never has to duplicate play.sh's core table. */
static void core_file(App*a,char*out,int n){ snprintf(out,n,"%s/game-cores.txt",a->config); }
static void core_override_get(App*a,const char*rom,char*out,int n){
    out[0]=0; char p[600]; core_file(a,p,sizeof(p));
    FILE*f=fopen(p,"r"); if(!f)return;
    char l[512];
    while(fgets(l,sizeof(l),f)){
        l[strcspn(l,"\r\n")]=0;
        char*t=strchr(l,'\t'); if(!t)continue; *t++=0;
        if(!strcmp(t,rom)){ snprintf(out,n,"%s",l); break; }
    }
    fclose(f);
}
static void core_override_set(App*a,const char*rom,const char*core){
    char p[600],tmp[620]; core_file(a,p,sizeof(p));
    snprintf(tmp,sizeof(tmp),"%s.tmp",p);
    FILE*in=fopen(p,"r"),*out=fopen(tmp,"w");
    if(!out){ if(in)fclose(in); return; }
    if(in){
        char l[512];
        while(fgets(l,sizeof(l),in)){
            l[strcspn(l,"\r\n")]=0;
            if(!l[0])continue;
            char*c=strchr(l,'\t');
            if(c&&!strcmp(c+1,rom))continue;   /* replaced or removed */
            fprintf(out,"%s\n",l);
        }
        fclose(in);
    }
    if(core&&*core)fprintf(out,"%s\t%s\n",core,rom);
    fclose(out);
    if(rename(tmp,p)!=0)remove(tmp);
}
/* play.sh owns the "which cores can this system use" table and knows which
 * ones are installed; ask it instead of keeping a second copy here. */
static const char *play_script(void){
    const char*e=getenv("TSUCHI_PLAY");
    if(e&&*e&&access(e,R_OK)==0)return e;
    static const char*cand[]={"/mnt/system/System/play.sh","/mnt/sdcard/System/play.sh","/mnt/mmc/System/play.sh",NULL};
    for(int i=0;cand[i];i++) if(access(cand[i],R_OK)==0)return cand[i];
    return NULL;
}
static int core_candidates(App*a,const System*s){
    a->nopt_cores=0;
    const char*ps=play_script(); if(!ps||!s)return 0;
    char cmd[460]; snprintf(cmd,sizeof(cmd),"sh '%s' --list '%s' 2>/dev/null",ps,s->id);
    FILE*f=popen(cmd,"r"); if(!f)return 0;
    char l[64];
    while(fgets(l,sizeof(l),f)&&a->nopt_cores<15){
        l[strcspn(l,"\r\n")]=0; if(!l[0])continue;
        int dup=0; for(int i=0;i<a->nopt_cores;i++) if(!strcmp(a->opt_cores[i],l)){dup=1;break;}
        if(!dup)snprintf(a->opt_cores[a->nopt_cores++],48,"%s",l);
    }
    pclose(f);
    return a->nopt_cores;
}
/* ---- save states -----------------------------------------------------
 * RetroArch names them <content without extension>.state; slot N appends N
 * (.state1) and the thumbnail is that same path + ".png". The stock runtime
 * puts them in savestate_directory = /mnt/sdcard/Saves. */
static const char *save_dir(void){
    const char*e=getenv("TSUCHI_SAVES");
    if(e&&*e)return e;
    static const char*cand[]={"/mnt/sdcard/Saves","/mnt/system/Saves","/data/retroarch/states","/mnt/sdcard/retroarch/states",NULL};
    for(int i=0;cand[i];i++) if(access(cand[i],R_OK)==0)return cand[i];
    return "/mnt/sdcard/Saves";
}
static void state_path_gi(App*a,int gi,int slot,char*out,int n){
    if(gi<0||gi>=a->ngames){ out[0]=0; return; }
    char stem[320]; path_stem(a->games[gi].rom,stem,sizeof(stem));
    const char*d=save_dir();
    if(slot==10) snprintf(out,n,"%s/%s.state.auto",d,stem);
    else if(slot==0) snprintf(out,n,"%s/%s.state",d,stem);
    else snprintf(out,n,"%s/%s.state%d",d,stem,slot);
}
static void state_path(App*a,int slot,char*out,int n){
    state_path_gi(a,a->opt_game,slot,out,n);
}
static int opt_slot_value(App*a){
    return (a->opt_slot_sel>0&&a->opt_slot_sel<=a->nopt_slots)?a->opt_slots[a->opt_slot_sel-1]:-1;
}
static void opt_thumb_clear(App*a){
    if(a->opt_thumb){ free(a->opt_thumb); a->opt_thumb=NULL; }
    a->opt_thumb_w=a->opt_thumb_h=0; a->opt_thumb_path[0]=0;
}
static void opt_thumb_load(App*a){
    opt_thumb_clear(a);
    int slot=opt_slot_value(a); if(slot<0)return;
    char p[900]; state_path(a,slot,p,sizeof(p));
    snprintf(a->opt_thumb_path,sizeof(a->opt_thumb_path),"%s.png",p);
    if(access(a->opt_thumb_path,R_OK)!=0){ a->opt_thumb_path[0]=0; return; }
    int w=0,h=0,c=0; unsigned char*rgba=stbi_load(a->opt_thumb_path,&w,&h,&c,3);
    if(!rgba||w<1||h<1){ if(rgba)stbi_image_free(rgba); a->opt_thumb_path[0]=0; return; }
    const int box=180; int tw=box,th=box;
    if(w>h) th=box*h/w; else tw=box*w/h;
    if(tw<1)tw=1; if(th<1)th=1;
    a->opt_thumb=malloc((size_t)tw*th*sizeof(px_t));
    if(a->opt_thumb){
        a->opt_thumb_w=tw; a->opt_thumb_h=th;
        for(int y=0;y<th;y++) for(int x=0;x<tw;x++){
            int sx=x*w/tw, sy=y*h/th;
            const unsigned char*q=rgba+((size_t)sy*w+sx)*3;
            a->opt_thumb[(size_t)y*tw+x]=rgb(q[0],q[1],q[2]);
        }
    }
    stbi_image_free(rgba);
}
static void opt_slot_scan(App*a){
    a->nopt_slots=0; a->opt_slot_sel=0;
    if(a->opt_game<0||a->opt_game>=a->ngames){ opt_thumb_load(a); return; }
    SaveSlot found[16];
    int n=saves_for_rom(save_dir(),a->games[a->opt_game].rom,found,16);
    if(n<0) n=0;
    for(int i=0;i<n&&a->nopt_slots<10;i++) a->opt_slots[a->nopt_slots++]=found[i].slot;
    opt_thumb_load(a);
}
static void opt_slot_step(App*a,int dir){
    int n=a->nopt_slots+1;
    if(n<=1){ ui_show_toast(a,"%s",tr("没有存档")); return; }
    a->opt_slot_sel=(a->opt_slot_sel+dir+n)%n;
    opt_thumb_load(a);
    int slot=opt_slot_value(a);
    if(slot==10) ui_show_toast(a,"%s: %s",tr("存档"),tr("自动存档"));
    else if(slot>=0){ char b[48]; snprintf(b,sizeof(b),tr("槽 %d"),slot); ui_show_toast(a,"%s: %s",tr("存档"),b); }
    else ui_show_toast(a,"%s: %s",tr("存档"),tr("不使用"));
}
static void opt_slot_text(App*a,char*out,int n){
    int slot=opt_slot_value(a);
    if(slot<0){ snprintf(out,n,"%s",tr("不使用")); return; }
    char sb[48];
    if(slot==10) snprintf(sb,sizeof(sb),"%s",tr("自动存档"));
    else snprintf(sb,sizeof(sb),tr("槽 %d"),slot);
    char p[900]; state_path(a,slot,p,sizeof(p)); struct stat st;
    if(stat(p,&st)==0){ struct tm tm; localtime_r(&st.st_mtime,&tm);
        snprintf(out,n,"%s · %02d-%02d %02d:%02d",sb,tm.tm_mon+1,tm.tm_mday,tm.tm_hour,tm.tm_min);
    } else snprintf(out,n,"%s",sb);
}
/* play.sh consumes this file and adds --entryslot=N to RetroArch, which loads
 * that state (or the matching .entry state) when the game starts. */
static void opt_entry_write(App*a,int slot){
    char p[600],a2[600];
    snprintf(p,sizeof(p),"%s/entry-slot",a->config);
    snprintf(a2,sizeof(a2),"%s/entry-auto",a->config);
    if(slot==10){
        remove(p);
        FILE*f=fopen(a2,"w"); if(f){ fprintf(f,"1\n"); fclose(f); }
        return;
    }
    remove(a2);
    FILE*f=fopen(p,"w"); if(f){ fprintf(f,"%d\n",slot); fclose(f); }
}
/* ---- BIOS check (the "Add BIOS files" step every H700 guide has) ----
 * Warning only: the launcher still starts the game, because some cores and
 * some titles work without. Checks the stock system directory plus the usual
 * user BIOS folders; TSUCHI_BIOS overrides for tests. */
static const char *bios_dir(void){
    return bios_folder();
}
static int bios_check(const char*id){
    return bios_status(bios_dir(),id);
}
enum {
    GOPT_START = 0, GOPT_CORE, GOPT_SLOT, GOPT_CHEATS, GOPT_COLL, GOPT_FAV,
    GOPT_GOV, GOPT_ASPECT, GOPT_ISCALE, GOPT_VSMOOTH, GOPT_REWIND, GOPT_ASAVE, GOPT_VTHREAD,
    GOPT_HIDE, GOPT_N
};
static int opt_gov = -1, opt_aspect = -1, opt_iscale = -1, opt_vsmooth = -1;
static int opt_rewind = -1, opt_asave = -1, opt_vthread = -1;
static int opt_cht_on = -1, opt_cht_tot = 0;
static void opt_cfg_path(App*a, const char*name, char*out, size_t n){
    snprintf(out, n, "%s/%s", a->config, name);
}
static void opt_tuning_load(App*a, const char*rom){
    char p[600];
    opt_cfg_path(a,"game-gov.txt",p,sizeof(p));    opt_gov=gov_lookup(p,rom);
    opt_cfg_path(a,"game-aspect.txt",p,sizeof(p)); opt_aspect=aspect_lookup(p,rom);
    opt_cfg_path(a,"game-scale.txt",p,sizeof(p));  opt_iscale=iscale_lookup(p,rom);
    opt_cfg_path(a,"game-smooth.txt",p,sizeof(p)); opt_vsmooth=vsmooth_lookup(p,rom);
    opt_cfg_path(a,"game-rewind.txt",p,sizeof(p)); opt_rewind=rewind_lookup(p,rom);
    opt_cfg_path(a,"game-asave.txt",p,sizeof(p));  opt_asave=asave_lookup(p,rom);
    opt_cfg_path(a,"game-thread.txt",p,sizeof(p)); opt_vthread=vthread_lookup(p,rom);
    char cht[640];
    opt_cht_on=-1; opt_cht_tot=0;
    if(cheat_path_for_rom(rom,cht,(int)sizeof(cht))==0)
        opt_cht_on=cheat_enabled_count(cht,&opt_cht_tot);
}
static int opt_cycle_table(int cur, const int *vals, int n, int dir){
    int idx=0;
    for(int i=0;i<n;i++) if(vals[i]==cur){ idx=i; break; }
    return vals[(idx+dir+n)%n];
}
static void opt_tuning_step(App*a, int row, int dir){
    if(a->opt_game<0||a->opt_game>=a->ngames) return;
    const char *rom=a->games[a->opt_game].rom;
    char p[600];
    static const int GOV_V[]={-1,0,1,2};
    static const int ASP_V[]={-1,0,1,5,22};
    static const int TRI_V[]={-1,0,1};
    static const int ASV_V[]={-1,0,1,2,3};
    if(row==GOPT_GOV){
        opt_gov=opt_cycle_table(opt_gov,GOV_V,4,dir);
        opt_cfg_path(a,"game-gov.txt",p,sizeof(p)); gov_set(p,rom,opt_gov);
    } else if(row==GOPT_ASPECT){
        opt_aspect=opt_cycle_table(opt_aspect,ASP_V,5,dir);
        opt_cfg_path(a,"game-aspect.txt",p,sizeof(p)); aspect_set(p,rom,opt_aspect);
    } else if(row==GOPT_ISCALE){
        opt_iscale=opt_cycle_table(opt_iscale,TRI_V,3,dir);
        opt_cfg_path(a,"game-scale.txt",p,sizeof(p)); iscale_set(p,rom,opt_iscale);
    } else if(row==GOPT_VSMOOTH){
        opt_vsmooth=opt_cycle_table(opt_vsmooth,TRI_V,3,dir);
        opt_cfg_path(a,"game-smooth.txt",p,sizeof(p)); vsmooth_set(p,rom,opt_vsmooth);
    } else if(row==GOPT_REWIND){
        opt_rewind=opt_cycle_table(opt_rewind,TRI_V,3,dir);
        opt_cfg_path(a,"game-rewind.txt",p,sizeof(p)); rewind_set(p,rom,opt_rewind);
    } else if(row==GOPT_ASAVE){
        opt_asave=opt_cycle_table(opt_asave,ASV_V,5,dir);
        opt_cfg_path(a,"game-asave.txt",p,sizeof(p)); asave_set(p,rom,opt_asave);
    } else if(row==GOPT_VTHREAD){
        opt_vthread=opt_cycle_table(opt_vthread,TRI_V,3,dir);
        opt_cfg_path(a,"game-thread.txt",p,sizeof(p)); vthread_set(p,rom,opt_vthread);
    }
    a->dirty=1;
}
static int opt_tuning_count(void){
    return (opt_gov>=0)+(opt_aspect>=0)+(opt_iscale>=0)+(opt_vsmooth>=0)+
           (opt_rewind>=0)+(opt_asave>=0)+(opt_vthread>=0)+(opt_cht_on>0);
}
static const char *opt_tuning_val(int row){
    if(row==GOPT_GOV){
        if(opt_gov==0) return tr("省电");
        if(opt_gov==1) return tr("均衡");
        if(opt_gov==2) return tr("性能");
        return tr("默认");
    }
    if(row==GOPT_ASPECT){
        if(opt_aspect==0) return "4:3";
        if(opt_aspect==1) return "16:9";
        if(opt_aspect==5) return "1:1";
        if(opt_aspect==22) return tr("核心默认");
        return tr("默认");
    }
    if(row==GOPT_ISCALE) return opt_iscale<0?tr("默认"):(opt_iscale?tr("开"):tr("关"));
    if(row==GOPT_VSMOOTH) return opt_vsmooth<0?tr("默认"):(opt_vsmooth?tr("平滑"):tr("锐利"));
    if(row==GOPT_REWIND) return opt_rewind<0?tr("默认"):(opt_rewind?tr("开"):tr("关"));
    if(row==GOPT_ASAVE){
        if(opt_asave==0) return tr("关闭");
        if(opt_asave==1) return tr("仅退出存");
        if(opt_asave==2) return tr("仅启动读");
        if(opt_asave==3) return tr("存并读");
        return tr("默认");
    }
    if(row==GOPT_VTHREAD) return opt_vthread<0?tr("默认"):(opt_vthread?tr("开"):tr("关"));
    return "";
}
static int opt_tuning_active(int row){
    if(row==GOPT_GOV) return opt_gov>=0;
    if(row==GOPT_ASPECT) return opt_aspect>=0;
    if(row==GOPT_ISCALE) return opt_iscale>=0;
    if(row==GOPT_VSMOOTH) return opt_vsmooth>=0;
    if(row==GOPT_REWIND) return opt_rewind>=0;
    if(row==GOPT_ASAVE) return opt_asave>=0;
    if(row==GOPT_VTHREAD) return opt_vthread>=0;
    return 0;
}
void ui_game_options(App*a){
    if(!a->list||a->nlist<=0)return;
    int gi=a->list[a->list_pos];
    a->opt_game=gi;
    opt_thumb_clear(a);
    core_override_get(a,a->games[gi].rom,a->opt_core,sizeof(a->opt_core));
    core_candidates(a,&a->systems[a->games[gi].sys]);
    a->opt_bios=bios_check(a->systems[a->games[gi].sys].id);
    a->opt_core_sel=0;
    if(a->opt_core[0]){
        int found=0;
        for(int i=0;i<a->nopt_cores;i++) if(!strcmp(a->opt_cores[i],a->opt_core)){ a->opt_core_sel=i+1; found=1; break; }
        /* an override from another runtime: keep it visible and selectable */
        if(!found&&a->nopt_cores<20){ snprintf(a->opt_cores[a->nopt_cores++],48,"%s",a->opt_core); a->opt_core_sel=a->nopt_cores; }
    }
    opt_tuning_load(a,a->games[gi].rom);
    opt_slot_scan(a);
    a->opts_sel=0; a->screen=SCR_GAMEOPTS; a->dirty=1;
}
static const char *opt_core_name(App*a){ return a->opt_core[0]?a->opt_core:tr("自动（按机种）"); }
static void opt_core_step(App*a,int dir){
    int n=a->nopt_cores+1;
    if(n>1){
        a->opt_core_sel=(a->opt_core_sel+dir+n)%n;
        snprintf(a->opt_core,sizeof(a->opt_core),"%s",a->opt_core_sel?a->opt_cores[a->opt_core_sel-1]:"");
    }
    core_override_set(a,a->games[a->opt_game].rom,a->opt_core);
    ui_show_toast(a,"%s: %s",tr("核心"),opt_core_name(a));
}
/* Favourite the game the page is for, not whatever list_pos points at (the
 * favourite-only filter can renumber the list while this page is open). */
static void opt_fav_toggle(App*a){
    int gi=a->opt_game;
    if(a->fav[gi]){ a->fav[gi]=0; if(a->fav_count>0)a->fav_count--; ui_show_toast(a,tr("已取消收藏")); }
    else { a->fav[gi]=1; a->fav_count++; ui_show_toast(a,tr("已收藏")); }
    fav_save(a);
    if(a->set.fav_filter){ build_list(a); if(a->list_pos>=a->nlist)a->list_pos=a->nlist?a->nlist-1:0; }
    a->dirty=1;
}
static void opt_coll_text(App*a,char*out,int n){
    int c=0;
    for(int i=0;i<a->ncoll;i++) if(collection_has(a,i,a->games[a->opt_game].rom))c++;
    if(c>0) snprintf(out,n,tr("%d 个"),c); else snprintf(out,n,"%s",tr("无"));
}
static void draw_gameopts(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    if(!a->games||a->opt_game<0||a->opt_game>=a->ngames){
        ui_page_header(a,p,tr("游戏选项"),NULL);
        draw_text_center(a,360,320,20,p.dim,"没有选中的游戏");
        return;
    }
    Game*g=&a->games[a->opt_game]; System*s=&a->systems[g->sys];
    ui_page_header(a,p,tr("游戏选项"),s->name);
    char t[192]; const char*tt=ui_fit_text(a,22,ui_disp_title(g),640,t,sizeof(t));
    draw_text(a,40,130,22,p.text,tt);
    char meta[320], mfit[320];
    int ovr_n=opt_tuning_count()+(a->opt_core[0]?1:0);
    if(ovr_n>0) snprintf(meta,sizeof(meta),tr("%s · %s · 已覆盖 %d 项"),s->id,path_basename(g->rom),ovr_n);
    else snprintf(meta,sizeof(meta),"%s · %s",s->id,path_basename(g->rom));
    draw_text(a,40,158,13,ovr_n>0?p.accent:p.dim,ui_fit_text(a,13,meta,640,mfit,sizeof(mfit)));
    const char*labels[GOPT_N]={
        tr("开始游戏"),tr("核心"),tr("存档"),tr("金手指"),tr("合集"),tr("收藏"),
        tr("CPU 性能"),tr("画面比例"),tr("整数缩放"),tr("像素平滑"),tr("游戏回溯"),tr("自动续玩"),tr("多线程视频"),
        tr("隐藏")
    };
    char val[GOPT_N][64];
    snprintf(val[GOPT_START],64,"%s",tr("A 启动"));
    snprintf(val[GOPT_CORE],64,"%s",opt_core_name(a));
    opt_slot_text(a,val[GOPT_SLOT],64);
    if(opt_cht_on>=0) snprintf(val[GOPT_CHEATS],64,tr("已启 %d / %d"),opt_cht_on,opt_cht_tot);
    else snprintf(val[GOPT_CHEATS],64,"%s",tr("无 .cht 文件"));
    opt_coll_text(a,val[GOPT_COLL],64);
    snprintf(val[GOPT_FAV],64,"%s",(a->fav&&a->fav[a->opt_game])?tr("是"):tr("否"));
    for(int r=GOPT_GOV;r<=GOPT_VTHREAD;r++) snprintf(val[r],64,"%s",opt_tuning_val(r));
    snprintf(val[GOPT_HIDE],64,"%s",tr("从列表拿掉"));
    const int vis=6;
    int top=a->opts_sel-2;
    if(top<0) top=0;
    if(top>GOPT_N-vis) top=GOPT_N-vis;
    for(int j=0;j<vis;j++){
        int i=top+j;
        int y=184+j*46, sel=(i==a->opts_sel);
        int is_cycle=(i==GOPT_CORE||i==GOPT_SLOT||(i>=GOPT_GOV&&i<=GOPT_VTHREAD));
        int is_active=(i==GOPT_CORE&&a->opt_core[0])||(i==GOPT_CHEATS&&opt_cht_on>0)||opt_tuning_active(i)||(i==GOPT_FAV&&a->fav&&a->fav[a->opt_game]);
        if(i==GOPT_START&&sel){
            fill_round(c,32,y,656,40,12,p.accent);
            draw_text(a,54,y+10,18,rgb(20,20,24),labels[i]);
            if(a->opt_bios==2)
                draw_text_right(a,664,y+11,14,rgb(90,10,10),tr("BIOS 未找到"));
            else
                draw_text_right(a,664,y+11,16,rgb(20,20,24),val[i]);
            continue;
        }
        fill_round(c,32,y,656,40,12,rgb(30,31,38));
        if(sel) ui_sel_row(a,32,y,656,40);
        else stroke_round(c,32,y,656,40,12,p.text,22);
        draw_text(a,54,y+10,18,sel?p.text:(is_active?p.text:p.dim),labels[i]);
        if(i==GOPT_START&&a->opt_bios==2){
            draw_text_right(a,664,y+11,14,rgb(235,90,80),tr("BIOS 未找到"));
        } else if(is_cycle){
            char vb[80];
            if(sel) snprintf(vb,sizeof(vb),"\xE2\x80\xB9 %s \xE2\x80\xBA",val[i]);
            else snprintf(vb,sizeof(vb),"%s",val[i]);
            draw_text_right(a,664,y+11,16,sel?p.text:(is_active?p.accent:p.dim),vb);
        } else if(i==GOPT_COLL||i==GOPT_CHEATS){
            draw_text_right(a,648,y+11,16,sel?p.text:(is_active?p.accent:p.dim),val[i]);
            draw_text_right(a,668,y+10,16,sel?p.accent:p.dim,"\xE2\x80\xBA");
        } else {
            draw_text_right(a,664,y+11,16,sel?p.text:(is_active?p.accent:p.dim),val[i]);
        }
    }
    ui_scrollbar(a,184,vis*46-6,vis,GOPT_N,a->opts_sel);
    /* state preview card: thumbnail + when it was taken */
    int slot=opt_slot_value(a);
    fill_round(c,32,470,656,166,14,rgb(26,27,34));
    stroke_round(c,32,470,656,166,14,p.text,30);
    if(slot>=0){
        char sp[900]; state_path(a,slot,sp,sizeof(sp));
        struct stat st; char when[64]="",sz[32]="";
        if(stat(sp,&st)==0){ struct tm tm; localtime_r(&st.st_mtime,&tm);
            strftime(when,sizeof(when),"%Y-%m-%d %H:%M",&tm);
            ui_fmt_bytes((long long)st.st_size,sz,(int)sizeof(sz)); }
        fill_round(c,46,482,144,142,10,rgb(18,19,24)); stroke_round(c,46,482,144,142,10,p.text,36);
        if(a->opt_thumb){
            int tw=a->opt_thumb_w, th=a->opt_thumb_h;
            int cw=tw<140?tw:140, ch=th<138?th:138;
            int x=46+(144-cw)/2, y=482+(142-ch)/2;
            for(int yy=0;yy<ch;yy++)
                memcpy(c->p+(size_t)(y+yy)*c->stride+x,a->opt_thumb+(size_t)yy*tw,(size_t)cw*sizeof(px_t));
        } else draw_text_center(a,118,546,13,p.dim,tr("没有缩略图"));
        draw_text(a,210,492,17,p.text,tr("存档预览"));
        draw_text(a,210,522,14,p.dim,when);
        draw_text(a,210,546,14,p.dim,sz);
        draw_text(a,210,578,13,p.accent,tr("启动时从这一槽读取"));
    } else {
        draw_text(a,54,518,16,p.dim,tr("还没有存档 · 游戏里按热键保存"));
        draw_text(a,54,552,13,p.dim,tr("单游戏参数（CPU / 比例 / 整数缩放 / 回溯等）仅作用于本游戏"));
    }
    static const char *hk[]={"↑↓","←→","A","Y","B"};
    static const char *hl[]={"选择","调整","执行","详情","返回"};
    ui_footer_hints(a,p,664,hk,hl,5);
}
static void opt_hide(App*a){
    int gi=a->opt_game;
    if(gi<0||gi>=a->ngames||!a->config[0]){ ui_show_toast(a,"没有选中的游戏"); return; }
    char path[512];
    int k=snprintf(path,sizeof(path),"%s/hidden.txt",a->config);
    if(k<=0||k>=(int)sizeof(path)||hidden_set(path,a->games[gi].rom,1)!=0){
        ui_show_toast(a,"隐藏失败");
        return;
    }
    hidden_load(a);
    build_list(a);
    if(a->list_pos<0) a->list_pos=0;
    if(a->nlist>0&&a->list_pos>=a->nlist) a->list_pos=a->nlist-1;
    if(a->nlist<=0) a->list_pos=0;
    list_sync(a);
    a->screen=SCR_HOME;
    ui_show_toast(a,"已隐藏");
    a->dirty=1;
}
static void gameopts_key(App*a,int key){
    if(key==K_UP) a->opts_sel=(a->opts_sel+GOPT_N-1)%GOPT_N;
    else if(key==K_DOWN) a->opts_sel=(a->opts_sel+1)%GOPT_N;
    else if(key==K_LEFT||key==K_RIGHT){
        int d=(key==K_RIGHT)?1:-1;
        if(a->opts_sel==GOPT_CORE) opt_core_step(a,d);
        else if(a->opts_sel==GOPT_SLOT) opt_slot_step(a,d);
        else if(a->opts_sel>=GOPT_GOV&&a->opts_sel<=GOPT_VTHREAD) opt_tuning_step(a,a->opts_sel,d);
    }
    else if(key==K_A){
        if(a->opts_sel==GOPT_START){
            int slot=opt_slot_value(a);
            if(slot>=0) opt_entry_write(a,slot);
            a->screen=SCR_HOME; a->dirty=1; ui_launch(a); return;
        }
        else if(a->opts_sel==GOPT_CORE) opt_core_step(a,1);
        else if(a->opts_sel==GOPT_SLOT){ ui_savemgr_open(a, SCR_GAMEOPTS); return; }
        else if(a->opts_sel==GOPT_CHEATS){ ui_cheats_open(a); return; }
        else if(a->opts_sel==GOPT_COLL){ ui_collection_pick(a); return; }
        else if(a->opts_sel==GOPT_FAV) opt_fav_toggle(a);
        else if(a->opts_sel>=GOPT_GOV&&a->opts_sel<=GOPT_VTHREAD) opt_tuning_step(a,a->opts_sel,1);
        else if(a->opts_sel==GOPT_HIDE){ opt_hide(a); return; }
    }
    else if(key==K_X) opt_fav_toggle(a);
    else if(key==K_Y){ ui_game_info(a); return; }
    else if(key==K_B) a->screen=SCR_HOME;
    a->dirty=1;
}
/* Add/remove the current game from named collections. The name keyboard is
 * the shared one (pass_kind=2), so this page only needs the list and one
 * "new collection" row. */
static void open_coll_name(App*a){
    a->pass_kind=2; a->wifi_pass_len=0; a->wifi_pass[0]=0;
    a->wifi_pass_key=0; a->wifi_pass_shift=0; a->wifi_pass_sym=0;
    a->screen=SCR_WIFIPASS; a->dirty=1;
}
void ui_collection_pick(App*a){
    if(a->opt_game<0||a->opt_game>=a->ngames)return;
    a->collpick_sel=0; a->screen=SCR_COLLPICK; a->dirty=1;
}
static void draw_collpick(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_page_header(a,p,tr("合集"),ui_disp_title(&a->games[a->opt_game]));
    int rows=a->ncoll+1;
    for(int i=0;i<rows;i++){
        int y=142+i*54, sel=(i==a->collpick_sel);
        if(sel) ui_sel_row(a,28,y,664,46);
        if(i==a->ncoll){
            draw_text(a,52,y+11,19,sel?p.text:p.dim,tr("新建合集…"));
            continue;
        }
        int on=collection_has(a,i,a->games[a->opt_game].rom);
        int bx=52,by=y+12;
        fill_round(c,bx,by,22,22,6,on?p.accent:rgb(30,31,36));
        stroke_round(c,bx,by,22,22,6,on?p.accent:p.text,on?220:45);
        if(on) draw_text_center(a,bx+11,by+2,16,rgb(20,20,24),"\xE2\x9C\x93");
        draw_text(a,bx+34,y+11,19,sel?p.text:(on?p.text:p.dim),a->coll_name[i]);
        char b[32]; snprintf(b,sizeof(b),"%d",a->coll_start[i+1]-a->coll_start[i]);
        draw_text_right(a,660,y+14,15,p.dim,b);
    }
    const char*hk[]={"A","X","B"}, *hl[]={"加入/移出","新建","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
static void collpick_key(App*a,int key){
    int rows=a->ncoll+1;
    if(key==K_UP) a->collpick_sel=(a->collpick_sel+rows-1)%rows;
    else if(key==K_DOWN) a->collpick_sel=(a->collpick_sel+1)%rows;
    else if(key==K_A||key==K_X){
        if(key==K_X||a->collpick_sel>=a->ncoll){ open_coll_name(a); return; }
        int r=collection_toggle(a,a->collpick_sel,a->games[a->opt_game].rom);
        if(r==1) ui_show_toast(a,tr("已加入 %s"),a->coll_name[a->collpick_sel]);
        else if(r==0) ui_show_toast(a,tr("已移出 %s"),a->coll_name[a->collpick_sel]);
        else ui_show_toast(a,"%s",tr("合集操作失败"));
    }
    else if(key==K_B) a->screen=SCR_GAMEOPTS;
    a->dirty=1;
}
/* ---- NextUI-style game switcher ---------------------------------------
 * Four recent games per page. A = continue the auto save, X = start fresh.
 * The auto save is RetroArch's <rom>.state.auto (written on exit when
 * Settings > Game > Auto save is on). */
static void sw_clear(App*a){
    for(int i=0;i<4;i++){
        if(a->sw_thumb[i]){ free(a->sw_thumb[i]); a->sw_thumb[i]=NULL; }
        a->sw_tw[i]=a->sw_th[i]=0; a->sw_auto[i]=0; a->sw_gi[i]=-1; a->sw_when[i][0]=0;
    }
}
static void sw_load(App*a){
    sw_clear(a);
    int base=a->sw_page*4, shown=0;
    for(int k=0;k<4;k++){
        int r=base+k; if(r>=a->nrecent)break;
        int gi=a->recent[r]; if(gi<0||gi>=a->ngames)continue;
        a->sw_gi[k]=gi; shown++;
        char p[900]; state_path_gi(a,gi,10,p,sizeof(p));
        struct stat st;
        int w=0,h=0,c=0; unsigned char*rgba=NULL;
        if(stat(p,&st)==0&&S_ISREG(st.st_mode)){
            a->sw_auto[k]=1;
            struct tm tm; localtime_r(&st.st_mtime,&tm);
            snprintf(a->sw_when[k],sizeof(a->sw_when[k]),"%02d-%02d %02d:%02d",
                     tm.tm_mon+1,tm.tm_mday,tm.tm_hour,tm.tm_min);
            char tp[950]; snprintf(tp,sizeof(tp),"%s.png",p);
            rgba=stbi_load(tp,&w,&h,&c,3);
        }
        /* Fall back to the game's cover art when there is no save-state screenshot
         * so switcher cards stay visual instead of empty black boxes. */
        if(!rgba&&a->games[gi].img[0]) rgba=stbi_load(a->games[gi].img,&w,&h,&c,3);
        if(rgba&&w>0&&h>0){
            const int bw=300,bh=188;
            double sc=(double)bw/w; double sy=(double)bh/h; if(sy<sc)sc=sy;
            int tw=(int)(w*sc),th=(int)(h*sc); if(tw<1)tw=1; if(th<1)th=1;
            a->sw_thumb[k]=malloc((size_t)tw*th*sizeof(px_t));
            if(a->sw_thumb[k]){
                a->sw_tw[k]=tw; a->sw_th[k]=th;
                for(int y=0;y<th;y++) for(int x=0;x<tw;x++){
                    int sx=x*w/tw, sy2=y*h/th;
                    const unsigned char*q=rgba+((size_t)sy2*w+sx)*3;
                    a->sw_thumb[k][(size_t)y*tw+x]=rgb(q[0],q[1],q[2]);
                }
            }
            stbi_image_free(rgba);
        }
        fprintf(stderr,"switcher: slot %d gi=%d auto=%d\n",k,gi,a->sw_auto[k]);
    }
    fprintf(stderr,"switcher: %d recent, page %d, %d shown\n",a->nrecent,a->sw_page,shown);
}
void ui_switcher(App*a){
    if(a->nrecent<=0){ ui_show_toast(a,"%s",tr("还没有玩过的游戏")); return; }
    int back=(a->screen==SCR_SWITCHER)?SCR_APPS:a->screen;
    a->sw_back=back; a->sw_page=0; a->sw_sel=0;
    sw_load(a); a->screen=SCR_SWITCHER; a->dirty=1;
}
static void sw_launch(App*a,int resume){
    int idx=a->sw_sel; if(idx<0||idx>3)return;
    int gi=a->sw_gi[idx]; if(gi<0||gi>=a->ngames)return;
    if(resume&&a->sw_auto[idx]) opt_entry_write(a,10);
    else {
        char p[600];
        snprintf(p,sizeof(p),"%s/entry-auto",a->config); remove(p);
        snprintf(p,sizeof(p),"%s/entry-slot",a->config); remove(p);
    }
    ui_launch_game(a,gi);
}
static void sw_key(App*a,int key){
    int pages=(a->nrecent+3)/4; if(pages<1)pages=1;
    if(key==K_LEFT){ if(a->sw_sel%2>0)a->sw_sel--; }
    else if(key==K_RIGHT){ if(a->sw_sel%2==0&&a->sw_gi[a->sw_sel+1]>=0)a->sw_sel++; }
    else if(key==K_UP){ if(a->sw_sel>=2)a->sw_sel-=2; }
    else if(key==K_DOWN){ if(a->sw_sel<2&&a->sw_gi[a->sw_sel+2]>=0)a->sw_sel+=2; }
    else if(key==K_L){ if(a->sw_page>0){ a->sw_page--; a->sw_sel=0; sw_load(a); } }
    else if(key==K_R){ if(a->sw_page+1<pages){ a->sw_page++; a->sw_sel=0; sw_load(a); } }
    else if(key==K_A) sw_launch(a,1);
    else if(key==K_X) sw_launch(a,0);
    else if(key==K_B){ sw_clear(a); a->screen=a->sw_back; }
    a->dirty=1;
}
static void draw_switcher(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_page_header(a,p,tr("游戏切换"),tr("最近玩过 · A 继续 · X 重新开始"));
    for(int k=0;k<4;k++){
        int gi=a->sw_gi[k]; if(gi<0)continue;
        int x=40+(k%2)*330, y=144+(k/2)*256, w=310, h=242;
        int sel=(k==a->sw_sel);
        if(sel) fill_round_alpha(c,x-3,y-3,w+6,h+6,19,p.accent,28);
        fill_round(c,x,y,w,h,16,sel?mix(theme(a)->tile_top,p.accent,35):rgb(32,33,39));
        stroke_round(c,x,y,w,h,16,sel?p.accent:p.text,sel?230:35);
        fill_round(c,x+5,y+5,w-10,186,12,rgb(18,19,24));
        if(a->sw_thumb[k]){
            int tx=x+5+(300-a->sw_tw[k])/2, ty=y+5+(186-a->sw_th[k])/2;
            for(int yy=0;yy<a->sw_th[k]&&yy<186;yy++)
                memcpy(c->p+(size_t)(ty+yy)*c->stride+tx,
                       a->sw_thumb[k]+(size_t)yy*a->sw_tw[k],
                       (size_t)a->sw_tw[k]*sizeof(px_t));
        } else draw_text_center(a,x+w/2,y+88,15,p.dim,tr("无预览"));
        if(a->sw_auto[k]){
            fill_round(c,x+14,y+14,92,26,8,p.accent);
            draw_text_center(a,x+60,y+18,13,rgb(20,20,24),tr("自动存档"));
        }
        char t[160];
        const char*tt=ui_fit_text(a,18,ui_disp_title(&a->games[gi]),w-20,t,sizeof(t));
        draw_text(a,x+10,y+198,18,sel?p.text:(a->sw_auto[k]?p.text:p.dim),tt);
        char st[80];
        if(a->sw_auto[k]) snprintf(st,sizeof(st),"%s · %s",tr("自动存档"),a->sw_when[k]);
        else snprintf(st,sizeof(st),"%s",tr("无自动存档 · A 从头开始"));
        draw_text(a,x+10,y+222,12,p.dim,st);
    }
    int pages=(a->nrecent+3)/4; if(pages<1)pages=1;
    char pn[32]; snprintf(pn,sizeof(pn),"%d / %d",a->sw_page+1,pages);
    draw_text_right(a,680,670,14,p.dim,pn);
    static const char *hk[]={"A","X","L/R","B"};
    static const char *hl[]={"继续","重新开始","翻页","返回"};
    ui_footer_hints(a,p,664,hk,hl,4);
}
/* ---- game info page: offline metadata + local screenshot ---------------- */
static void meta_shot_clear(App*a){
    if(a->meta_shot){ free(a->meta_shot); a->meta_shot=NULL; }
    a->meta_w=a->meta_h=0;
}
static void fmt_date(const char*s,char*out,int n){
    if(!s||!*s){ out[0]=0; return; }
    int digits=1;
    for(int i=0;i<8;i++) if(s[i]<'0'||s[i]>'9'){ digits=0; break; }
    if(digits&&strlen(s)>=8) snprintf(out,n,"%.4s-%.2s-%.2s",s,s+4,s+6);
    else snprintf(out,n,"%s",s);
}
static int gi_next(const unsigned char**sp){
    const unsigned char*p=*sp; int c=*p; int n=1;
    if((c&0xE0)==0xC0)n=2; else if((c&0xF0)==0xE0)n=3; else if((c&0xF8)==0xF0)n=4;
    for(int i=1;i<n;i++) if(!p[i]){ n=i; break; }
    *sp=p+n; return n;
}
static void info_load(App*a){
    meta_shot_clear(a);
    meta_load(a->games[a->opt_game].rom,&a->meta);
    if(a->meta.has_image){
        int w=0,h=0,c=0; unsigned char*rgba=stbi_load(a->meta.image,&w,&h,&c,3);
        if(rgba&&w>0&&h>0){
            const int bw=300,bh=200;
            double sc=(double)bw/w, sy=(double)bh/h; if(sy<sc)sc=sy;
            int tw=(int)(w*sc),th=(int)(h*sc); if(tw<1)tw=1; if(th<1)th=1;
            a->meta_shot=malloc((size_t)tw*th*sizeof(px_t));
            if(a->meta_shot){
                a->meta_w=tw; a->meta_h=th;
                for(int y=0;y<th;y++) for(int x=0;x<tw;x++){
                    int sx=x*w/tw, sy2=y*h/th;
                    const unsigned char*q=rgba+((size_t)sy2*w+sx)*3;
                    a->meta_shot[(size_t)y*tw+x]=rgb(q[0],q[1],q[2]);
                }
            }
            stbi_image_free(rgba);
        }
    }
    fprintf(stderr,"gameinfo: desc=%d image=%d video=%d\n",
            a->meta.has_desc,a->meta.has_image,a->meta.has_video);
}
void ui_game_info(App*a){
    if(a->opt_game<0||a->opt_game>=a->ngames)return;
    a->info_back=(a->screen==SCR_GAMEINFO)?SCR_GAMEOPTS:a->screen;
    info_load(a); a->screen=SCR_GAMEINFO; a->dirty=1;
}
static void draw_paragraph(App*a,int x,int y,int w,int size,int lh,px_t col,const char*s,int maxlines){
    const unsigned char*p=(const unsigned char*)s;
    char line[512]=""; int ll=0,ln=0,last_sp=-1;
    while(*p&&ln<maxlines){
        if(*p=='\n'){
            draw_text(a,x,y+ln*lh,size,col,line);
            line[0]=0; ll=0; last_sp=-1; ln++; p++; continue;
        }
        const unsigned char*st=p; int n=gi_next(&p);
        if(ll+n>=(int)sizeof(line)-1){ draw_text(a,x,y+ln*lh,size,col,line); line[0]=0; ll=0; last_sp=-1; ln++; if(ln>=maxlines)break; }
        char tmp[512]; memcpy(tmp,line,ll); memcpy(tmp+ll,st,n); tmp[ll+n]=0;
        if(ll>0&&text_width(a,size,tmp)>w){
            /* Break ASCII/Latin runs at the last space instead of splitting a word. */
            if(n==1&&st[0]>0x20&&st[0]<0x7F&&last_sp>0){
                int tail_len=ll-(last_sp+1);
                char tail[512];
                if(tail_len>0) memcpy(tail,line+last_sp+1,(size_t)tail_len);
                line[last_sp]=0;
                draw_text(a,x,y+ln*lh,size,col,line);
                ln++;
                if(ln>=maxlines){ ll=0; break; }
                ll=0; last_sp=-1;
                if(tail_len>0){ memcpy(line,tail,(size_t)tail_len); ll=tail_len; }
                memcpy(line+ll,st,n); ll+=n; line[ll]=0;
            } else {
                draw_text(a,x,y+ln*lh,size,col,line);
                line[0]=0; ll=0; last_sp=-1; ln++;
                if(ln>=maxlines)break;
                if(!(n==1&&st[0]==' ')){ memcpy(line,st,n); ll=n; line[ll]=0; }
            }
        } else {
            if(n==1&&st[0]==' ') last_sp=ll;
            memcpy(line+ll,st,n); ll+=n; line[ll]=0;
        }
    }
    if(ll>0&&ln<maxlines) draw_text(a,x,y+ln*lh,size,col,line);
}
static void draw_gameinfo(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    if(!a->games||a->opt_game<0||a->opt_game>=a->ngames){
        ui_page_header(a,p,tr("游戏详情"),NULL);
        draw_text_center(a,360,320,20,p.dim,"没有选中的游戏");
        return;
    }
    Game*g=&a->games[a->opt_game]; System*s=&a->systems[g->sys];
    ui_page_header(a,p,tr("游戏详情"),s->name);
    char t[192]; const char*tt=ui_fit_text(a,25,ui_disp_title(g),640,t,sizeof(t));
    draw_text(a,40,136,25,p.text,tt);
    /* screenshot */
    fill_round(c,40,186,300,200,14,rgb(20,21,26)); stroke_round(c,40,186,300,200,14,p.text,40);
    if(a->meta_shot){
        int tx=40+(300-a->meta_w)/2, ty=186+(200-a->meta_h)/2;
        for(int yy=0;yy<a->meta_h;yy++)
            memcpy(c->p+(size_t)(ty+yy)*c->stride+tx,a->meta_shot+(size_t)yy*a->meta_w,
                   (size_t)a->meta_w*sizeof(px_t));
    } else draw_text_center(a,190,276,14,p.dim,tr("无截图"));
    /* right-side fields inside a subtle card */
    fill_round_alpha(c,358,186,322,200,14,p.text,8);
    stroke_round(c,358,186,322,200,14,p.text,20);
    char b[320],date[40];
    int y=200;
    if(a->meta.genre[0]){ char f[300]; snprintf(b,sizeof(b),"%s: %s",tr("类型"),a->meta.genre); draw_text(a,374,y,15,p.dim,ui_fit_text(a,15,b,290,f,sizeof(f))); y+=30; }
    if(a->meta.developer[0]){ char f[300]; snprintf(b,sizeof(b),"%s: %s",tr("开发"),a->meta.developer);
        draw_text(a,374,y,15,p.dim,ui_fit_text(a,15,b,290,f,sizeof(f))); y+=30; }
    if(a->meta.publisher[0]){ char f[300]; snprintf(b,sizeof(b),"%s: %s",tr("发行"),a->meta.publisher);
        draw_text(a,374,y,15,p.dim,ui_fit_text(a,15,b,290,f,sizeof(f))); y+=30; }
    if(a->meta.release[0]){ fmt_date(a->meta.release,date,sizeof(date)); snprintf(b,sizeof(b),"%s: %s",tr("发售"),date);
        draw_text(a,374,y,15,p.dim,b); y+=30; }
    if(a->meta.rating[0]){ double r=atof(a->meta.rating); snprintf(b,sizeof(b),"%s: %.1f / 5",tr("评分"),r*5.0);
        draw_text(a,374,y,15,p.dim,b); y+=30; }
    if(a->meta.players[0]){ snprintf(b,sizeof(b),"%s: %s",tr("人数"),a->meta.players); draw_text(a,374,y,15,p.dim,b); y+=30; }
    if(a->meta.has_video){ snprintf(b,sizeof(b),"%s: %s · L %s",tr("视频"),tr("有"),tr("播放")); draw_text(a,374,y,15,p.dim,b); y+=30; }
    char sp[900];
    state_path_gi(a,a->opt_game,10,sp,sizeof(sp)); struct stat st;
    if(stat(sp,&st)==0){
        struct tm tm; localtime_r(&st.st_mtime,&tm);
        snprintf(b,sizeof(b),"%s: %s %02d-%02d %02d:%02d",tr("存档"),tr("自动存档"),tm.tm_mon+1,tm.tm_mday,tm.tm_hour,tm.tm_min);
        draw_text(a,374,y,15,p.accent,b);
    }
    /* description */
    draw_text(a,40,406,15,p.accent,tr("简介"));
    if(a->meta.has_desc) draw_paragraph(a,40,434,640,16,24,p.text,a->meta.desc,8);
    else draw_text(a,40,434,14,p.dim,tr("没有简介 · 把 gamelist.xml 或 <游戏名>.txt 放到 ROM 目录"));
    static const char *hk[]={"A","X","Y","L","B"};
    static const char *hl[]={"开始","收藏","刮削","视频","返回"};
    ui_footer_hints(a,p,664,hk,hl,5);
}
static void info_key(App*a,int key){
    if(key==K_B){ meta_shot_clear(a); a->screen=a->info_back; }
    else if(key==K_A) ui_launch_game(a,a->opt_game);
    else if(key==K_X) opt_fav_toggle(a);
    else if(key==K_Y){
        if(a->opt_game<0||a->opt_game>=a->ngames)return;
        char msg[160];
        int rc=scrape_game(a->games[a->opt_game].rom,a->systems[a->games[a->opt_game].sys].id,
                           a->config,msg,sizeof(msg));
        ui_show_toast(a,"%s",msg);
        if(rc==0) info_load(a);
    }
    else if(key==K_L){
        if(!a->meta.has_video) ui_show_toast(a,"%s",tr("没有视频 · 刮削时可记录 URL，或放 media/videos/<游戏名>.mp4"));
        else {
            char msg[160];
            video_play(a->meta.video,msg,sizeof(msg));
            ui_show_toast(a,"%s",msg);
        }
    }
    a->dirty=1;
}
/* ---- in-game quick menu -------------------------------------------------
 * POWER daemon's MENU+SELECT saves the state, screenshots and quits the game;
 * the launcher comes back here. Continue/load relaunch the same ROM with the
 * existing entry-auto/entry-slot one-shot, so the game resumes where it was.
 * There is no live overlay: RetroArch owns the display (docs/ingame.md). */
static int qm_current_game(App*a){
    if(a->qm_game>=0&&a->qm_game<a->ngames) return a->qm_game;
    if(a->set.last_game>=0&&a->set.last_game<a->ngames) return a->set.last_game;
    if(a->list&&a->nlist>0) return a->list[a->list_pos];
    return -1;
}
static void qm_launch(App*a,int slot){
    int gi=qm_current_game(a);
    if(gi<0){ ui_show_toast(a,"%s",tr("没有可继续的游戏")); return; }
    a->opt_game=gi;
    if(slot<0){
        char p[600];
        snprintf(p,sizeof(p),"%s/entry-auto",a->config); remove(p);
        snprintf(p,sizeof(p),"%s/entry-slot",a->config); remove(p);
    } else opt_entry_write(a,slot);
    a->qm_game=gi;
    ui_launch_game(a,gi);
}
void ui_quickmenu(App*a){
    a->qm_game=qm_current_game(a);
    a->qm_sel=0;
    int gi=a->qm_game;
    if(gi>=0){
        int s=qm_newest_slot(save_dir(),a->games[gi].rom);
        a->qm_slot=s>=0?s:0;
        char msg[160];
        int promoted=qm_promote_newest(save_dir(),a->games[gi].rom,msg,sizeof(msg));
        fprintf(stderr,"quickmenu: open game=%d slot=%d rows=5 promote=%d\n",gi,a->qm_slot,promoted);
    } else {
        a->qm_slot=0;
        fprintf(stderr,"quickmenu: open game=-1 slot=0 rows=5 promote=-1\n");
    }
    a->screen=SCR_QUICKMENU; a->dirty=1;
}
static void qm_change_slot(App*a,int d){
    int gi=qm_current_game(a); if(gi<0)return;
    a->qm_slot=(a->qm_slot+d+10)%10;
    char p[900]; state_path_gi(a,gi,a->qm_slot,p,sizeof(p));
    if(access(p,R_OK)!=0) ui_show_toast(a,"%s %d: %s",tr("槽"),a->qm_slot,tr("空"));
    else ui_show_toast(a,"%s %d",tr("槽"),a->qm_slot);
    a->dirty=1;
}
static void qm_key(App*a,int key){
    if(key==K_UP){ a->qm_sel=(a->qm_sel+4)%5; a->dirty=1; }
    else if(key==K_DOWN){ a->qm_sel=(a->qm_sel+1)%5; a->dirty=1; }
    else if(key==K_LEFT||key==K_RIGHT){
        if(a->qm_sel==1||a->qm_sel==2) qm_change_slot(a,key==K_RIGHT?1:-1);
    }
    else if(key==K_B){ a->screen=SCR_HOME; a->dirty=1; }
    else if(key==K_A){
        int gi=qm_current_game(a);
        if(gi<0){ ui_show_toast(a,"%s",tr("没有可继续的游戏")); return; }
        char p[900];
        if(a->qm_sel==0){
            state_path_gi(a,gi,10,p,sizeof(p));
            qm_launch(a,access(p,R_OK)==0?10:-1);
        } else if(a->qm_sel==1){
            state_path_gi(a,gi,a->qm_slot,p,sizeof(p));
            if(access(p,R_OK)!=0){ ui_show_toast(a,"%s %d: %s",tr("槽"),a->qm_slot,tr("空")); return; }
            qm_launch(a,a->qm_slot);
        } else if(a->qm_sel==2){
            char msg[160];
            qm_save_slot(save_dir(),a->games[gi].rom,a->qm_slot,msg,sizeof(msg));
            ui_show_toast(a,"%s",msg);
            a->dirty=1;
        } else if(a->qm_sel==3){
            a->opt_game=gi; ui_game_info(a);
        } else {
            a->screen=SCR_HOME; a->dirty=1;
        }
    }
}
static void draw_quickmenu(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    int gi=qm_current_game(a);
    Game*g=gi>=0?&a->games[gi]:NULL;
    ui_page_header(a,p,tr("快捷菜单"),g?ui_disp_title(g):tr("已暂停"));
    if(g){
        fill_round(c,40,140,640,92,16,rgb(30,31,38));
        stroke_round(c,40,140,640,92,16,p.text,22);
        draw_text(a,64,154,20,p.accent,tr("游戏已暂停"));
        char st[220];
        char sp[900]; int s=qm_newest_slot(save_dir(),g->rom);
        if(s>=0){
            state_path_gi(a,gi,s,sp,sizeof(sp)); struct stat sb;
            if(stat(sp,&sb)==0){
                struct tm tm; localtime_r(&sb.st_mtime,&tm);
                snprintf(st,sizeof(st),"slot %d · %02d-%02d %02d:%02d",s,tm.tm_mon+1,tm.tm_mday,tm.tm_hour,tm.tm_min);
            } else snprintf(st,sizeof(st),"%s","slot ?");
        } else snprintf(st,sizeof(st),"%s",tr("没有即时存档，继续会从头启动"));
        draw_text(a,64,180,16,p.dim,st);
        draw_text(a,64,204,13,p.dim,
            tr(s>=0?"暂停时已保存状态并截图":"从游戏内 MENU+SELECT 退出会自动存档"));
    }
    const char*labels[5]={tr("继续游戏"),tr("读取状态"),tr("保存到槽位"),tr("游戏详情"),tr("退出到菜单")};
    char vals[5][64];
    int have_auto=0;
    if(g){ char sp[900]; state_path_gi(a,gi,10,sp,sizeof(sp)); have_auto=access(sp,R_OK)==0; }
    snprintf(vals[0],sizeof(vals[0]),"%s",tr(have_auto?"最新存档":"从头开始"));
    snprintf(vals[1],sizeof(vals[1]),"%s %d",tr("槽"),a->qm_slot);
    snprintf(vals[2],sizeof(vals[2]),"%s %d",tr("槽"),a->qm_slot);
    snprintf(vals[3],sizeof(vals[3]),"%s",tr("A 查看"));
    snprintf(vals[4],sizeof(vals[4]),"%s",tr("回到游戏列表"));
    for(int i=0;i<5;i++){
        int y=254+i*64, sel=(i==a->qm_sel);
        if(sel) ui_sel_row(a,28,y,664,54);
        draw_text(a,52,y+13,20,sel?p.text:p.dim,labels[i]);
        draw_text_right(a,668,y+15,17,sel?p.text:p.dim,vals[i]);
    }
    static const char *hk[]={"↑↓","A","←→","B"};
    static const char *hl[]={"选择","执行","槽位","返回"};
    ui_footer_hints(a,p,664,hk,hl,4);
}
/* ---- LAN save sharing ---------------------------------------------------
 * Starts `tsuchi --saveserve` as a detached child: an HTTP server for this
 * console's save states and battery saves. "Send" POSTs the current game's
 * saves to another handheld running the same page. No auth: trusted LAN only,
 * only save extensions, 64 MB cap (docs/saveshare.md). */
static int share_pid(void){
    FILE *f=fopen(TS_SAVESHARE_PID,"r");
    if(!f) return 0;
    int pid=0;
    if(fscanf(f,"%d",&pid)!=1) pid=0;
    fclose(f);
    if(pid>0&&kill(pid,0)==0) return pid;
    return 0;
}
static void share_addr_file(App*a,const char *file,char *host,int hn,int *port){
    host[0]=0; *port=8787;
    char p[700]; snprintf(p,sizeof(p),"%s/%s",a->config,file);
    FILE *f=fopen(p,"r"); if(!f)return;
    char line[300];
    if(fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        char *s=line; while(*s==' '||*s=='\t')s++;
        char *c=strrchr(s,':');
        if(c){ *c=0; int v=atoi(c+1); if(v>0&&v<65536)*port=v; }
        snprintf(host,(size_t)hn,"%s",s);
    }
    fclose(f);
}
static void share_peer(App*a,char *host,int hn,int *port){ share_addr_file(a,"save-peer.txt",host,hn,port); }
static void share_start(App*a){
    if(share_pid()){ ui_show_toast(a,"%s","共享已经在运行"); return; }
    char dir[400],inc[500],logp[200];
    snprintf(dir,sizeof(dir),"%s",save_dir());
    snprintf(inc,sizeof(inc),"%s/incoming",dir);
    mkdir(inc,0755);
    snprintf(logp,sizeof(logp),TS_SAVESHARE_LOG);
    pid_t p=fork();
    if(p==0){
        setsid();
        int fd=open(logp,O_WRONLY|O_CREAT|O_APPEND,0600);
        if(fd>=0){ dup2(fd,1); dup2(fd,2); if(fd>2)close(fd); }
        for(int i=3;i<64;i++) close(i);   /* do not hold the launcher's fds */
        execl("/proc/self/exe","tsuchi","--saveserve",dir,inc,"8787",(char*)NULL);
        _exit(127);
    }
    if(p<0){ ui_show_toast(a,"%s","无法启动共享"); return; }
    for(int i=0;i<20&&!share_pid();i++) usleep(50*1000);
    if(share_pid()) ui_show_toast(a,"%s",tr("共享已开启"));
    else ui_show_toast(a,"%s: " TS_SAVESHARE_LOG,tr("启动失败"));
    a->dirty=1;
}
static void share_stop(App*a){
    int pid=share_pid();
    if(pid>0) kill(pid,SIGTERM);
    remove(TS_SAVESHARE_PID);
    ui_show_toast(a,"%s",tr("共享已关闭"));
    a->dirty=1;
}
static int share_count(App*a){
    char inc[500]; snprintf(inc,sizeof(inc),"%s/incoming",save_dir());
    return saveshare_incoming_count(inc);
}
static void share_send_game(App*a){
    int gi=qm_current_game(a);
    if(gi<0){ ui_show_toast(a,"%s",tr("没有可发送的游戏")); return; }
    char host[160]; int port=8787;
    share_peer(a,host,sizeof(host),&port);
    if(!host[0]){ ui_show_toast(a,"%s",tr("先配置 save-peer.txt：对方 IP[:端口]")); return; }
    char stem[320]; path_stem(a->games[gi].rom,stem,sizeof(stem));
    char msg[240];
    saveshare_send_game(host,port,save_dir(),stem,msg,sizeof(msg));
    ui_show_toast(a,"%s",msg);
    a->dirty=1;
}
static void share_computer(App*a){
    if(!share_pid()) share_start(a);
    char url[220];
    snprintf(url,sizeof(url),"http://%s:8787/",a->wifi_ip[0]?a->wifi_ip:"<本机IP>");
    ui_show_toast(a,"%s: %s",tr("电脑浏览器打开"),url);
    a->share_pid=share_pid();
    a->dirty=1;
}
static void share_import(App*a){
    char dir[400],inc[500],msg[200];
    snprintf(dir,sizeof(dir),"%s",save_dir());
    snprintf(inc,sizeof(inc),"%s/incoming",dir);
    saveshare_import(dir,inc,msg,sizeof(msg));
    ui_show_toast(a,"%s",msg);
    a->dirty=1;
}
void ui_saveshare(App*a){
    a->share_back=a->screen; a->share_sel=0;
    a->share_pid=share_pid();
    fprintf(stderr,"saveshare page: running=%d incoming=%d\n",a->share_pid?1:0,share_count(a));
    a->screen=SCR_SAVESHARE; a->dirty=1;
}
static void share_key(App*a,int key){
    if(key==K_UP){ a->share_sel=(a->share_sel+4)%5; a->dirty=1; }
    else if(key==K_DOWN){ a->share_sel=(a->share_sel+1)%5; a->dirty=1; }
    else if(key==K_X){ a->share_pid=share_pid(); ui_show_toast(a,"%s",tr("已刷新")); a->dirty=1; }
    else if(key==K_B){ a->screen=a->share_back; a->dirty=1; }
    else if(key==K_A){
        if(a->share_sel==0){ if(share_pid()) share_stop(a); else share_start(a); }
        else if(a->share_sel==1) share_send_game(a);
        else if(a->share_sel==2) share_computer(a);
        else if(a->share_sel==3) share_import(a);
        else ui_show_toast(a,"%s","电脑不用装软件：浏览器打开地址，就能下载存档，或选文件发送到游戏机。");
        a->share_pid=share_pid();
        a->dirty=1;
    }
}
static void draw_saveshare(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    int gi=qm_current_game(a);
    Game*g=gi>=0?&a->games[gi]:NULL;
    ui_page_header(a,p,tr("存档共享"),g?ui_disp_title(g):tr("全部存档"));
    int pid=share_pid();
    px_t okc=rgb(78,200,128);
    fill_round(c,40,136,640,114,16,pid?rgb(28,42,35):rgb(30,31,38));
    stroke_round(c,40,136,640,114,16,pid?okc:p.text,pid?110:34);
    fill_round(c,62,159,8,8,4,pid?okc:p.dim);
    draw_text(a,80,151,20,pid?okc:p.text,pid?tr("共享已开启"):tr("共享未开启"));
    if(pid){
        char url[220];
        snprintf(url,sizeof(url),"http://%s:8787/",a->wifi_ip[0]?a->wifi_ip:"<本机 IP>");
        draw_text(a,62,182,22,p.text,url);
        draw_text(a,62,216,14,p.dim,tr("电脑 / 手机 / 另一台 TsuchiOS 用浏览器打开即可下载"));
    } else {
        draw_text(a,62,184,15,p.dim,tr("A 开启后，本机存档可通过局域网下载"));
        draw_text(a,62,212,14,p.dim,tr("电脑或另一台游戏机都能连；只共享存档文件"));
    }
    char host[160]; int port=8787;
    share_peer(a,host,sizeof(host),&port);
    int inc=share_count(a);
    char peer[200];
    snprintf(peer,sizeof(peer),"%s",host[0]?host:tr("未配置 save-peer.txt"));
    const char*labels[5]={pid?tr("关闭共享"):tr("开启共享"),tr("发送到游戏机"),tr("电脑网页互传"),tr("导入已接收"),tr("说明")};
    char vals[5][200];
    snprintf(vals[0],sizeof(vals[0]),"%s","8787");
    snprintf(vals[1],sizeof(vals[1]),"%s",peer);
    snprintf(vals[2],sizeof(vals[2]),"%s",tr("浏览器上传/下载"));
    snprintf(vals[3],sizeof(vals[3]),"%d",inc);
    snprintf(vals[4],sizeof(vals[4]),"%s","局域网 · 无账号");
    for(int i=0;i<5;i++){
        int y=274+i*66, sel=(i==a->share_sel);
        if(sel) ui_sel_row(a,28,y-4,664,54);
        draw_text(a,50,y+8,20,sel?p.text:p.dim,labels[i]);
        char v[200]; const char*vv=ui_fit_text(a,16,vals[i],340,v,sizeof(v));
        draw_text_right(a,668,y+11,16,sel?p.text:p.dim,vv);
    }
    static const char *hk[]={"↑↓","A","X","B"};
    static const char *hl[]={"选择","执行","刷新","返回"};
    ui_footer_hints(a,p,664,hk,hl,4);
}
/* ---- theme package manager ----------------------------------------------
 * Lists built-in/file themes, local zip packages in <assets>/themes/ and
 * entries from <config>/theme-store.txt or <assets>/themes/store.txt.
 * A applies a theme, imports a local zip, or downloads a store entry. */
enum { TR_THEME, TR_ZIP, TR_STORE, TR_CATALOG };
typedef struct { int kind, idx; char name[96], arg[700], sub[120]; } ThemeRow;
static ThemeRow trows[48]; static int ntrows;
static int tcmp(const void*x,const void*y){ return strcmp(*(char*const*)x,*(char*const*)y); }
static void themes_dir_path(App*a,char*out,int n){ snprintf(out,n,"%s/themes",a->assets); }
static void trow_add(int kind,int idx,const char*name,const char*arg){
    if(ntrows>=48)return;
    ThemeRow*r=&trows[ntrows++];
    r->kind=kind; r->idx=idx; r->sub[0]=0;
    snprintf(r->name,sizeof(r->name),"%s",name);
    snprintf(r->arg,sizeof(r->arg),"%s",arg?arg:"");
}
static int catalog_url_file(const char*p,char*out,int n){
    FILE*f=fopen(p,"r"); if(!f)return 0;
    char line[1400];
    while(fgets(line,sizeof(line),f)){
        char*q=line; while(*q==' '||*q=='\t')q++;
        if(strncmp(q,"catalog=",8))continue;
        char*v=q+8; v[strcspn(v,"\r\n")]=0;
        while(*v==' '||*v=='\t')v++;
        size_t L=strlen(v); while(L&&(v[L-1]==' '||v[L-1]=='\t'))v[--L]=0;
        if(!strncmp(v,"http://",7)||!strncmp(v,"https://",8)){snprintf(out,n,"%s",v);fclose(f);return 1;}
    }
    fclose(f); return 0;
}
static int theme_catalog_url(App*a,char*out,int n){
    char p[700]; out[0]=0;
    snprintf(p,sizeof(p),"%s/theme-store.conf",a->config);
    if(catalog_url_file(p,out,n))return 1;
    snprintf(p,sizeof(p),"%s/themes/theme-store.conf",a->assets);
    return catalog_url_file(p,out,n);
}
static void themes_scan_rows(App*a){
    ntrows=0;
    for(int i=0;i<a->nthemes;i++)
        trow_add(TR_THEME,i,a->set.lang?a->themes[i].name_en:a->themes[i].name,a->themes[i].source);
    char dir[400]; themes_dir_path(a,dir,sizeof(dir));
    DIR*d=opendir(dir); char*zn[24]; int nz=0;
    if(d){
        struct dirent*e;
        while((e=readdir(d))&&nz<24){
            size_t L=strlen(e->d_name);
            if(L>4&&(!strcasecmp(e->d_name+L-4,".zip")||!strcasecmp(e->d_name+L-8,".tsutheme")))
                zn[nz++]=strdup(e->d_name);
        }
        closedir(d);
    }
    qsort(zn,(size_t)nz,sizeof(char*),tcmp);
    for(int i=0;i<nz;i++){
        char p[700]; snprintf(p,sizeof(p),"%s/%s",dir,zn[i]);
        trow_add(TR_ZIP,-1,zn[i],p);
        free(zn[i]);
    }
    const char*stores[2]; char s0[600],s1[700];
    snprintf(s0,sizeof(s0),"%s/theme-store.txt",a->config);
    snprintf(s1,sizeof(s1),"%s/store.txt",dir);
    stores[0]=s0; stores[1]=s1;
    ThemeStoreEntry es[16];
    for(int s=0;s<2;s++){
        int n=theme_store_load(stores[s],es,16);
        for(int i=0;i<n;i++) trow_add(TR_STORE,-1,es[i].name,es[i].url);
    }
    char cache[700]; snprintf(cache,sizeof(cache),"%s/theme-catalog.json",a->config);
    ThemeCatalogEntry ce[24];
    int nc=theme_catalog_load(cache,ce,24);
    for(int i=0;i<nc;i++){
        trow_add(TR_CATALOG,-1,ce[i].name,ce[i].url);
        if(ntrows>0){
            ThemeRow*r=&trows[ntrows-1];
            snprintf(r->sub,sizeof(r->sub),"%s%s%s",
                     ce[i].author[0]?ce[i].author:"",ce[i].version[0]?" · ":"",ce[i].version);
        }
    }
    fprintf(stderr,"themes manager: %d rows (%d themes, %d zips, %d catalog)\n",ntrows,a->nthemes,nz,nc);
}
static void themes_safe(const char*in,char*out,int n){
    int o=0;
    for(const unsigned char*p=(const unsigned char*)in;*p&&o<n-1;p++){
        if(*p=='/'||*p=='\\'||*p=='\''||*p=='"'||*p<0x20)continue;
        out[o++]=(*p==' ')?'-':(char)*p;
    }
    out[o]=0; if(!out[0])snprintf(out,n,"theme-%ld",(long)time(NULL));
}
static void themes_apply_dir(App*a,const char*pack){
    char dir[400]; themes_dir_path(a,dir,sizeof(dir));
    char src[800]; snprintf(src,sizeof(src),"%s/%s/theme.txt",dir,pack);
    char old[64]; snprintf(old,sizeof(old),"%s",theme(a)->name);
    themes_load(a);
    int found=-1;
    for(int i=0;i<a->nthemes;i++) if(!strcmp(a->themes[i].source,src)){found=i;break;}
    if(found<0) for(int i=0;i<a->nthemes;i++) if(!strcmp(a->themes[i].name,old)){found=i;break;}
    if(found>=0) theme_select(a,found);
    settings_save(a);
    themes_scan_rows(a);
    if(a->themes_sel>=ntrows)a->themes_sel=ntrows?ntrows-1:0;
}
static void themes_key(App*a,int key){
    int n=ntrows;
    if(n<=0){ if(key==K_X){ themes_scan_rows(a); a->dirty=1; } else if(key==K_B){ a->screen=a->themes_back; a->dirty=1; } return; }
    if(key==K_UP){ a->themes_sel=(a->themes_sel+n-1)%n; a->dirty=1; }
    else if(key==K_DOWN){ a->themes_sel=(a->themes_sel+1)%n; a->dirty=1; }
    else if(key==K_X){ themes_scan_rows(a); a->themes_sel=0; ui_show_toast(a,"%s",tr("已刷新主题列表")); a->dirty=1; }
    else if(key==K_Y){
        char url[700]; if(!theme_catalog_url(a,url,sizeof(url))){
            ui_show_toast(a,"%s",tr("未配置 theme-store.conf 的 catalog="));
        } else {
            char cache[700],msg[160]; snprintf(cache,sizeof(cache),"%s/theme-catalog.json",a->config);
            int rc=theme_catalog_fetch(url,cache,msg,sizeof(msg));
            ui_show_toast(a,"%s",msg);
            if(rc==0){ themes_scan_rows(a); if(a->themes_sel>=ntrows)a->themes_sel=ntrows?ntrows-1:0;
                       fprintf(stderr,"themes catalog: fetched %s\n",url); }
        }
        a->dirty=1;
    }
    else if(key==K_B){ a->screen=a->themes_back; a->dirty=1; }
    else if(key==K_A){
        ThemeRow*r=&trows[a->themes_sel];
        if(r->kind==TR_THEME){
            theme_select(a,r->idx); settings_save(a);
            ui_show_toast(a,"%s: %s",tr("主题"),r->name);
        } else if(r->kind==TR_ZIP){
            char dir[400],pack[128]; themes_dir_path(a,dir,sizeof(dir));
            if(theme_import_zip(r->arg,dir,pack,sizeof(pack))==0){
                themes_apply_dir(a,pack);
                ui_show_toast(a,"%s: %s",tr("已导入"),pack);
            } else ui_show_toast(a,"%s",tr("主题包导入失败"));
        } else {
            char dir[400],pack[128],zip[700],sn[120],q1[900],q2[900],cmd[2000];
            themes_dir_path(a,dir,sizeof(dir));
            themes_safe(r->name,sn,sizeof(sn));
            snprintf(zip,sizeof(zip),"%s/%s.zip",dir,sn);
            shell_quote(zip,q1,sizeof(q1)); shell_quote(r->arg,q2,sizeof(q2));
            snprintf(cmd,sizeof(cmd),
                     "curl -fsSL --max-time 90 -o %s %s 2>/dev/null || wget -q -O %s %s 2>/dev/null",
                     q1,q2,q1,q2);
            if(system(cmd)==0 && access(zip,R_OK)==0 && theme_import_zip(zip,dir,pack,sizeof(pack))==0){
                themes_apply_dir(a,pack);
                ui_show_toast(a,"%s: %s",tr("已下载"),pack);
            } else ui_show_toast(a,"%s",tr("主题下载失败"));
        }
        a->dirty=1;
    }
}
static void draw_themes(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    const Theme *cur=theme(a);
    const char *cname=(a->set.lang&&cur->name_en[0])?cur->name_en:cur->name;
    char sub[160]; snprintf(sub,sizeof(sub),tr("%d 项 · 当前 %s"),ntrows,cname);
    ui_page_header(a,p,tr("主题管理"),sub);
    int n=ntrows, start=0;
    if(n==0){
        draw_text_center(a,360,300,22,p.text,tr("没有找到主题"));
        draw_text_center(a,360,340,16,p.dim,tr("把 .zip 主题包放进 tsuchi/themes/ 后按 X 刷新"));
    }
    if(a->themes_sel>5) start=a->themes_sel-5;
    if(start>n-7) start=n-7; if(start<0)start=0;
    for(int j=0;j<7;j++){
        int i=start+j; if(i>=n)break;
        int y=146+j*64, sel=(i==a->themes_sel);
        if(sel) ui_sel_row(a,28,y,664,56);
        ThemeRow*r=&trows[i];
        if(r->kind==TR_THEME){
            Theme*t=&a->themes[r->idx];
            vgrad_round(c,52,y+6,48,44,8,t->bg_top,t->bg_bot);
            fill_round(c,58,y+40,36,4,2,t->accent);
            draw_text(a,116,y+6,20,sel?p.text:p.dim,r->name);
            const char*st=(r->idx==a->set.theme)?tr("使用中"):(strncmp(r->arg,"builtin:",8)?tr("本地主题"):tr("内置"));
            draw_text(a,116,y+32,13,sel?p.dim:(r->idx==a->set.theme?p.accent:p.dim),st);
        } else if(r->kind==TR_ZIP){
            fill_round(c,52,y+8,44,40,8,rgb(40,41,48));
            draw_text_center(a,74,y+18,15,p.accent,"ZIP");
            draw_text(a,116,y+6,20,sel?p.text:p.dim,r->name);
            draw_text(a,116,y+32,13,p.dim,tr("本地主题包 · A 导入并应用"));
        } else if(r->kind==TR_STORE){
            fill_round(c,52,y+8,44,40,8,rgb(40,41,48));
            draw_text_center(a,74,y+18,15,p.accent,"↓");
            draw_text(a,116,y+6,20,sel?p.text:p.dim,r->name);
            char u[120]; snprintf(u,sizeof(u),"%.110s",r->arg);
            draw_text(a,116,y+32,12,p.dim,u);
        } else {
            fill_round(c,52,y+8,44,40,8,rgb(32,46,58));
            draw_text_center(a,74,y+18,13,p.accent,"WEB");
            draw_text(a,116,y+6,20,sel?p.text:p.dim,r->name);
            char u[120];
            snprintf(u,sizeof(u),"%s%s%s",r->sub[0]?r->sub:tr("在线目录"),
                     r->sub[0]?" · ":"",tr("A 下载并安装"));
            draw_text(a,116,y+32,12,p.dim,u);
        }
    }
    ui_scrollbar(a,146,448,7,ntrows,a->themes_sel);
    static const char *hk[]={"A","X","Y","B"};
    static const char *hl[]={"使用","刷新","在线目录","返回"};
    ui_footer_hints(a,p,664,hk,hl,4);
}
void ui_themes(App*a){
    a->themes_back=a->screen;
    themes_scan_rows(a);
    a->themes_sel=0;
    for(int i=0;i<ntrows;i++) if(trows[i].kind==TR_THEME&&trows[i].idx==a->set.theme){a->themes_sel=i;break;}
    a->screen=SCR_THEMES; a->dirty=1;
}
/* ---- optional online scraper: config + one-game action ------------------ */
static void scrape_template(App*a){
    char p[700]; snprintf(p,sizeof(p),"%s/scraper.conf",a->config);
    if(access(p,F_OK)==0){ ui_show_toast(a,"%s",tr("scraper.conf 已存在")); return; }
    FILE*f=fopen(p,"w");
    if(!f){ ui_show_toast(a,"%s",tr("无法写入 scraper.conf")); return; }
    fputs("# TsuchiOS online metadata scraper (see docs/scraper.md)\n"
          "# url may use %NAME% %CRC% %SYSTEM% %SYSTEMEID%\n"
          "url=\n"
          "# header=Authorization: Bearer ...\n"
          "# system.FC=3\n# system.SFC=4\n",f);
    fclose(f);
    ui_show_toast(a,"%s: %s",tr("已生成模板"),p);
}
void ui_scrape(App*a){
    a->scrape_back=a->screen; a->scrape_sel=0;
    char svc[64]; int on=scrape_status(a->config,svc,sizeof(svc));
    fprintf(stderr,"scrape page: configured=%d service=%s\n",on,svc);
    a->screen=SCR_SCRAPE; a->dirty=1;
}
static void scrape_key(App*a,int key){
    if(key==K_UP){ a->scrape_sel=(a->scrape_sel+2)%3; a->dirty=1; }
    else if(key==K_DOWN){ a->scrape_sel=(a->scrape_sel+1)%3; a->dirty=1; }
    else if(key==K_X){ scrape_template(a); a->dirty=1; }
    else if(key==K_B){ a->screen=a->scrape_back; a->dirty=1; }
    else if(key==K_A){
        if(a->scrape_sel==0){
            if(a->opt_game<0||a->opt_game>=a->ngames){ ui_show_toast(a,"%s",tr("先在游戏列表里选一个游戏")); return; }
            char msg[160];
            int rc=scrape_game(a->games[a->opt_game].rom,a->systems[a->games[a->opt_game].sys].id,
                               a->config,msg,sizeof(msg));
            ui_show_toast(a,"%s",msg);
            if(rc==0) info_load(a);
        } else if(a->scrape_sel==1){
            char svc[64]; int on=scrape_status(a->config,svc,sizeof(svc));
            ui_show_toast(a,"%s: %s",tr("在线刮削"),on?svc:tr("未配置"));
        } else {
            char p[700]; snprintf(p,sizeof(p),"%s/scraper.conf",a->config);
            ui_show_toast(a,"%s",p);
        }
        a->dirty=1;
    }
}
static void draw_scrape(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    char svc[64]; int on=scrape_status(a->config,svc,sizeof(svc));
    ui_page_header(a,p,tr("在线刮削"),on?svc:tr("未配置 scraper.conf"));
    const char*labels[3]={tr("当前游戏"),tr("服务"),tr("配置")};
    char vals[3][160];
    if(a->opt_game>=0&&a->opt_game<a->ngames)
        snprintf(vals[0],sizeof(vals[0]),"%s",ui_disp_title(&a->games[a->opt_game]));
    else snprintf(vals[0],sizeof(vals[0]),"%s",tr("先在游戏列表里选一个游戏"));
    snprintf(vals[1],sizeof(vals[1]),"%s",on?svc:tr("未配置"));
    snprintf(vals[2],sizeof(vals[2]),"%s",tr("scraper.conf · X 生成模板"));
    for(int i=0;i<3;i++){
        int y=150+i*80, sel=(i==a->scrape_sel);
        fill_round(c,40,y,640,64,14,sel?p.accent:rgb(36,37,43));
        if(!sel)stroke_round(c,40,y,640,64,14,p.text,28);
        draw_text(a,64,y+10,21,sel?rgb(20,20,24):p.text,labels[i]);
        char v[160]; const char*vv=ui_fit_text(a,16,vals[i],540,v,sizeof(v));
        draw_text(a,64,y+38,15,sel?rgb(20,20,24):p.dim,vv);
    }
    draw_text_center(a,360,540,14,p.dim,tr("url 可用 %NAME% %CRC% %SYSTEM% %SYSTEMEID%；结果缓存到 gamelist.xml 和本地截图。"));
    const char*hk[]={"A","X","B"}, *hl[]={"刮削","模板","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
static const char *SKEYS[40]={
    "1","2","3","4","5","6","7","8","9","0",
    "Q","W","E","R","T","Y","U","I","O","P",
    "A","S","D","F","G","H","J","K","L","-",
    "Z","X","C","V","B","N","M",".","SP","DEL"
};
static const char *PASS_KEYS[2][40]={
    {"1","2","3","4","5","6","7","8","9","0",
     "q","w","e","r","t","y","u","i","o","p",
     "a","s","d","f","g","h","j","k","l","-",
     "z","x","c","v","b","n","m",".","SP","DEL"},
    {"!","@","#","$","%","^","&","*","(",")",
     "-","_","=","+","[","]","{","}",":",";",
     ",",".","?","/","\\","|","`","~","'","\"",
     "abc","SP","DEL","<",">","[","]","{","}","?"}
};
static void draw_wifipass(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    const char *title=a->pass_kind==1?"SSH 密码":a->pass_kind==2?tr("新建合集"):a->pass_kind==3?tr("蓝牙 PIN"):a->pass_kind==4?tr("成就用户名"):a->pass_kind==5?tr("成就密码"):a->pass_kind==6?tr("房主地址"):a->pass_kind==7?tr("联机昵称"):"WiFi 密码";
    const char *sub=a->pass_kind==1?"写入 TF1 的 baseos.conf":a->pass_kind==2?tr("输入合集名称"):a->pass_kind==3?tr("输入配对码"):a->pass_kind==4?tr("输入 RetroAchievements 用户名"):a->pass_kind==5?tr("输入 RetroAchievements 密码"):a->pass_kind==6?tr("输入房主局域网 IP（如 192.0.2.42）"):a->pass_kind==7?tr("输入局域网联机昵称"):"输入 WiFi 密码";
    ui_page_header(a,p,title,sub);
    fill_round(c,40,128,640,56,13,rgb(20,21,26)); stroke_round(c,40,128,640,56,13,p.accent,150);
    char show[40]; const char *pass=a->wifi_pass;
    if(a->wifi_pass_len>32){ snprintf(show,sizeof(show),"...%s",pass+a->wifi_pass_len-30); pass=show; }
    draw_text(a,60,144,24,p.text,pass);
    draw_text(a,60+text_width(a,24,pass)+2,144,24,p.accent,"|");
    int x0=16,y0=232,kw=66,kh=54,gap=3;
    const char **keys=(const char**)PASS_KEYS[a->wifi_pass_sym];
    for(int i=0;i<40;i++){
        int col=i%10,row=i/10; int x=x0+col*(kw+gap),y=y0+row*(kh+gap);
        int sel=(i==a->wifi_pass_key);
        fill_round(c,x,y,kw,kh,10,sel?p.accent:rgb(39,40,46));
        stroke_round(c,x,y,kw,kh,10,sel?p.accent:p.text,sel?220:28);
        const char *k=keys[i]; int special=!strcmp(k,"SP")||!strcmp(k,"DEL")||!strcmp(k,"abc");
        const char *lab=k; char up[2]={0,0};
        if(!a->wifi_pass_sym&&!special&&k[0]>='a'&&k[0]<='z'&&a->wifi_pass_shift){ up[0]=(char)(k[0]-32); lab=up; }
        draw_text_center(a,x+kw/2,y+(special?16:11),special?15:20,sel?rgb(20,20,24):p.text,lab);
    }
    draw_text(a,40,492,15,p.dim,a->wifi_pass_sym?"符号键盘":"字母键盘");
    draw_text_right(a,680,492,15,p.dim,a->wifi_pass_shift?"大写":"小写");
    draw_text_center(a,360,600,16,p.dim,"A 输入   B 返回   X 退格   L 大小写   R 符号");
    draw_text_center(a,360,632,18,p.accent,
        a->pass_kind==2?tr("START 创建"):(a->pass_kind==1||a->pass_kind>=4)?tr("START 保存"):a->pass_kind==3?tr("START 配对"):tr("START 连接"));
}
static void draw_store(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_page_header(a,p,"商店",NULL);
    Icon*ic=icon_get(a,"sm_store.png"); if(ic) draw_icon(c,ic,312,210,96,p.text,255);
    draw_text_center(a,360,340,22,p.text,"应用商店未安装");
    draw_text_center(a,360,380,16,p.dim,"TsuchiOS 不内置在线商店");
    draw_text_center(a,360,410,16,p.dim,"可通过 SSH 安装 APK / 工具");
    const char*hk[]={"B"}, *hl[]={"返回"};
    ui_footer_hints(a,p,664,hk,hl,1);
}
static void draw_search(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    for(int y=0;y<SCREEN_H;y++) memcpy(c->p+(size_t)y*c->stride,a->bg+(size_t)y*SCREEN_W,SCREEN_W*sizeof(px_t));
    ui_header(a,p);
    draw_text(a,40,52,30,p.text,"搜索");
    fill_round(c,40,90,48,3,1,p.accent);
    draw_text(a,40,98,14,p.dim,"拼音首字母 / 英文 / 数字");
    if(a->search_len>0){ char b[64]; snprintf(b,sizeof(b),tr("共 %d 条结果"),a->nresults); draw_text_right(a,680,98,14,p.dim,b); }
    fill_round(c,40,122,640,48,14,rgb(28,29,35)); stroke_round(c,40,122,640,48,14,p.accent,a->search_focus==0?150:40);
    draw_text(a,58,131,24,p.text,a->search_query);
    draw_text(a,58+text_width(a,24,a->search_query)+2,131,24,p.accent,"|");
    int ry=188;
    if(a->search_len==0){ draw_text_center(a,360,ry+46,16,p.dim,"输入拼音首字母、英文或数字开始搜索"); }
    else if(a->nresults==0){ draw_text_center(a,360,ry+46,16,p.dim,"没有找到匹配的游戏"); }
    else {
        int start=0; if(a->search_sel>1)start=a->search_sel-1; if(start>a->nresults-4)start=a->nresults-4; if(start<0)start=0;
        for(int j=0;j<4;j++){
            int i=start+j; if(i>=a->nresults)break;
            int y=ry+j*46; int sel=(a->search_focus==1&&i==a->search_sel);
            if(sel) ui_sel_row(a,40,y,640,42);
            Game*g=&a->games[a->search_results[i]];
            char fit[192];
            int sw=text_width(a,15,a->systems[g->sys].name);
            const char*tt=ui_fit_text(a,20,ui_disp_title(g),584-sw,fit,sizeof(fit));
            draw_text(a,60,y+8,20,sel?p.text:p.dim,tt);
            draw_text_right(a,662,y+11,15,p.dim,a->systems[g->sys].name);
        }
    }
    int x0=40,y0=416,kw=60,kh=48,gap=4;
    for(int i=0;i<40;i++){
        int col=i%10,row=i/10; int x=x0+col*(kw+gap),y=y0+row*(kh+gap); int sel=(a->search_focus==0&&i==a->search_key);
        fill_round(c,x,y,kw,kh,10,sel?p.accent:mix(p.text,0,190));
        stroke_round(c,x,y,kw,kh,10,sel?p.accent:p.text,sel?255:30);
        int is_special=(i==38||i==39);
        draw_text_center(a,x+kw/2,y+(is_special?14:9),is_special?15:20,sel?rgb(20,20,24):p.text,SKEYS[i]);
    }
    static const char *hk[]={"A","B","X","Y","START"};
    static const char *hl[]={"输入","返回","退格","清空","切换"};
    ui_footer_hints(a,p,664,hk,hl,5);
    ui_toast(a,p,now_sec());
}
static void draw_backdrop(App*a){
    Canvas*c=&a->canvas;
    for(int y=0;y<SCREEN_H;y++) memcpy(c->p+(size_t)y*c->stride,a->bg+(size_t)y*SCREEN_W,SCREEN_W*sizeof(px_t));
}
static void draw_tasks(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_page_header(a,p,"维护","不删除游戏和存档");
    int n=task_count(); if(n<1) n=0;
    if(task_sel<0) task_sel=0; if(n>0&&task_sel>=n) task_sel=n-1;
    const int vis=6, y0=144, rh=56;
    int top=task_sel-3;
    if(top<0) top=0;
    if(top>n-vis) top=n-vis;
    if(top<0) top=0;
    for(int j=0;j<vis;j++){
        int i=top+j; if(i>=n) break;
        int y=y0+j*rh, h=50, sel=(i==task_sel);
        if(sel) ui_sel_row(a,28,y,664,h);
        else fill_round_alpha(c,28,y,664,h,12,p.text,8);
        draw_text(a,48,y+4,18,sel?p.text:p.dim,task_title(i));
        draw_text(a,48,y+26,13,p.dim,task_blurb(i));
    }
    ui_scrollbar(a,y0,vis*rh-6,vis,n,task_sel);
    int logy=y0+vis*rh+10;
    fill_round_alpha(c,28,logy,664,150,14,p.text,8);
    stroke_round(c,28,logy,664,150,14,p.text,20);
    draw_text(a,46,logy+10,15,p.accent,"进度");
    if(task_nlog<=0) draw_text(a,46,logy+36,15,p.dim,"还没有运行");
    for(int i=0;i<task_nlog&&i<5;i++){
        char fit[120];
        const char *ln=ui_fit_text(a,15,task_log[i],624,fit,sizeof(fit));
        draw_text(a,46,logy+36+i*21,15,p.text,ln);
    }
    static const char *hk[]={"A","↑↓","B"};
    static const char *hl[]={"执行","选择","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
static void tasks_key(App*a,int key){
    int n=task_count(); if(n<1) n=1;
    if(key==K_UP){ task_sel=(task_sel+n-1)%n; a->dirty=1; }
    else if(key==K_DOWN){ task_sel=(task_sel+1)%n; a->dirty=1; }
    else if(key==K_B){
        if(a->app_count<=0) apps_scan(a);
        a->screen=SCR_INSTALLED; a->dirty=1;
    } else if(key==K_A){
        const char *id=task_id(task_sel);
        if(id&&!strcmp(id,"clear-history")){ open_confirm(a,6,SCR_TASKS); return; }
        if(id&&!strcmp(id,"restore")){ open_confirm(a,8,SCR_TASKS); return; }
        char lines[8][TASK_LINE]; int nl=0;
        int rc=task_run(id,a->config,lines,8,&nl);
        task_nlog=nl<8?nl:8;
        for(int i=0;i<task_nlog;i++) snprintf(task_log[i],TASK_LINE,"%s",lines[i]);
        a->dirty=1;
        if(rc==0&&task_wants_restart(id)){
            settings_save(a); fav_save(a);
            exit(0);
        }
        (void)rc;
    }
}
void ui_history_clear(App*a){
    if(!a) return;
    char lines[8][TASK_LINE]; int nl=0;
    task_run("clear-history",a->config,lines,8,&nl);
    task_nlog=nl<8?nl:8;
    for(int i=0;i<task_nlog;i++) snprintf(task_log[i],TASK_LINE,"%s",lines[i]);
    a->nrecent=0;
    if(a->ngames>0&&a->play_secs) memset(a->play_secs,0,sizeof(uint32_t)*(size_t)a->ngames);
    if(a->ngames>0&&a->play_count) memset(a->play_count,0,sizeof(uint16_t)*(size_t)a->ngames);
    if(a->recent_mode){ build_list(a); a->list_pos=0; list_sync(a); }
    ui_show_toast(a,"已删除游玩记录");
    a->dirty=1;
}
void ui_hidden_reload(App*a){
    if(!a) return;
    hidden_load(a);
    build_list(a);
    if(a->list_pos<0) a->list_pos=0;
    if(a->nlist>0&&a->list_pos>=a->nlist) a->list_pos=a->nlist-1;
    if(a->nlist<=0) a->list_pos=0;
    list_sync(a);
    ui_show_toast(a,"已更新隐藏列表");
    a->dirty=1;
}
static char browse_rel[240];
static int browse_sel, browse_n, browse_trunc, browse_nroots;
static BrowseEnt browse_ent[300];
static const char *browse_rootp[4];
static void browse_reload(void){
    browse_nroots=browse_roots(browse_rootp,4);
    int trunc=0;
    int n=browse_list(browse_rootp,browse_nroots,browse_rel,browse_ent,300,&trunc);
    if(n<0){ browse_rel[0]=0; n=browse_list(browse_rootp,browse_nroots,"",browse_ent,300,&trunc); }
    browse_n=n<0?0:n; browse_trunc=trunc;
    if(browse_sel<0) browse_sel=0;
    if(browse_n>0&&browse_sel>=browse_n) browse_sel=browse_n-1;
    if(browse_n<=0) browse_sel=0;
}
static void browse_open(App*a){
    browse_rel[0]=0; browse_sel=0; browse_reload();
    a->screen=SCR_BROWSE; a->dirty=1;
}
static void browse_up(App*a){
    if(!browse_rel[0]){
        if(a->app_count<=0) apps_scan(a);
        a->screen=SCR_INSTALLED; a->dirty=1; return;
    }
    char *sl=strrchr(browse_rel,'/');
    if(sl) *sl=0; else browse_rel[0]=0;
    browse_sel=0; browse_reload(); a->dirty=1;
}
static void draw_browse(App*a){
    Pal p=ui_pal(a);
    ui_page_header(a,p,"目录",browse_rel[0]?browse_rel:"Roms");
    if(browse_n<=0){
        draw_text_center(a,360,320,22,p.dim,"文件夹是空的");
    } else {
        int top=browse_sel-2; if(top<0) top=0;
        if(top>browse_n-10) top=browse_n-10; if(top<0) top=0;
        for(int i=top;i<browse_n&&i<top+10;i++){
            int y=150+(i-top)*46, sel=i==browse_sel;
            if(sel) ui_sel_row(a,28,y,664,40);
            draw_text(a,48,y+8,20,sel?p.text:p.dim,browse_ent[i].name);
            if(browse_ent[i].is_dir) draw_text_right(a,670,y+10,16,p.accent,"文件夹");
        }
    }
    if(browse_trunc) draw_text(a,40,630,15,p.dim,"只显示前 300 项");
    const char*hk[]={"A","↑↓","B"}, *hl[]={"打开","选择","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
static void browse_key(App*a,int key){
    if(key==K_UP){ if(browse_sel>0) browse_sel--; a->dirty=1; }
    else if(key==K_DOWN){ if(browse_sel+1<browse_n) browse_sel++; a->dirty=1; }
    else if(key==K_LEFT){ browse_sel-=10; if(browse_sel<0) browse_sel=0; a->dirty=1; }
    else if(key==K_RIGHT){ browse_sel+=10; if(browse_n>0&&browse_sel>=browse_n) browse_sel=browse_n-1; a->dirty=1; }
    else if(key==K_B) browse_up(a);
    else if(key==K_A&&browse_n>0){
        BrowseEnt *e=&browse_ent[browse_sel];
        if(e->is_dir){
            char next[240];
            int k=browse_rel[0]?snprintf(next,sizeof(next),"%s/%s",browse_rel,e->name)
                               :snprintf(next,sizeof(next),"%s",e->name);
            if(k<=0||k>=(int)sizeof(next)) return;
            snprintf(browse_rel,sizeof(browse_rel),"%s",next);
            browse_sel=0; browse_reload(); a->dirty=1;
        } else {
            char full[512];
            if(browse_resolve(browse_rootp,browse_nroots,browse_rel,e->name,full,sizeof(full))!=0){
                ui_show_toast(a,"打不开"); return;
            }
            int gi=game_find_rom(a,full);
            if(gi>=0) ui_launch_game(a,gi);
            else ui_launch_path(a,full);
        }
    }
}
static void pm_open(App*a){ a->screen=SCR_PM; a->dirty=1; }
static void draw_pm(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_page_header(a,p,"PortMaster","只检查文件，不安装、不启动");
    int ready=pm_ready("/");
    px_t okc=rgb(78,200,128);
    for(int i=0;i<pm_need_count()&&i<4;i++){
        int y=166+i*72, ok=pm_need_ok("/",i);
        fill_round(c,28,y,664,60,12,rgb(32,33,40));
        stroke_round(c,28,y,664,60,12,ok?okc:p.text,ok?90:26);
        draw_text(a,48,y+19,18,p.text,pm_need_path(i));
        const char *st=tr(ok?"已找到":"未找到");
        int sw=text_width(a,14,st)+20;
        int sx=672-sw;
        fill_round_alpha(c,sx,y+17,sw,26,8,ok?okc:p.text,ok?36:14);
        stroke_round(c,sx,y+17,sw,26,8,ok?okc:p.text,ok?120:30);
        draw_text_center(a,sx+sw/2,y+22,14,ok?okc:p.dim,st);
    }
    draw_text(a,40,480,18,p.text,ready?
        "三项运行时都在。屏幕上能不能画出窗口还要上机看。":
        "还缺文件。这一页不会去安装。");
    const char*hk[]={"B"}, *hl[]={"返回"};
    ui_footer_hints(a,p,664,hk,hl,1);
}
static int bios_back;
static void bios_open(App*a, int back){
    bios_back=back;
    a->screen=SCR_BIOS;
    a->dirty=1;
}
static void bios_split(const char *row, char *id, int idn, char *st, int stn, char *file, int filen){
    id[0]=st[0]=file[0]=0;
    if(!row) return;
    const char *t1=strchr(row,'\t');
    int n=t1?(int)(t1-row):(int)strlen(row);
    if(n>=idn) n=idn-1;
    memcpy(id,row,(size_t)n); id[n]=0;
    if(!t1) return;
    const char *t2=strchr(t1+1,'\t');
    n=t2?(int)(t2-(t1+1)):(int)strlen(t1+1);
    if(n>=stn) n=stn-1;
    memcpy(st,t1+1,(size_t)n); st[n]=0;
    if(!t2||!t2[1]) return;
    snprintf(file,(size_t)filen,"%s",t2+1);
}
static void draw_bios(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_page_header(a,p,"固件检查","只检查文件，不下载、不阻止启动");
    const char *dir=bios_folder();
    int y0=154;
    if(!dir){
        draw_text(a,40,148,15,p.dim,"没有 BIOS 目录");
        y0=182;
    }
    char rows[16][96];
    int trunc=0;
    int n=bios_report(dir,rows,16,&trunc);
    if(n<0) n=0;
    int shown=n<12?n:12;
    px_t okc=rgb(78,200,128);
    for(int i=0;i<shown;i++){
        char id[24], st[16], file[48], right[72];
        bios_split(rows[i],id,sizeof(id),st,sizeof(st),file,sizeof(file));
        int y=y0+i*40, ok=!strcmp(st,"ok");
        fill_round(c,28,y,664,36,10,rgb(32,33,40));
        stroke_round(c,28,y,664,36,10,ok?okc:p.text,ok?80:22);
        draw_text(a,48,y+7,18,p.text,id);
        if(ok){
            const char *oktxt=tr("已找到");
            int sw=text_width(a,14,oktxt)+18;
            int sx=676-sw;
            fill_round_alpha(c,sx,y+6,sw,24,7,okc,36);
            stroke_round(c,sx,y+6,sw,24,7,okc,120);
            draw_text_center(a,sx+sw/2,y+10,14,okc,oktxt);
        } else {
            if(file[0]) snprintf(right,sizeof(right),"%s %s",tr("未找到"),file);
            else snprintf(right,sizeof(right),"%s",tr("未找到"));
            draw_text_right(a,672,y+8,15,p.dim,right);
        }
    }
    if(n>shown||trunc) draw_text(a,40,y0+shown*40,15,p.dim,"只显示前 12 行");
    const char*hk[]={"B"}, *hl[]={"返回"};
    ui_footer_hints(a,p,664,hk,hl,1);
}
static char added_path[40][200];
static int added_n, added_sel, added_trunc;
static void added_reload(void){
    const char *roots[4];
    int nr=browse_roots(roots,4);
    char lines[40][240];
    int trunc=0;
    int n=added_scan(roots,nr,lines,40,&trunc);
    if(n<0) n=0;
    added_n=0;
    added_trunc=trunc;
    for(int i=0;i<n&&added_n<40;i++){
        char *tab=strchr(lines[i],'\t');
        if(!tab||!tab[1]) continue;
        snprintf(added_path[added_n],sizeof(added_path[0]),"%s",tab+1);
        added_n++;
    }
    if(added_sel<0) added_sel=0;
    if(added_n>0&&added_sel>=added_n) added_sel=added_n-1;
    if(added_n<=0) added_sel=0;
}
static void added_open(App*a){
    added_sel=0;
    added_reload();
    a->screen=SCR_ADDED;
    a->dirty=1;
}
static void added_parent(const char *path, char *out, int cap){
    char dir[240];
    path_dirname(path,dir,sizeof(dir));
    const char *name=path_basename(dir);
    if(!name||!name[0]||!strcmp(name,".")||!strcmp(name,"/")){ out[0]=0; return; }
    snprintf(out,(size_t)cap,"%s",name);
}
static void draw_added(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_page_header(a,p,"最近加入","按文件时间，新的在前。不是游玩记录");
    if(added_n<=0){
        draw_text_center(a,360,320,22,p.dim,"还没有游戏");
    } else {
        int top=added_sel-4;
        if(top<0) top=0;
        if(top>added_n-9) top=added_n-9;
        if(top<0) top=0;
        for(int i=top;i<added_n&&i<top+9;i++){
            int y=150+(i-top)*52, sel=i==added_sel;
            if(sel) ui_sel_row(a,28,y,664,46);
            char fit[160];
            int gi=game_find_rom(a,added_path[i]);
            const char *t=gi>=0?ui_disp_title(&a->games[gi]):path_basename(added_path[i]);
            if(!t) t=added_path[i];
            const char *s=ui_fit_text(a,20,t,490,fit,sizeof(fit));
            draw_text(a,48,y+11,20,sel?p.text:p.dim,s);
            char parent[48];
            added_parent(added_path[i],parent,sizeof(parent));
            if(parent[0]){
                int tw=text_width(a,14,parent)+18;
                if(tw<42) tw=42;
                int tx=676-tw;
                fill_round_alpha(c,tx,y+10,tw,26,8,p.accent,sel?42:20);
                stroke_round(c,tx,y+10,tw,26,8,p.accent,sel?135:56);
                draw_text_center(a,tx+tw/2,y+15,14,sel?p.text:p.accent,parent);
            }
        }
    }
    if(added_trunc) draw_text(a,40,628,15,p.dim,"只显示前 40 个");
    const char*hk[]={"A","↑↓","B"}, *hl[]={"启动","选择","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
static char shot_name[40][160];
static int shot_n, shot_sel, shot_trunc, shot_view;
static px_t *shot_px;
static int shot_pw, shot_ph, shot_for;
static void shot_free(void){
    free(shot_px); shot_px=NULL; shot_pw=shot_ph=0; shot_for=-1;
}
static void shots_reload(void){
    const char *dir=shots_folder();
    char lines[40][240];
    int trunc=0, n;
    shot_n=0; shot_trunc=0;
    if(!dir) return;
    n=shot_list(dir,lines,40,&trunc);
    if(n<0) n=0;
    shot_trunc=trunc;
    for(int i=0;i<n&&shot_n<40;i++){
        char *tab=strchr(lines[i],'\t');
        if(!tab||!tab[1]||strchr(tab+1,'/')||strstr(tab+1,"..")) continue;
        snprintf(shot_name[shot_n],sizeof(shot_name[0]),"%s",tab+1);
        shot_n++;
    }
    if(shot_sel<0) shot_sel=0;
    if(shot_n>0&&shot_sel>=shot_n) shot_sel=shot_n-1;
    if(shot_n<=0) shot_sel=0;
    shot_free();
}
static void shots_open(App*a){
    shot_sel=0; shot_view=0;
    shots_reload();
    a->screen=SCR_SHOTS;
    a->dirty=1;
}
static int shot_path(char *out, int cap){
    const char *dir=shots_folder();
    int k;
    if(!dir||shot_sel<0||shot_sel>=shot_n) return -1;
    if(strchr(shot_name[shot_sel],'/')||strstr(shot_name[shot_sel],"..")) return -1;
    k=snprintf(out,(size_t)cap,"%s/%s",dir,shot_name[shot_sel]);
    return (k>0&&k<cap)?0:-1;
}
static void shot_decode(void){
    char path[320];
    int w=0,h=0,c=0;
    unsigned char *pix;
    if(shot_for==shot_sel&&shot_px) return;
    shot_free();
    if(shot_path(path,(int)sizeof(path))) return;
    pix=stbi_load(path,&w,&h,&c,3);
    if(!pix||w<1||h<1||w>4096||h>4096){ if(pix) stbi_image_free(pix); return; }
    shot_px=malloc((size_t)w*(size_t)h*sizeof(px_t));
    if(!shot_px){ stbi_image_free(pix); return; }
    for(int i=0;i<w*h;i++) shot_px[i]=rgb(pix[i*3],pix[i*3+1],pix[i*3+2]);
    stbi_image_free(pix);
    shot_pw=w; shot_ph=h; shot_for=shot_sel;
}
static void shot_blit(Canvas *c, int dx, int dy, int dw, int dh){
    if(!shot_px||shot_pw<1||shot_ph<1||dw<2||dh<2) return;
    float sc=(float)dw/shot_pw;
    if((float)shot_ph*sc>(float)dh) sc=(float)dh/shot_ph;
    int tw=(int)(shot_pw*sc+0.5f), th=(int)(shot_ph*sc+0.5f);
    if(tw<1) tw=1;
    if(th<1) th=1;
    if(tw>dw) tw=dw;
    if(th>dh) th=dh;
    int ox=dx+(dw-tw)/2, oy=dy+(dh-th)/2;
    for(int y=0;y<th;y++){
        int sy=y*shot_ph/th;
        if(oy+y<0||oy+y>=c->h) continue;
        for(int x=0;x<tw;x++){
            int sx=x*shot_pw/tw;
            if(ox+x<0||ox+x>=c->w) continue;
            c->p[(size_t)(oy+y)*c->stride+ox+x]=shot_px[(size_t)sy*shot_pw+sx];
        }
    }
}
static void draw_shots(App*a){
    Pal p=ui_pal(a);
    if(shot_view){
        ui_page_header(a,p,"截图",shot_n>0?shot_name[shot_sel]:NULL);
        shot_decode();
        if(shot_px) shot_blit(&a->canvas,40,150,640,480);
        else draw_text_center(a,360,360,20,p.dim,"打不开这张图");
        const char*hk[]={"B"}, *hl[]={"返回列表"};
        ui_footer_hints(a,p,664,hk,hl,1);
        return;
    }
    ui_page_header(a,p,"截图","新的在前。不删除");
    if(shot_n<=0){
        draw_text_center(a,360,320,22,p.dim,"还没有截图");
    } else {
        int top=shot_sel-4;
        if(top<0) top=0;
        if(top>shot_n-9) top=shot_n-9;
        if(top<0) top=0;
        for(int i=top;i<shot_n&&i<top+9;i++){
            int y=150+(i-top)*52, sel=i==shot_sel;
            char fit[160];
            const char *s;
            if(sel) ui_sel_row(a,28,y,664,46);
            s=ui_fit_text(a,20,shot_name[i],620,fit,sizeof(fit));
            draw_text(a,48,y+10,20,sel?p.text:p.dim,s);
        }
    }
    if(shot_trunc) draw_text(a,40,628,15,p.dim,"只显示前 40 张");
    const char*hk[]={"A","X","B"}, *hl[]={"查看","再截一张","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
static void shots_key(App*a,int key){
    if(shot_view){
        if(key==K_B){ shot_view=0; a->dirty=1; }
        return;
    }
    if(key==K_UP){ if(shot_sel>0){ shot_sel--; a->dirty=1; } }
    else if(key==K_DOWN){ if(shot_sel+1<shot_n){ shot_sel++; a->dirty=1; } }
    else if(key==K_LEFT){ shot_sel-=9; if(shot_sel<0) shot_sel=0; a->dirty=1; }
    else if(key==K_RIGHT){ shot_sel+=9; if(shot_n>0&&shot_sel>=shot_n) shot_sel=shot_n-1; a->dirty=1; }
    else if(key==K_A&&shot_n>0){ shot_view=1; a->dirty=1; }
    else if(key==K_X){ app_shot(a); shots_reload(); a->dirty=1; }
    else if(key==K_B){
        shot_free();
        if(a->app_count<=0) apps_scan(a);
        a->screen=SCR_INSTALLED; a->dirty=1;
    }
}
static void added_key(App*a,int key){
    if(key==K_UP){ if(added_sel>0) added_sel--; a->dirty=1; }
    else if(key==K_DOWN){ if(added_sel+1<added_n) added_sel++; a->dirty=1; }
    else if(key==K_LEFT){ added_sel-=9; if(added_sel<0) added_sel=0; a->dirty=1; }
    else if(key==K_RIGHT){ added_sel+=9; if(added_n>0&&added_sel>=added_n) added_sel=added_n-1; a->dirty=1; }
    else if(key==K_B){
        if(a->app_count<=0) apps_scan(a);
        a->screen=SCR_INSTALLED; a->dirty=1;
    } else if(key==K_A&&added_n>0){
        ui_launch_path(a,added_path[added_sel]);
    }
}
/* Hidden ROMs stay in hidden.txt. This page is how the panel puts one back.
 * A missing file can still be removed from the list. Nothing is deleted. */
static char hidden_path[40][180];
static int hidden_n, hidden_sel, hidden_trunc;
static void hidden_reload(App*a){
    char path[512];
    hidden_n=0; hidden_trunc=0;
    if(!a||!a->config[0]) return;
    int k=snprintf(path,sizeof(path),"%s/hidden.txt",a->config);
    if(k<=0||k>=(int)sizeof(path)) return;
    int n=hidden_read(path,hidden_path,40);
    if(n<0) n=0;
    hidden_n=n;
    /* hidden_read stops at max. A longer file is reported, not shown. */
    if(n==40){
        FILE *f=fopen(path,"r");
        int lines=0;
        if(f){
            char line[300];
            while(fgets(line,sizeof(line),f)){
                line[strcspn(line,"\r\n")]=0;
                if(line[0]&&line[0]!='#') lines++;
            }
            fclose(f);
        }
        if(lines>40) hidden_trunc=1;
    }
    if(hidden_sel<0) hidden_sel=0;
    if(hidden_n>0&&hidden_sel>=hidden_n) hidden_sel=hidden_n-1;
    if(hidden_n<=0) hidden_sel=0;
}
static void hidden_open(App*a){
    hidden_sel=0;
    hidden_reload(a);
    a->screen=SCR_HIDDEN;
    a->dirty=1;
}
static void draw_hidden(App*a){
    Pal p=ui_pal(a);
    ui_page_header(a,p,"已隐藏","从列表拿掉的游戏。A 放回，不删文件");
    if(hidden_n<=0){
        draw_text_center(a,360,320,22,p.dim,"没有隐藏的游戏");
    } else {
        int top=hidden_sel-4;
        if(top<0) top=0;
        if(top>hidden_n-9) top=hidden_n-9;
        if(top<0) top=0;
        for(int i=top;i<hidden_n&&i<top+9;i++){
            int y=150+(i-top)*52, sel=i==hidden_sel;
            if(sel) ui_sel_row(a,28,y,664,46);
            char fit[160];
            int gi=game_find_rom(a,hidden_path[i]);
            const char *t=gi>=0?ui_disp_title(&a->games[gi]):path_basename(hidden_path[i]);
            if(!t) t=hidden_path[i];
            const char *s=ui_fit_text(a,20,t,560,fit,sizeof(fit));
            draw_text(a,48,y+10,20,sel?p.text:p.dim,s);
        }
    }
    if(hidden_trunc) draw_text(a,40,628,15,p.dim,"只显示前 40 个");
    const char*hk[]={"A","↑↓","B"}, *hl[]={"放回列表","选择","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
static void hidden_key(App*a,int key){
    if(key==K_UP){ if(hidden_sel>0) hidden_sel--; a->dirty=1; }
    else if(key==K_DOWN){ if(hidden_sel+1<hidden_n) hidden_sel++; a->dirty=1; }
    else if(key==K_LEFT){ hidden_sel-=9; if(hidden_sel<0) hidden_sel=0; a->dirty=1; }
    else if(key==K_RIGHT){ hidden_sel+=9; if(hidden_n>0&&hidden_sel>=hidden_n) hidden_sel=hidden_n-1; a->dirty=1; }
    else if(key==K_B){
        if(a->app_count<=0) apps_scan(a);
        a->screen=SCR_INSTALLED; a->dirty=1;
    } else if(key==K_A&&hidden_n>0){
        char path[512];
        int k=snprintf(path,sizeof(path),"%s/hidden.txt",a->config);
        if(k<=0||k>=(int)sizeof(path)||hidden_set(path,hidden_path[hidden_sel],0)!=0){
            ui_show_toast(a,"放回失败");
        } else {
            hidden_load(a);
            build_list(a);
            if(a->list_pos<0) a->list_pos=0;
            if(a->nlist>0&&a->list_pos>=a->nlist) a->list_pos=a->nlist-1;
            if(a->nlist<=0) a->list_pos=0;
            list_sync(a);
            hidden_reload(a);
            ui_show_toast(a,"已放回列表");
        }
        a->dirty=1;
    }
}
/* Library check: duplicate titles, playlist files that are missing, and list
 * rows whose ROM is gone. ROM files are not deleted. A stale row can be
 * dropped from history, favourites, the hidden list, or a collection. */
static char lib_line[40][240];
static int lib_n, lib_sel, lib_trunc, lib_sec;
static const char *lib_title(void){
    if(lib_sec==1) return "缺文件";
    if(lib_sec==2) return "失效记录";
    return "同名";
}
static void library_reload(App*a){
    const char *roots[4];
    int nr=browse_roots(roots,4);
    lib_n=0; lib_trunc=0;
    if(lib_sec==0) lib_n=dupe_scan(roots,nr,lib_line,40,&lib_trunc);
    else if(lib_sec==1) lib_n=playlist_scan(roots,nr,lib_line,40,&lib_trunc);
    else lib_n=stale_scan(a->config,lib_line,40,&lib_trunc);
    if(lib_n<0) lib_n=0;
    if(lib_sel<0) lib_sel=0;
    if(lib_n>0&&lib_sel>=lib_n) lib_sel=lib_n-1;
    if(lib_n<=0) lib_sel=0;
}
static void library_open(App*a){
    lib_sec=0; lib_sel=0;
    library_reload(a);
    a->screen=SCR_LIBRARY;
    a->dirty=1;
}
static void lib_split(const char *row, char *left, int ln, char *right, int rn){
    left[0]=right[0]=0;
    if(!row) return;
    const char *tab=strchr(row,'\t');
    int n=tab?(int)(tab-row):(int)strlen(row);
    if(n>=ln) n=ln-1;
    memcpy(left,row,(size_t)n); left[n]=0;
    if(tab&&tab[1]) snprintf(right,(size_t)rn,"%s",tab+1);
}
static void draw_library(App*a){
    Pal p=ui_pal(a);
    ui_page_header(a,p,"游戏库检查",lib_title());
    if(lib_n<=0){
        draw_text_center(a,360,320,22,p.dim,"这一项没有问题");
    } else {
        int top=lib_sel-4;
        if(top<0) top=0;
        if(top>lib_n-8) top=lib_n-8;
        if(top<0) top=0;
        for(int i=top;i<lib_n&&i<top+8;i++){
            int y=168+(i-top)*52, sel=i==lib_sel;
            if(sel) ui_sel_row(a,28,y,664,46);
            char left[80], right[200], fit[160];
            lib_split(lib_line[i],left,sizeof(left),right,sizeof(right));
            const char *show=right[0]?path_basename(right):left;
            if(lib_sec==1) show=right[0]?right:left;
            const char *s=ui_fit_text(a,18,show,420,fit,sizeof(fit));
            draw_text(a,48,y+10,18,sel?p.text:p.dim,s);
            const char *tag=left;
            char tagfit[48];
            if(lib_sec==1&&left[0]=='/') tag=path_basename(left);
            draw_text_right(a,670,y+12,15,p.accent,ui_fit_text(a,15,tag,180,tagfit,sizeof(tagfit)));
        }
    }
    if(lib_trunc) draw_text(a,40,600,15,p.dim,"只显示前 40 个");
    draw_text_center(a,360,636,14,p.dim,"不删游戏文件");
    if(lib_sec==2){
        const char*hk[]={"A","L/R","↑↓","B"}, *hl[]={"清理","切换","选择","返回"};
        ui_footer_hints(a,p,664,hk,hl,4);
    } else {
        const char*hk[]={"L/R","↑↓","B"}, *hl[]={"切换","选择","返回"};
        ui_footer_hints(a,p,664,hk,hl,3);
    }
}
static void library_key(App*a,int key){
    if(key==K_L||key==K_LEFT){ lib_sec=(lib_sec+2)%3; lib_sel=0; library_reload(a); a->dirty=1; }
    else if(key==K_R||key==K_RIGHT){ lib_sec=(lib_sec+1)%3; lib_sel=0; library_reload(a); a->dirty=1; }
    else if(key==K_UP){ if(lib_sel>0) lib_sel--; a->dirty=1; }
    else if(key==K_DOWN){ if(lib_sel+1<lib_n) lib_sel++; a->dirty=1; }
    else if(key==K_B){
        if(a->app_count<=0) apps_scan(a);
        a->screen=SCR_INSTALLED; a->dirty=1;
    } else if(key==K_A&&lib_sec==2&&lib_n>0){
        char kind[24], path[220];
        lib_split(lib_line[lib_sel],kind,sizeof(kind),path,sizeof(path));
        if(stale_drop(a->config,kind,path)!=0) ui_show_toast(a,"清不掉这条记录");
        else {
            history_load(a);
            hidden_load(a);
            collection_load(a);
            build_list(a);
            if(a->list_pos<0) a->list_pos=0;
            if(a->nlist>0&&a->list_pos>=a->nlist) a->list_pos=a->nlist-1;
            if(a->nlist<=0) a->list_pos=0;
            list_sync(a);
            library_reload(a);
            ui_show_toast(a,"已清掉失效记录");
        }
        a->dirty=1;
    } else if(key==K_A&&lib_sec!=2){
        ui_show_toast(a,"不删游戏文件");
        a->dirty=1;
    }
}
void ui_render(App*a){
    if(!a->canvas.p)return;
    /* Page change -> snapshot the frame that is still on screen, then let
     * disp_present() cross-fade it into the new page. */
    if((int)a->screen!=a->fade_screen){
        if(a->prevbuf && a->fade_screen>=0 && a->canvas.p && !motion_off){
            int stride=a->canvas.stride;
            for(int y=0;y<SCREEN_H;y++)
                memcpy(a->prevbuf+(size_t)y*SCREEN_W,a->canvas.p+(size_t)y*stride,SCREEN_W*sizeof(px_t));
            a->screen_fade=now_sec();
            a->fade_active=1;
            if(a->screen==SCR_SETTINGS){
                a->hl_anim.active=0;
                a->hl_anim.from=a->hl_anim.to=(float)set_row_y(a->settings_row);
            }
        } else {
            a->fade_active=0;
        }
        a->fade_screen=a->screen;
    }
    if(a->screen==SCR_POWER){
        /* the menu floats over the page it was opened from */
        Screen back=a->sub_back; a->screen=back;
        if(back==SCR_HOME) draw_home(a); else if(back==SCR_APPS) draw_apps(a); else draw_backdrop(a);
        a->screen=SCR_POWER; draw_power(a); return;
    }
    if(a->screen==SCR_HOME) draw_home(a);
    else if(a->screen==SCR_APPS) draw_apps(a);
    else if(a->screen==SCR_SEARCH) draw_search(a);
    else if(a->screen==SCR_SYSTEM){ draw_backdrop(a); draw_system(a); }
    else if(a->screen==SCR_NET){ draw_backdrop(a); ui_draw_net(a); }
    else if(a->screen==SCR_BT){ draw_backdrop(a); ui_draw_bt(a); }
    else if(a->screen==SCR_SSH){ draw_backdrop(a); ui_draw_ssh(a); }
    else if(a->screen==SCR_WIFIPASS){ draw_backdrop(a); draw_wifipass(a); }
    else if(a->screen==SCR_STORE){ draw_backdrop(a); draw_store(a); }
    else if(a->screen==SCR_BOOKS){ draw_backdrop(a); ui_draw_books(a); }
    else if(a->screen==SCR_READER){ draw_backdrop(a); ui_draw_reader(a); }
    else if(a->screen==SCR_INSTALLED){ draw_backdrop(a); draw_installed(a); }
    else if(a->screen==SCR_INFO){ draw_backdrop(a); ui_draw_info(a); }
    else {
        draw_backdrop(a);
        if(a->screen==SCR_SETTINGS)draw_settings(a);
        else if(a->screen==SCR_SYSTEMS)draw_grid(a);
        else if(a->screen==SCR_CONFIRM)draw_confirm(a);
        else if(a->screen==SCR_KEYMAP)draw_keymap(a);
        else if(a->screen==SCR_HOTKEYS)draw_hotkeys(a);
        else if(a->screen==SCR_TIME)draw_time(a);
        else if(a->screen==SCR_POWER){ draw_power(a); }
        else if(a->screen==SCR_GAMEOPTS){ draw_gameopts(a); }
        else if(a->screen==SCR_COLLPICK){ draw_collpick(a); }
        else if(a->screen==SCR_AI){ ui_draw_ai(a); }
        else if(a->screen==SCR_SETUP){ ui_draw_setup(a); }
        else if(a->screen==SCR_SWITCHER){ draw_switcher(a); }
        else if(a->screen==SCR_GAMEINFO){ draw_gameinfo(a); }
        else if(a->screen==SCR_THEMES){ draw_themes(a); }
        else if(a->screen==SCR_QUICKMENU){ draw_quickmenu(a); }
        else if(a->screen==SCR_SAVESHARE){ draw_saveshare(a); }
        else if(a->screen==SCR_TASKS){ draw_tasks(a); }
        else if(a->screen==SCR_BROWSE){ draw_browse(a); }
        else if(a->screen==SCR_PM){ draw_pm(a); }
        else if(a->screen==SCR_BIOS){ draw_bios(a); }
        else if(a->screen==SCR_ADDED){ draw_added(a); }
        else if(a->screen==SCR_SHOTS){ draw_shots(a); }
        else if(a->screen==SCR_HIDDEN){ draw_hidden(a); }
        else if(a->screen==SCR_LIBRARY){ draw_library(a); }
        else if(a->screen==SCR_CHEEVOS){ ui_draw_cheevos(a); }
        else if(a->screen==SCR_CHEATS){ ui_draw_cheats(a); }
        else if(a->screen==SCR_NETPLAY){ ui_draw_netplay(a); }
        else if(a->screen==SCR_SAVEMGR){ ui_draw_savemgr(a); }
        else if(a->screen==SCR_PLAYLIST){ ui_draw_m3u(a); }
        else if(a->screen==SCR_PICK){ ui_draw_pick(a); }
        else if(a->screen==SCR_CORES){ ui_draw_cores(a); }
        else if(a->screen==SCR_SCRAPE){ draw_scrape(a); }
    }
}
void ui_move(App*a,int delta){
    if(!a->nlist)return; int old=a->list_pos; int nw=old+delta;
    if(nw<0)nw=0; if(nw>=a->nlist)nw=a->nlist-1; if(nw==old)return;
    double now=now_sec();
    list_sync(a);                 /* settle any external change first */
    a->list_pos=nw;
    a->list_top=list_window(a);
    anim_to(&a->row_anim,(float)(a->list_top*ROW_H),now,0.16);
    anim_to(&a->hl_anim,(float)(nw*ROW_H),now,0.12);
    a->set.last_game=a->list[nw];
    card_get(a,a->list[nw]);
    a->dirty=1;
}
static void ui_select_collection(App*a,int idx){
    if(idx<0||idx>=a->ncoll)return;
    double now=now_sec(); float cur=anim_eval(&a->rail_anim,now);
    a->recent_mode=0; a->coll_mode=idx;
    build_list(a); a->list_pos=0; a->list_top=0; list_sync(a);
    anim_start(&a->rail_anim,cur,(float)rail_target(a),now,0.26);
    if(a->nlist>0) card_get(a,a->list[a->list_pos]);
    a->dirty=1;
}
/* L/R: step through the rail, the history entry included. */
static void ui_rail_step(App*a,int dir){
    int slots=rail_has_recent(a)+a->ncoll+a->nsys; if(slots<=0)return;
    int slot=(rail_slot(a)+dir+slots)%slots;
    if(rail_has_recent(a)&&slot==0){
        double now=now_sec(); float cur=anim_eval(&a->rail_anim,now);
        a->recent_mode=1; a->coll_mode=-1; a->list_pos=0; build_list(a);
        a->list_top=0; list_sync(a);
        anim_start(&a->rail_anim,cur,(float)rail_target(a),now,0.26);
        if(a->nlist>0) card_get(a,a->list[0]);
        a->dirty=1;
        return;
    }
    int cb=rail_coll_base(a);
    if(slot>=cb&&slot<cb+a->ncoll){ ui_select_collection(a,slot-cb); return; }
    ui_select_system(a,slot-(cb+a->ncoll));
}
/* L2/R2: previous / next letter group. Name sort (alpha_cmp) keeps each
 * letter contiguous, including CJK via pinyin. Other sorts still move to the
 * next different letter in that list's order. */
static char list_bucket_at(int i, void *ctx){
    App *a=ctx;
    if(!a->list||i<0||i>=a->nlist) return '#';
    int gi=a->list[i];
    if(gi<0||gi>=a->ngames) return '#';
    return alpha_bucket(ui_disp_title(&a->games[gi]));
}
static void ui_letter_jump(App*a,int dir){
    if(!a->list||a->nlist<=0){ ui_show_toast(a,"没有可启动的游戏"); return; }
    int np=alpha_seek(a->nlist,a->list_pos,dir,list_bucket_at,a);
    if(np==a->list_pos){ ui_show_toast(a,"没有其他字母"); return; }
    ui_move(a,np-a->list_pos);
    char lab[2]; lab[0]=list_bucket_at(a->list_pos,a); lab[1]=0;
    ui_show_toast(a,"字母 %s",lab);
}
void ui_letter_goto(App*a,const char *spec){
    if(!a||!spec||!spec[0]) return;
    if(a->screen!=SCR_HOME) ui_open_screen(a,SCR_HOME);
    if(!a->list||a->nlist<=0){ ui_show_toast(a,"没有可启动的游戏"); return; }
    int np=alpha_find(a->nlist,spec[0],list_bucket_at,a);
    if(np<0){ ui_show_toast(a,"没有这个字母"); return; }
    if(np!=a->list_pos) ui_move(a,np-a->list_pos);
    char lab[2]; lab[0]=list_bucket_at(a->list_pos,a); lab[1]=0;
    ui_show_toast(a,"字母 %s",lab);
}
/* SELECT: jump to a random game in the current list (muOS "shuffle").
 * The systems grid it used to open is still on the apps page and L/R. */
static void ui_random(App*a){
    if(!a->list||a->nlist<2){ ui_show_toast(a,"没有可启动的游戏"); return; }
    static int seeded; if(!seeded){ srand((unsigned)(time(NULL)^getpid())); seeded=1; }
    int r=rand()%(a->nlist-1); if(r>=a->list_pos) r++;      /* never the current one */
    ui_move(a,r-a->list_pos);
    ui_show_toast(a,"随机：%s",ui_disp_title(&a->games[a->list[a->list_pos]]));
}
void ui_select_system(App*a,int idx){
    if(a->nsys<=0)return; if(idx<0)idx=a->nsys-1; if(idx>=a->nsys)idx=0;
    double now=now_sec(); float cur=anim_eval(&a->rail_anim,now);
    a->recent_mode=0; a->coll_mode=-1; a->sys_index=idx; build_list(a); a->list_pos=0;
    if(a->nlist>0){ int want=0; for(int i=0;i<a->nlist;i++) if(a->list[i]==a->set.last_game){want=i;break;} a->list_pos=want; }
    a->list_top=0; list_sync(a);
    anim_start(&a->rail_anim,cur,(float)rail_target(a),now,0.26);
    a->set.last_system=idx;
    if(a->nlist>0){ a->set.last_game=a->list[a->list_pos]; card_get(a,a->list[a->list_pos]); }
    a->dirty=1;
}
static void toggle_fav_filter(App*a){
    a->set.fav_filter=!a->set.fav_filter;
    build_list(a); a->list_pos=0;
    settings_save(a);
    ui_show_toast(a,a->set.fav_filter?tr("只显示收藏 · %d 款"):"显示全部游戏",a->fav_count);
    a->dirty=1;
}
static void set_volume(App*a){
    char cmd[256]; snprintf(cmd,sizeof(cmd),"amixer -c 0 sset 'digital volume' %d%% >/dev/null 2>&1",a->set.volume);
    if(system(cmd)){}
    /* the power daemon steps the volume in games from here */
    FILE*f=fopen(TS_VOLUME,"w"); if(f){ fprintf(f,"%d\n",a->set.volume); fclose(f); }
}
/* Public setters for the FIFO/osctl path: clamp, apply, persist, redraw. */
void ui_set_volume(App*a,int v){
    if(v<0)v=0; if(v>100)v=100;
    a->set.volume=v; set_volume(a); settings_save(a); a->dirty=1; ui_state_write(a);
}
void ui_set_theme(App*a,int n){
    if(n<0||n>=a->nthemes)return;
    theme_select(a,n); settings_save(a); a->dirty=1; ui_state_write(a);
}
void ui_set_lang(App*a,int l){
    if(l!=0&&l!=1)return;
    a->set.lang=l; lang_apply(a); settings_save(a); a->dirty=1; ui_state_write(a);
}
void ui_set_sort(App*a,int n){
    if(n<0||n>=SORT_MODES)return;
    set_sort(a,n);
}
void ui_set_contrast(App*a,int on){
    a->set.high_contrast=on?1:0; settings_save(a); build_bg(a); a->dirty=1; ui_state_write(a);
}
void ui_set_motion(App*a,int on){
    a->set.reduce_motion=on?1:0; motion_off=a->set.reduce_motion; settings_save(a); a->dirty=1; ui_state_write(a);
}
/* ---------------- settings: one scrolling list in sections ----------------
 * Rows are a table; headers are not selectable. settings_row counts
 * selectable rows only. Values that are not the launcher's own (settings.bin)
 * live in system.conf so the power daemon and the OS scripts see them. */
enum {
    ST_THEME, ST_THEMES, ST_ICONS, ST_SORT, ST_SHOWFILE, ST_LANG, ST_FAV, ST_INTRO, ST_BATPCT, ST_LOWBAT,
    ST_BRIGHT, ST_VOLUME, ST_UISOUND, ST_CTEMP, ST_LED, ST_LEDB,
    ST_SCREENOFF, ST_SLEEP, ST_SLEEPMODE, ST_OFFAFTER, ST_PSHORT, ST_CPU,
    ST_ABSWAP, ST_XYSWAP, ST_KEYMAP, ST_HOTKEYS, ST_RUMBLE,
    ST_TZ, ST_HOUR12, ST_TIME, ST_HDMI, ST_USB, ST_USBDISK, ST_RESET, ST_STOCK, ST_REBOOT, ST_OFF,
    ST_MOTION, ST_CONTRAST,
    ST_AUTOSAVE, ST_AUTORESUME, ST_BOOTLAST, ST_SCANNEST, ST_CONFIRM_LAUNCH,
    ST_LARGETEXT,
    ST_SCRAPER,
    ST_SAVESHARE,
    ST_CHEEVOS,
    ST_NETPLAY,
    ST_HEAD = 100
};
typedef struct { int id; const char *label; } SetRow;
static const SetRow SET_TABLE[]={
    {ST_HEAD,"外观"},
    {ST_THEME,"主题"},{ST_THEMES,"主题管理"},{ST_ICONS,"图标"},{ST_SORT,"排序"},{ST_SHOWFILE,"显示文件名"},{ST_LANG,"语言"},
    {ST_FAV,"只显示收藏"},{ST_INTRO,"开机动画"},{ST_BATPCT,"电量百分比"},{ST_LOWBAT,"低电量变色"},
    {ST_HEAD,"游戏"},
    {ST_AUTOSAVE,"自动存档"},{ST_AUTORESUME,"启动续玩"},{ST_BOOTLAST,"开机进入上次游戏"},{ST_SCANNEST,"扫描子目录"},{ST_CONFIRM_LAUNCH,"启动前确认"},{ST_CHEEVOS,"复古成就"},{ST_NETPLAY,"局域网联机"},{ST_SCRAPER,"在线刮削"},
    {ST_SAVESHARE,"存档共享"},
    {ST_HEAD,"显示与声音"},
    {ST_BRIGHT,"亮度"},{ST_VOLUME,"音量"},{ST_UISOUND,"界面音效"},{ST_CTEMP,"色温"},{ST_LED,"灯光"},{ST_LEDB,"灯光亮度"},
    {ST_HEAD,"无障碍"},
    {ST_MOTION,"减少动画"},{ST_CONTRAST,"高对比度"},{ST_LARGETEXT,"大字模式"},
    {ST_HEAD,"电源"},
    {ST_SCREENOFF,"自动熄屏"},{ST_SLEEP,"自动休眠"},{ST_SLEEPMODE,"休眠方式"},{ST_OFFAFTER,"休眠后自动关机"},
    {ST_PSHORT,"电源键短按"},{ST_CPU,"性能模式"},
    {ST_HEAD,"控制"},
    {ST_ABSWAP,"A/B 键对调"},{ST_XYSWAP,"X/Y 键对调"},{ST_KEYMAP,"按键映射"},{ST_HOTKEYS,"游戏热键"},{ST_RUMBLE,"震动反馈"},
    {ST_HEAD,"系统"},
    {ST_TZ,"时区"},{ST_HOUR12,"12 小时制"},{ST_TIME,"日期与时间"},{ST_HDMI,"HDMI 输出"},{ST_USB,"USB 功能"},
    {ST_USBDISK,"U 盘模式"},{ST_RESET,"恢复出厂设置"},{ST_STOCK,"回到原厂启动器"},
    {ST_REBOOT,"重启设备"},{ST_OFF,"关机"},
};
#define SET_N ((int)(sizeof(SET_TABLE)/sizeof(SET_TABLE[0])))
#define SET_TOP 132
#define SET_BOT 636
#define SET_ITEM_H 54
#define SET_HEAD_H 44
static const int SCREENOFF_OPTS[]={0,1,2,3,5,10,15,30};
static const int LOWBAT_OPTS[]={0,5,10,15,20,25,30,40,50};
static const int SLEEP_OPTS[]={0,3,5,10,15,30,60};
static const int OFFAFTER_OPTS[]={0,1,2,6,12,24,48};
#define NOPT(x) ((int)(sizeof(x)/sizeof(x[0])))
/* Rows that only make sense on some firmwares. "Back to the stock launcher"
 * needs the stock dmenu (tsuchi installed over the stock OS); TsuchiOS has none. */
static int set_shown(int id){
    if(id==ST_STOCK){ static int has=-1; if(has<0) has=access("/mnt/vendor/bin/dmenu.bin",X_OK)==0; return has; }
    return 1;
}
#define SET_HIDDEN(i) (SET_TABLE[i].id!=ST_HEAD&&!set_shown(SET_TABLE[i].id))
static int set_items(void){ int n=0; for(int i=0;i<SET_N;i++) if(SET_TABLE[i].id!=ST_HEAD&&!SET_HIDDEN(i)) n++; return n; }
static int set_row_id(int row){ int n=0; for(int i=0;i<SET_N;i++) if(SET_TABLE[i].id!=ST_HEAD&&!SET_HIDDEN(i)){ if(n==row) return SET_TABLE[i].id; n++; } return -1; }
static int set_row_of(int id){ int n=0; for(int i=0;i<SET_N;i++) if(SET_TABLE[i].id!=ST_HEAD&&!SET_HIDDEN(i)){ if(SET_TABLE[i].id==id) return n; n++; } return 0; }
/* content y of the selected row (top of the row) */
static int set_row_y(int row){
    int y=0,n=0;
    for(int i=0;i<SET_N;i++){
        if(SET_HIDDEN(i)) continue;
        if(SET_TABLE[i].id==ST_HEAD){ y+=SET_HEAD_H; continue; }
        if(n==row) return y; n++; y+=SET_ITEM_H;
    }
    return y;
}
static int set_total_h(void){ int y=0; for(int i=0;i<SET_N;i++) if(!SET_HIDDEN(i)) y+=SET_TABLE[i].id==ST_HEAD?SET_HEAD_H:SET_ITEM_H; return y; }
static int opt_index(const int *opts,int n,int v){ for(int i=0;i<n;i++) if(opts[i]==v) return i; return 0; }
static void sc_step(App*a,int key,const int *opts,int n,int d){
    int i=opt_index(opts,n,sysconf_get(key)); i+=d; if(i<0)i=0; if(i>=n)i=n-1;
    sysconf_set(key,opts[i]); sysconf_save(a->config); a->dirty=1;
}
static void sc_toggle(App*a,int key){ sysconf_set(key,!sysconf_get(key)); sysconf_save(a->config); a->dirty=1; }
static void sc_cycle(App*a,int key,int n,int d){ int v=(sysconf_get(key)+d+n)%n; sysconf_set(key,v); sysconf_save(a->config); a->dirty=1; }
/* tell the daemon now instead of at its next file check */
static void powerd_poke(void){
    FILE*f=fopen(TS_POWERD_PID,"r"); int pid=0;
    if(f){ if(fscanf(f,"%d",&pid)!=1)pid=0; fclose(f); }
    if(pid>0) kill(pid,SIGHUP);
}
static void led_refresh(App*a){
    sysconf_set(SC_LED_RGB,(int)(theme(a)->accent&0xffffff)); sysconf_save(a->config);
    hw_led_apply(sysconf_get(SC_LED),sysconf_get(SC_LED_BRIGHT),theme(a)->accent);
}
static void controls_changed(App*a){ sysconf_save(a->config); hw_ra_override_write(a->config); a->dirty=1; }

/* ---- value column: everything is right-aligned at one edge ------------- */
#define SET_VAL_R 664
static void draw_toggle(App*a,Pal p,int x,int y,int on){
    Canvas*c=&a->canvas; (void)x; int tw=54,th=28;
    int tx=SET_VAL_R-tw, ty=y-1;
    draw_text_right(a,tx-14,y+3,18,on?p.accent:p.dim,on?tr("开启"):tr("关闭"));
    fill_round(c,tx,ty,tw,th,14,on?p.accent:mix(p.text,0,180));
    fill_round(c,tx+(on?tw-th+2:2),ty+2,th-4,th-4,12,p.text);
}
static void draw_slider(App*a,Pal p,int x,int y,int val,const char*label){
    Canvas*c=&a->canvas; (void)x; int tw=244, tx=340;
    if(val<0)val=0; if(val>100)val=100;
    draw_text_right(a,SET_VAL_R,y-9,17,p.dim,label);
    fill_round(c,tx,y+2,tw,5,2,mix(p.text,0,195));
    fill_round(c,tx,y+2,val*tw/100>2?val*tw/100:2,5,2,p.accent);
    fill_round(c,tx+val*tw/100-7,y-3,13,13,6,p.text);
}
static void draw_value(App*a,Pal p,int y,int sel,const char*v,int arrows){
    if(arrows&&sel){
        int w=text_width(a,20,v); int rx=SET_VAL_R;
        draw_text(a,rx-w-42,y+3,20,p.accent,"‹");
        draw_text(a,rx-w,y+3,20,p.text,v);
        draw_text(a,rx+7,y+3,20,p.accent,"›");
    } else draw_text_right(a,SET_VAL_R,y+3,20,sel?p.text:p.dim,v);
}
/* Segmented options, right-aligned. Used for the 2-3 choice rows instead of
 * floating chips at x=250, which never lined up with the other values. */
static void draw_chip_set(App*a,Pal p,int y,int sel,int cur,const char*const*labels,int n,int minw){
    Canvas*c=&a->canvas; int gap=8,pad=22, h=34;
    int w[8], total=0;
    if(n>8)n=8;
    for(int i=0;i<n;i++){ w[i]=text_width(a,16,labels[i])+pad; if(w[i]<minw)w[i]=minw; total+=w[i]; }
    total+=gap*(n-1);
    int x=SET_VAL_R-total, ty=y-4;
    for(int i=0;i<n;i++){
        int on=(i==cur);
        fill_round_alpha(c,x,ty,w[i],h,10,on?p.accent:p.text,on?46:8);
        stroke_round(c,x,ty,w[i],h,10,on?p.accent:p.text,on?235:30);
        draw_text_center(a,x+w[i]/2,ty+7,16,on?p.text:p.dim,labels[i]);
        x+=w[i]+gap;
    }
    (void)sel;
}
static void minutes_text(int v,char*out,int n,int hours){
    if(v<=0) snprintf(out,n,"%s",tr("永不"));
    else snprintf(out,n,tr(hours?"%d 小时":"%d 分钟"),v);
}
static void draw_set_row(App*a,Pal p,int id,int y,int sel){
    Canvas*c=&a->canvas; char b[96];
    switch(id){
    case ST_THEMES: draw_text_right(a,SET_VAL_R,y+3,20,sel?p.accent:p.dim,"›"); break;
    case ST_THEME:{
        int n=a->nthemes; if(n<1) break;
        int show=n<4?n:4;
        int first=a->set.theme-show/2; if(first<0)first=0; if(first>n-show)first=n-show;
        int sw=96, gap=8, sh=40;
        int sx=SET_VAL_R-(show*sw+(show-1)*gap), sy=y-6;
        for(int t=first;t<n&&t<first+show;t++){
            const Theme*T=&a->themes[t];
            int x2=sx+(t-first)*(sw+gap); int on=(a->set.theme==t);
            vgrad_round(c,x2,sy,sw,sh,10,T->bg_top,T->bg_bot);
            fill_round(c,x2+8,sy+sh-8,sw-16,2,1,T->accent);
            stroke_round(c,x2,sy,sw,sh,10,on?p.accent:p.text,on?245:38);
            char nm[40],nmfit[40]; snprintf(nm,sizeof(nm),"%s",a->set.lang==1?T->name_en:T->name);
            const char *nf=ui_fit_text(a,14,nm,sw-16,nmfit,sizeof(nmfit));
            draw_text_center(a,x2+sw/2,sy+10,14,on?T->text:T->dim,nf);
        }
        break; }
    case ST_ICONS: case ST_SORT: case ST_LANG:{
        static const char* const sorts[SORT_MODES]={"名称","最近玩","玩得最久"};
        static const char* const langs[2]={"中文","English"};
        int cur=id==ST_ICONS?a->set.icon_pack:id==ST_SORT?a->set.sort:a->set.lang;
        if(id==ST_ICONS){
            const char* labs[ICON_PACKS];
            for(int i=0;i<ICON_PACKS;i++) labs[i]=icon_pack_title(i);
            draw_chip_set(a,p,y,sel,cur,labs,ICON_PACKS,82);
        } else if(id==ST_SORT){
            draw_chip_set(a,p,y,sel,cur,sorts,SORT_MODES,76);
        } else {
            draw_chip_set(a,p,y,sel,cur,langs,2,76);
        }
        break; }
    case ST_FAV: draw_toggle(a,p,300,y+2,a->set.fav_filter); break;
    case ST_SHOWFILE: draw_toggle(a,p,300,y+2,sysconf_get(SC_SHOW_FILE)); break;
    case ST_INTRO: draw_toggle(a,p,300,y+2,sysconf_get(SC_INTRO)); break;
    case ST_BATPCT: draw_toggle(a,p,300,y+2,sysconf_get(SC_BATTERY_PCT)); break;
    case ST_LOWBAT:{
        int v=sysconf_get(SC_LOW_BAT);
        if(v<=0) snprintf(b,sizeof(b),"%s",tr("永不"));
        else snprintf(b,sizeof(b),"%d%%",v);
        draw_value(a,p,y,sel,b,1);
        break; }
    case ST_HOUR12: draw_toggle(a,p,300,y+2,sysconf_get(SC_HOUR12)); break;
    case ST_ABSWAP: draw_toggle(a,p,300,y+2,sysconf_get(SC_AB_SWAP)); break;
    case ST_XYSWAP: draw_toggle(a,p,300,y+2,sysconf_get(SC_XY_SWAP)); break;
    case ST_RUMBLE: draw_toggle(a,p,300,y+2,sysconf_get(SC_RUMBLE)); break;
    case ST_MOTION: draw_toggle(a,p,300,y+2,a->set.reduce_motion); break;
    case ST_CONTRAST: draw_toggle(a,p,300,y+2,a->set.high_contrast); break;
    case ST_AUTOSAVE: draw_toggle(a,p,300,y+2,sysconf_get(SC_AUTO_SAVE)); break;
    case ST_AUTORESUME: draw_toggle(a,p,300,y+2,sysconf_get(SC_AUTO_RESUME)); break;
    case ST_BOOTLAST: draw_toggle(a,p,300,y+2,boot_last_on(sysconf_get(SC_BOOT_LAST))); break;
    case ST_SCANNEST: draw_toggle(a,p,300,y+2,sysconf_get(SC_SCAN_NESTED)); break;
    case ST_CONFIRM_LAUNCH: draw_toggle(a,p,300,y+2,launch_needs_confirm(sysconf_get(SC_CONFIRM_LAUNCH))); break;
    case ST_LARGETEXT: draw_toggle(a,p,300,y+2,sysconf_get(SC_LARGE_TEXT)); break;
    case ST_SCRAPER: draw_text_right(a,SET_VAL_R,y+3,20,sel?p.accent:p.dim,"›"); break;
    case ST_SAVESHARE: draw_text_right(a,SET_VAL_R,y+3,20,sel?p.accent:p.dim,"›"); break;
    case ST_CHEEVOS: draw_text_right(a,SET_VAL_R,y+3,20,sel?p.accent:p.dim,"›"); break;
    case ST_NETPLAY: draw_text_right(a,SET_VAL_R,y+3,20,sel?p.accent:p.dim,"›"); break;
    case ST_BRIGHT:{ int v=(a->set.brightness-20)*100/235; snprintf(b,sizeof(b),"%d%%",v<0?0:v); draw_slider(a,p,300,y+15,v,b); break; }
    case ST_VOLUME:{ snprintf(b,sizeof(b),"%d%%",a->set.volume); draw_slider(a,p,300,y+15,a->set.volume,b); break; }
    case ST_UISOUND: draw_toggle(a,p,300,y+2,ui_sound_on(sysconf_get(SC_UI_SOUND))); break;
    case ST_LEDB:{ int v=sysconf_get(SC_LED_BRIGHT)*100/255; snprintf(b,sizeof(b),"%d%%",v); draw_slider(a,p,300,y+15,v,b); break; }
    case ST_CTEMP:{
        int v=sysconf_get(SC_COLOR_TEMP);
        if(v==0) snprintf(b,sizeof(b),"%s",tr("标准")); else snprintf(b,sizeof(b),"%+d",v/51);
        draw_slider(a,p,300,y+15,(v+255)*100/510,b);
        break; }
    case ST_LED: draw_value(a,p,y,sel,hw_led_present()?hw_led_name(sysconf_get(SC_LED)):tr("本机没有灯光"),hw_led_present()); break;
    case ST_SCREENOFF: minutes_text(sysconf_get(SC_SCREEN_OFF),b,sizeof(b),0); draw_value(a,p,y,sel,b,1); break;
    case ST_SLEEP: minutes_text(sysconf_get(SC_SLEEP_AFTER),b,sizeof(b),0); draw_value(a,p,y,sel,b,1); break;
    case ST_OFFAFTER: minutes_text(sysconf_get(SC_OFF_AFTER_SLEEP),b,sizeof(b),1); draw_value(a,p,y,sel,b,1); break;
    case ST_SLEEPMODE:{ static const char*o[]={"保持联网","深度休眠"}; int v=sysconf_get(SC_SLEEP_MODE); draw_value(a,p,y,sel,o[v==1],1); break; }
    case ST_PSHORT:{ static const char*o[]={"休眠","电源菜单","无动作"}; int v=sysconf_get(SC_POWER_SHORT); draw_value(a,p,y,sel,o[v<0||v>2?0:v],1); break; }
    case ST_CPU: draw_value(a,p,y,sel,hw_cpu_name(sysconf_get(SC_CPU)),1); break;
    case ST_TZ: draw_value(a,p,y,sel,hw_zone_label(hw_zone_current()),1); break;
    case ST_HDMI: draw_value(a,p,y,sel,sysconf_get(SC_HDMI)?"插入时自动切换":"关闭",1); break;
    case ST_USB: draw_value(a,p,y,sel,sysconf_get(SC_USB)?"仅充电（重启生效）":"ADB 调试",1); break;
    case ST_TIME:{
        time_t t=time(NULL); struct tm tm; localtime_r(&t,&tm);
        snprintf(b,sizeof(b),"%04d-%02d-%02d %02d:%02d  ›",tm.tm_year+1900,tm.tm_mon+1,tm.tm_mday,tm.tm_hour,tm.tm_min);
        draw_text_right(a,SET_VAL_R,y+3,20,sel?p.text:p.dim,b); break; }
    case ST_KEYMAP: case ST_HOTKEYS: draw_text_right(a,SET_VAL_R,y+3,20,sel?p.accent:p.dim,"›"); break;
    default: draw_text_right(a,SET_VAL_R,y+3,20,sel?p.accent:p.dim,tr("执行 ›")); break;
    }
}
static void draw_settings(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas; double now=now_sec();
    int nitems=set_items(); if(nitems<1)nitems=1; if(a->settings_row>=nitems) a->settings_row=nitems-1;
    char sub[64]; snprintf(sub,sizeof(sub),tr("%d 项  ·  L / R 跳分组"),nitems);
    ui_page_header(a,p,"设置",sub);
    anim_to(&a->hl_anim,(float)set_row_y(a->settings_row),now,0.14);
    float hy=anim_eval(&a->hl_anim,now);
    /* scroll keeps the highlight inside the band, following it smoothly */
    float view=SET_BOT-SET_TOP, top=a->set_scroll;
    if(hy-top<SET_ITEM_H*1.2f) top=hy-SET_ITEM_H*1.2f;
    if(hy-top>view-SET_ITEM_H*2.2f) top=hy-(view-SET_ITEM_H*2.2f);
    float maxs=(float)set_total_h()-view; if(maxs<0)maxs=0;
    if(top>maxs)top=maxs; if(top<0)top=0;
    a->set_scroll=top;
    int hly=SET_TOP+(int)(hy-top)+8;
    /* One rounded card for the current row: a soft accent wash and an inset
     * left edge, instead of a full-width white bar that reads as a table. */
    fill_round_alpha(c,32,hly-8,656,SET_ITEM_H-6,14,p.accent,24);
    stroke_round(c,32,hly-8,656,SET_ITEM_H-6,14,p.accent,84);
    fill_round(c,34,hly-2,3,SET_ITEM_H-18,2,p.accent);
    int y=0,n=0;
    for(int i=0;i<SET_N;i++){
        const SetRow*r=&SET_TABLE[i];
        if(SET_HIDDEN(i)) continue;
        int sy=SET_TOP+(int)(y-top);
        if(r->id==ST_HEAD){
            /* Do not draw an orphaned section heading at the bottom when none
             * of its items fit inside the visible scroll band. */
            if(sy>SET_TOP-32&&sy+SET_HEAD_H+8<SET_BOT-24){
                int lw=text_width(a,17,r->label);
                draw_text(a,42,sy+15,17,p.accent,r->label);
                fill_rect_alpha(c,42+lw+14,sy+24,636-lw,1,p.text,24);
            }
            y+=SET_HEAD_H; continue;
        }
        int sel=(n==a->settings_row);
        if(sy+8>SET_TOP-20&&sy+8<SET_BOT-24){
            draw_text(a,56,sy+10,21,sel?p.text:p.dim,r->label);
            draw_set_row(a,p,r->id,sy+8,sel);
        }
        n++; y+=SET_ITEM_H;
    }
    /* scroll position */
    float total=(float)set_total_h();
    if(total>view){ int th=(int)(view*view/total), ty=SET_TOP+(int)((view-th)*top/maxs);
        fill_round_alpha(c,700,SET_TOP,4,(int)view,2,p.text,16); fill_round(c,700,ty,4,th,2,p.accent); }
    static const char *hk[]={"A","B","↑↓","←→","L/R"};
    static const char *hl[]={"确认","返回","选择","调整","分组"};
    ui_footer_hints(a,p,664,hk,hl,5);
}
/* jump straight to a row, scroll settled (render tool, remote control) */
void ui_settings_jump(App*a,int row){
    int n=set_items(); if(row<0)row=0; if(row>=n)row=n-1;
    a->settings_row=row; float y=(float)set_row_y(row);
    a->hl_anim.active=0; a->hl_anim.from=a->hl_anim.to=y;
    float view=SET_BOT-SET_TOP, top=y-(view-SET_ITEM_H*2.2f), maxs=(float)set_total_h()-view;
    if(top>maxs)top=maxs; if(top<0)top=0; a->set_scroll=top;
}
static void open_confirm(App*a,int action,Screen back){ a->confirm_action=action; a->confirm_sel=0; a->confirm_back=back; a->screen=SCR_CONFIRM; a->dirty=1; }
static void settings_adjust(App*a,int id,int d,int is_a){
    switch(id){
    case ST_THEME: theme_select(a,(a->set.theme+d+a->nthemes)%a->nthemes); settings_save(a); if(sysconf_get(SC_LED)==1) led_refresh(a); a->dirty=1; break;
    case ST_THEMES: if(is_a){ ui_themes(a); return; } break;
    case ST_ICONS: a->set.icon_pack=(a->set.icon_pack+d+ICON_PACKS)%ICON_PACKS; icons_reset(a); settings_save(a); a->dirty=1; break;
    case ST_SORT: set_sort(a,(a->set.sort+d+SORT_MODES)%SORT_MODES); break;
    case ST_SHOWFILE: sc_toggle(a,SC_SHOW_FILE); build_list(a); a->dirty=1; break;
    case ST_LANG: a->set.lang=!a->set.lang; lang_apply(a); settings_save(a); a->dirty=1; break;
    case ST_FAV: toggle_fav_filter(a); break;
    case ST_INTRO: sc_toggle(a,SC_INTRO); break;
    case ST_BATPCT: sc_toggle(a,SC_BATTERY_PCT); break;
    case ST_LOWBAT: sc_step(a,SC_LOW_BAT,LOWBAT_OPTS,NOPT(LOWBAT_OPTS),is_a?1:d); break;
    case ST_HOUR12: sc_toggle(a,SC_HOUR12); a->clock_min=-1; break;
    case ST_AUTOSAVE: sc_toggle(a,SC_AUTO_SAVE); hw_ra_override_write(a->config); break;
    case ST_AUTORESUME: sc_toggle(a,SC_AUTO_RESUME); hw_ra_override_write(a->config); break;
    case ST_BOOTLAST: sc_toggle(a,SC_BOOT_LAST); break;
    case ST_SCANNEST:{
        sc_toggle(a,SC_SCAN_NESTED);
        char cache[512];
        int kn=snprintf(cache,sizeof(cache),"%s/index.cache",a->config);
        if(kn>0&&kn<(int)sizeof(cache)) unlink(cache);
        ui_show_toast(a,"下次启动后重新扫描");
        break; }
    case ST_CONFIRM_LAUNCH: sc_toggle(a,SC_CONFIRM_LAUNCH); break;
    case ST_LARGETEXT: sc_toggle(a,SC_LARGE_TEXT); text_scale_set(a, sysconf_get(SC_LARGE_TEXT)?115:100); a->dirty=1; break;
    case ST_SCRAPER: if(is_a){ ui_scrape(a); return; } break;
    case ST_SAVESHARE: if(is_a){ ui_saveshare(a); return; } break;
    case ST_CHEEVOS: if(is_a){ ui_cheevos_open(a); return; } break;
    case ST_NETPLAY: if(is_a){ ui_netplay_open(a); return; } break;
    case ST_MOTION: a->set.reduce_motion=!a->set.reduce_motion; motion_off=a->set.reduce_motion; settings_save(a); a->dirty=1; break;
    case ST_CONTRAST: a->set.high_contrast=!a->set.high_contrast; settings_save(a); build_bg(a); a->dirty=1; break;
    case ST_BRIGHT: if(is_a)break; { int v=a->set.brightness+d*10; if(v<20)v=20; if(v>255)v=255; a->set.brightness=v; disp_brightness(a,v); settings_save(a); a->dirty=1; } break;
    case ST_VOLUME: if(is_a)break; a->set.volume+=d*5; if(a->set.volume<0)a->set.volume=0; if(a->set.volume>100)a->set.volume=100; set_volume(a); settings_save(a); a->dirty=1; break;
    case ST_UISOUND: sc_toggle(a,SC_UI_SOUND); break;
    case ST_CTEMP: if(is_a){ sysconf_set(SC_COLOR_TEMP,0); } else { int v=sysconf_get(SC_COLOR_TEMP)+d*51; if(v<-255)v=-255; if(v>255)v=255; sysconf_set(SC_COLOR_TEMP,v); }
        sysconf_save(a->config); hw_color_temp_apply(sysconf_get(SC_COLOR_TEMP)); a->dirty=1; break;
    case ST_LED: if(!hw_led_present()){ ui_show_toast(a,"本机没有灯光"); break; } sc_cycle(a,SC_LED,HW_LED_MODES,d); led_refresh(a); break;
    case ST_LEDB: if(is_a)break; { int v=sysconf_get(SC_LED_BRIGHT)+d*32; if(v<0)v=0; if(v>255)v=255; sysconf_set(SC_LED_BRIGHT,v); led_refresh(a); a->dirty=1; } break;
    case ST_SCREENOFF: sc_step(a,SC_SCREEN_OFF,SCREENOFF_OPTS,NOPT(SCREENOFF_OPTS),is_a?1:d); powerd_poke(); break;
    case ST_SLEEP: sc_step(a,SC_SLEEP_AFTER,SLEEP_OPTS,NOPT(SLEEP_OPTS),is_a?1:d); powerd_poke(); break;
    case ST_OFFAFTER: sc_step(a,SC_OFF_AFTER_SLEEP,OFFAFTER_OPTS,NOPT(OFFAFTER_OPTS),is_a?1:d); powerd_poke(); break;
    case ST_SLEEPMODE: sc_cycle(a,SC_SLEEP_MODE,2,d); powerd_poke(); break;
    case ST_PSHORT: sc_cycle(a,SC_POWER_SHORT,3,d); powerd_poke(); break;
    case ST_CPU: { int v=sysconf_get(SC_CPU)+d; if(is_a) v=(sysconf_get(SC_CPU)+1)%3; if(v<0)v=0; if(v>2)v=2; sysconf_set(SC_CPU,v); sysconf_save(a->config); hw_cpu_apply(v); a->dirty=1; } break;
    case ST_ABSWAP: sc_toggle(a,SC_AB_SWAP); controls_changed(a); ui_show_toast(a,sysconf_get(SC_AB_SWAP)?"A/B 已对调（界面与游戏）":"A/B 已恢复"); break;
    case ST_XYSWAP: sc_toggle(a,SC_XY_SWAP); controls_changed(a); break;
    case ST_RUMBLE: sc_toggle(a,SC_RUMBLE); if(sysconf_get(SC_RUMBLE)) hw_rumble(80); powerd_poke(); break;
    case ST_KEYMAP: if(is_a){ a->key_sel=0; a->screen=SCR_KEYMAP; a->dirty=1; } break;
    case ST_HOTKEYS: if(is_a){ a->hk_sel=0; a->screen=SCR_HOTKEYS; a->dirty=1; } break;
    case ST_TZ: { int n=hw_zone_count(); int z=(hw_zone_current()+(is_a?1:d)+n)%n; hw_zone_set(z); a->clock_min=-1; a->dirty=1; } break;
    case ST_TIME: if(is_a){ time_t t=time(NULL); struct tm tm; localtime_r(&t,&tm);
        a->time_v[0]=tm.tm_year+1900; a->time_v[1]=tm.tm_mon+1; a->time_v[2]=tm.tm_mday; a->time_v[3]=tm.tm_hour; a->time_v[4]=tm.tm_min;
        a->time_sel=0; a->screen=SCR_TIME; a->dirty=1; } break;
    case ST_HDMI: sc_toggle(a,SC_HDMI); powerd_poke(); break;
    case ST_USB: sc_toggle(a,SC_USB); hw_usb_apply(sysconf_get(SC_USB)); ui_show_toast(a,"重启后生效"); break;
    case ST_USBDISK: if(is_a) open_confirm(a,5,SCR_SETTINGS); break;
    case ST_RESET: if(is_a) open_confirm(a,4,SCR_SETTINGS); break;
    case ST_STOCK: if(is_a) open_confirm(a,1,SCR_SETTINGS); break;
    case ST_REBOOT: if(is_a) open_confirm(a,2,SCR_SETTINGS); break;
    case ST_OFF: if(is_a) open_confirm(a,3,SCR_SETTINGS); break;
    }
}
static void settings_key(App*a,int key){
    int n=set_items();
    if(key==K_UP){ a->settings_row=(a->settings_row+n-1)%n; a->dirty=1; }
    else if(key==K_DOWN){ a->settings_row=(a->settings_row+1)%n; a->dirty=1; }
    else if(key==K_L||key==K_R){
        /* jump to the previous/next section's first visible row */
        int cur=set_row_id(a->settings_row), idx=0;
        for(int i=0;i<SET_N;i++) if(SET_TABLE[i].id==cur){ idx=i; break; }
        int heads[16],nh=0; for(int i=0;i<SET_N&&nh<16;i++) if(SET_TABLE[i].id==ST_HEAD) heads[nh++]=i;
        int sec=0; for(int h=0;h<nh;h++) if(heads[h]<idx) sec=h;
        sec+=key==K_R?1:-1; if(sec<0)sec=nh-1; if(sec>=nh)sec=0;
        for(int j=heads[sec]+1;j<SET_N&&SET_TABLE[j].id!=ST_HEAD;j++){
            if(!SET_HIDDEN(j)){ a->settings_row=set_row_of(SET_TABLE[j].id); break; }
        }
        a->dirty=1;
    }
    else if(key==K_LEFT||key==K_RIGHT) settings_adjust(a,set_row_id(a->settings_row),key==K_RIGHT?1:-1,0);
    else if(key==K_A) settings_adjust(a,set_row_id(a->settings_row),1,1);
    else if(key==K_B||key==K_START){ a->screen=SCR_APPS; settings_save(a); a->dirty=1; }
}

/* ---------------- 按键映射: which physical button drives each one --------- */
static void draw_keymap(App*a){
    Pal p=ui_pal(a);
    ui_page_header(a,p,"按键映射","左边是游戏里的按键，右边是按下的实体键；界面和游戏都生效");
    for(int i=0;i<LB_COUNT;i++){
        int y=154+i*46, sel=(i==a->key_sel);
        if(sel) ui_sel_row(a,28,y-6,664,42);
        draw_text(a,60,y+2,21,sel?p.text:p.dim,hw_lb_name(i));
        int ph=hw_phys_for(i);
        char b[48]; snprintf(b,sizeof(b),"%s %s",tr("实体键"),hw_lb_name(ph));
        draw_value(a,p,y-1,sel,b,1);
        if(ph!=i) draw_text(a,560,y+4,15,p.accent2,"已改");
    }
    draw_text_center(a,360,618,15,p.dim,sysconf_get(SC_AB_SWAP)||sysconf_get(SC_XY_SWAP)?"A/B、X/Y 对调在此之上生效":"");
    static const char *hk[]={"←→","Y","B"};
    static const char *hl[]={"调整","重置","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
static void keymap_key(App*a,int key){
    if(key==K_UP){ a->key_sel=(a->key_sel+LB_COUNT-1)%LB_COUNT; a->dirty=1; }
    else if(key==K_DOWN){ a->key_sel=(a->key_sel+1)%LB_COUNT; a->dirty=1; }
    else if(key==K_LEFT||key==K_RIGHT||key==K_A){
        int k=SC_KM_A+a->key_sel; int v=sysconf_get(k)+(key==K_LEFT?-1:1);
        sysconf_set(k,(v+LB_COUNT)%LB_COUNT); controls_changed(a);
    }
    else if(key==K_Y){ for(int i=0;i<LB_COUNT;i++) sysconf_set(SC_KM_A+i,i); controls_changed(a); ui_show_toast(a,"按键映射已恢复默认"); }
    else if(key==K_B){ a->screen=SCR_SETTINGS; a->dirty=1; }
}

/* ---------------- 游戏热键: MENU + button inside RetroArch ---------------- */
static void draw_hotkeys(App*a){
    Pal p=ui_pal(a);
    ui_page_header(a,p,"游戏热键","游戏中按住 MENU 再按对应键；下次启动游戏生效");
    for(int i=0;i<HK_COUNT;i++){
        int y=156+i*50, sel=(i==a->hk_sel);
        if(sel) ui_sel_row(a,28,y-6,664,44);
        draw_text(a,60,y+2,21,sel?p.text:p.dim,hw_hk_label(i));
        char b[48]; hw_hk_value(sysconf_get(SC_HK_MENU+i),b,sizeof(b));
        draw_value(a,p,y-1,sel,b,1);
    }
    int y=156+HK_COUNT*50+16;
    draw_text(a,60,y,17,p.dim,"固定：MENU + 音量 调亮度，MENU + ←/→ 切换存档位，音量键 调音量");
    draw_text(a,60,y+30,17,p.dim,"长按电源键：存档并退出游戏，然后打开电源菜单");
    static const char *hk[]={"←→","Y","B"};
    static const char *hl[]={"调整","重置","返回"};
    ui_footer_hints(a,p,664,hk,hl,3);
}
static void hotkeys_key(App*a,int key){
    if(key==K_UP){ a->hk_sel=(a->hk_sel+HK_COUNT-1)%HK_COUNT; a->dirty=1; }
    else if(key==K_DOWN){ a->hk_sel=(a->hk_sel+1)%HK_COUNT; a->dirty=1; }
    else if(key==K_LEFT||key==K_RIGHT||key==K_A){
        int k=SC_HK_MENU+a->hk_sel; int v=sysconf_get(k)+(key==K_LEFT?-1:1);
        v=(v+HK_OPTS)%HK_OPTS;
        if(v==0&&a->hk_sel!=HK_MENU) v=key==K_LEFT?HK_OPTS-1:1;   /* MENU alone only opens the menu */
        sysconf_set(k,v); controls_changed(a); powerd_poke();
    }
    else if(key==K_Y){ for(int i=0;i<HK_COUNT;i++) sysconf_set(SC_HK_MENU+i,hw_hk_default(i)); controls_changed(a); powerd_poke(); ui_show_toast(a,"热键已恢复默认"); }
    else if(key==K_B){ a->screen=SCR_SETTINGS; a->dirty=1; }
}

/* ---------------- 日期与时间 ---------------- */
static int days_in(int y,int m){ static const int d[]={31,28,31,30,31,30,31,31,30,31,30,31}; return m==2&&((y%4==0&&y%100)||y%400==0)?29:d[(m-1)%12]; }
static void draw_time(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_page_header(a,p,"日期与时间","手动设置会关闭网络对时；联网后可在 系统 > 时间同步 重新对时");
    static const char*names[5]={"年","月","日","时","分"};
    int xs[5]={114,248,354,484,590};
    for(int i=0;i<5;i++){
        int sel=(i==a->time_sel); int w=i==0?116:80, x=xs[i]-w/2, y=296;
        fill_round_alpha(c,x,y,w,88,16,sel?p.accent:p.text,sel?48:12);
        stroke_round(c,x,y,w,88,16,sel?p.accent:p.text,sel?230:40);
        char b[16]; snprintf(b,sizeof(b),i==0?"%04d":"%02d",a->time_v[i]);
        draw_text_center(a,xs[i],y+23,36,sel?p.text:p.dim,b);
        draw_text_center(a,xs[i],y+102,16,sel?p.text:p.dim,names[i]);
        if(sel){ draw_text_center(a,xs[i],y-34,20,p.accent,"▲"); draw_text_center(a,xs[i],y+130,20,p.accent,"▼"); }
    }
    draw_text_center(a,190,318,32,p.dim,"-");
    draw_text_center(a,301,318,32,p.dim,"-");
    draw_text_center(a,537,315,32,p.dim,":");
    static const char *hk[]={"↑↓","←→","A","B"};
    static const char *hl[]={"调整","选择","确认","取消"};
    ui_footer_hints(a,p,664,hk,hl,4);
}
static void time_key(App*a,int key){
    int *v=a->time_v;
    if(key==K_LEFT){ a->time_sel=(a->time_sel+4)%5; }
    else if(key==K_RIGHT){ a->time_sel=(a->time_sel+1)%5; }
    else if(key==K_UP||key==K_DOWN){
        int d=key==K_UP?1:-1, i=a->time_sel;
        static const int lo[5]={2024,1,1,0,0}, hi[5]={2099,12,31,23,59};
        int top=i==2?days_in(v[0],v[1]):hi[i];
        v[i]+=d; if(v[i]>top)v[i]=lo[i]; if(v[i]<lo[i])v[i]=top;
        int md=days_in(v[0],v[1]);
        if(v[2]>md) v[2]=md;
    }
    else if(key==K_A){
        if(v[2]>days_in(v[0],v[1])) v[2]=days_in(v[0],v[1]);
        struct tm tm; memset(&tm,0,sizeof(tm));
        tm.tm_year=v[0]-1900; tm.tm_mon=v[1]-1; tm.tm_mday=v[2]; tm.tm_hour=v[3]; tm.tm_min=v[4];
        hw_time_set(&tm); a->clock_min=-1;
        ui_show_toast(a,"时间已设置"); a->screen=a->setup_return?SCR_SETUP:SCR_SETTINGS; a->setup_return=0;
    }
    else if(key==K_B){ a->screen=a->setup_return?SCR_SETUP:SCR_SETTINGS; a->setup_return=0; }
    a->dirty=1;
}

/* ---------------- power menu (POWER held, or short press set to menu) ---- */
static void draw_power(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_dim(a,170);
    fill_round_alpha(c,164,194,392,364,28,0,96);
    fill_round(c,172,188,376,356,24,rgb(26,27,32)); stroke_round(c,172,188,376,356,24,p.text,38);
    draw_text_center(a,360,210,22,p.text,"电源");
    fill_round(c,340,242,40,3,1,p.accent);
    static const char*items[4]={"休眠","重启","关机","取消"};
    for(int i=0;i<4;i++){
        int y=262+i*54, sel=(i==a->power_sel);
        fill_round(c,214,y,292,44,12,sel?p.accent:rgb(36,37,43));
        if(!sel) stroke_round(c,214,y,292,44,12,p.text,26);
        draw_text_center(a,360,y+11,19,sel?rgb(20,20,24):p.text,items[i]);
    }
    static const char *hk[]={"↑↓","A","B"};
    static const char *hl[]={"选择","确认","取消"};
    ui_footer_hints(a,p,496,hk,hl,3);
}
static void power_key(App*a,int key){
    if(key==K_UP){ a->power_sel=(a->power_sel+3)%4; }
    else if(key==K_DOWN){ a->power_sel=(a->power_sel+1)%4; }
    else if(key==K_A){
        int s=a->power_sel; a->screen=a->sub_back;
        if(s==0){
            /* the daemon does the sleep (it owns pause/resume); ask it */
            FILE*f=fopen(TS_POWERD_PID,"r"); int pid=0;
            if(f){ if(fscanf(f,"%d",&pid)!=1)pid=0; fclose(f); }
            if(pid>0) kill(pid,SIGUSR1); else { int fd=open("/sys/power/state",O_WRONLY); if(fd>=0){ if(write(fd,"mem",3)<0){} close(fd); } }
        }
        else if(s==1){ settings_save(a); fav_save(a); disp_shutdown(a); sync(); system("reboot"); }
        else if(s==2){ settings_save(a); fav_save(a); disp_shutdown(a); sync(); system("poweroff"); }
    }
    else if(key==K_B){ a->screen=a->sub_back; }
    a->dirty=1;
}
void ui_power_menu(App*a){
    if(a->screen==SCR_POWER) return;
    a->sub_back=a->screen==SCR_CONFIRM?SCR_APPS:a->screen; a->power_sel=0; a->screen=SCR_POWER; a->dirty=1;
}
static void factory_reset(App*a){
    settings_wipe(a->config);
    /* osctl ssh off writes /data/os/ssh.off, not the copy under the config dir. */
    unlink("/data/os/ssh.off");
    unlink("/data/os/adb.off");
    unlink("/data/retroarch/retroarch.cfg");
    unlink("/data/timezone");
    unlink("/data/no-adb");
    unlink("/data/ntp-enabled");
}
/* Replace %ROM% / %CORE% / %SYS% in a launch template. */
static void subst_cmd(const char *tpl,const char *rom,const char *core,const char *sys,char *out,int cap){
    int o=0;
    for(const char *p=tpl;*p&&o<cap-1;){
        if(!strncmp(p,"%ROM%",5)){ int n=(int)strlen(rom); if(o+n<cap-1){ memcpy(out+o,rom,n); o+=n; } p+=5; continue; }
        if(!strncmp(p,"%CORE%",6)){ int n=(int)strlen(core); if(o+n<cap-1){ memcpy(out+o,core,n); o+=n; } p+=6; continue; }
        if(!strncmp(p,"%SYS%",5)){ int n=(int)strlen(sys); if(o+n<cap-1){ memcpy(out+o,sys,n); o+=n; } p+=5; continue; }
        out[o++]=*p++;
    }
    out[o]=0;
}
/* Run the launch script in the foreground and come back to the UI afterwards.
 * Needed on firmwares without the stock dmenu_ln restart loop (BaseOS): there
 * is nobody to relaunch us after the emulator exits. */
static long dir_mtime(const char*dir){ struct stat st; return stat(dir,&st)?0:(long)st.st_mtime; }
static void run_inline(App*a,int port,const char*portdir){
    long ports_mt=port&&portdir?dir_mtime(portdir):0;
    if(a->disp_ok){ sfx_shutdown(a); disp_shutdown(a); }
    pid_t pid=fork();
    if(pid==0){
        /* Own process group: the power daemon ends a port (which has no
         * RetroArch command port) by signalling the whole group, so the
         * port's helpers (gptokeyb, the game binary) go with it. */
        setpgid(0,0);
        execl("/bin/sh","sh","/tmp/.next",(char*)NULL);
        _exit(127);
    }
    if(pid>0){
        setpgid(pid,pid);
        /* "<pid> port" tells the daemon this is not RetroArch */
        FILE*g=fopen(TS_INGAME,"w"); if(g){ fprintf(g,"%d%s\n",(int)pid,port?" port":""); fclose(g); }
        int st=0;
        while(waitpid(pid,&st,0)<0 && errno==EINTR){}
        /* The launch shell is only the group leader: when the power daemon
         * ends a port the shell goes first while the game is still saving
         * and holding the screen. Wait for the rest of the group (the daemon
         * SIGKILLs it after 3 s). */
        for(int i=0;i<40&&kill(-pid,0)==0;i++) usleep(100000);
    }
    remove("/tmp/.next"); remove(TS_INGAME);
    /* the buttons pressed in the game are not for the menu */
    input_after_game(a);
    if(a->screen==SCR_SWITCHER) sw_load(a);
    if(a->screen==SCR_GAMEINFO) info_load(a);
    /* PortMaster installed or removed ports: the library indices would all
     * move, so start over (the scan cache sees the changed folder). */
    if(port&&portdir&&g_argv&&dir_mtime(portdir)!=ports_mt
       &&access(TS_POWERMENU,F_OK)!=0){
        fprintf(stderr,"inline: %s changed, restarting to rescan\n",portdir);
        playtime_close(a);
        execv("/proc/self/exe",g_argv);
        fprintf(stderr,"inline: re-exec failed: %s\n",strerror(errno));
    }
    /* MENU+VOL and the volume keys in the game went through the daemon */
    { FILE*f=fopen(TS_BRIGHTNESS,"r"); int v;
      if(f){ if(fscanf(f,"%d",&v)==1&&v>=20&&v<=255) a->set.brightness=v; fclose(f); remove(TS_BRIGHTNESS); } }
    { FILE*f=fopen(TS_VOLUME,"r"); int v;
      if(f){ if(fscanf(f,"%d",&v)==1&&v>=0&&v<=100) a->set.volume=v; fclose(f); } }
    /* The emulator owned the framebuffer; take it back and redraw. The
     * background and the selected game are kept, so no ui_init(). */
    if(disp_init(a)) fprintf(stderr,"inline: display re-init failed\n");
    sfx_init(a);
    playtime_close(a);
    /* history_push may have added the 最近 slot or reordered it */
    if(a->recent_mode){ int gi=a->list&&a->nlist>0?a->list[a->list_pos]:-1; build_list(a);
        for(int k=0;k<a->nlist;k++) if(a->list[k]==gi){ a->list_pos=k; break; } list_sync(a); }
    a->rail_anim.active=0; a->rail_anim.from=a->rail_anim.to=rail_target(a);
    a->dirty=1;
    /* MENU+SELECT in the game: the daemon saved the state and quit it */
    if(access(TS_QUICKMENU,F_OK)==0){ remove(TS_QUICKMENU); ui_quickmenu(a); }
    /* POWER was held in the game: the daemon saved and quit it for us */
    if(access(TS_POWERMENU,F_OK)==0){ remove(TS_POWERMENU); ui_power_menu(a); }
}
static void launch_prepared(App*a,const char*rompath,System*s,int gi);
void ui_launch_game(App*a,int gi){
    if(gi<0||gi>=a->ngames){ a->confirm_skip=0; ui_show_toast(a,"没有可启动的游戏"); return; }
    if(launch_confirm_ask(sysconf_get(SC_CONFIRM_LAUNCH), a->confirm_skip)){
        a->confirm_kind=1; a->confirm_gi=gi; a->confirm_rom[0]=0;
        open_confirm(a,7,a->screen); return;
    }
    a->confirm_skip=0;
    Game*g=&a->games[gi];
    System*s=(g->sys<(uint32_t)a->nsys)?&a->systems[g->sys]:NULL;
    launch_prepared(a,g->rom,s,gi);
}
void ui_launch_path(App*a,const char*path){
    if(!path||!path[0]){ a->confirm_skip=0; ui_show_toast(a,"没有可启动的游戏"); return; }
    if(launch_confirm_ask(sysconf_get(SC_CONFIRM_LAUNCH), a->confirm_skip)){
        size_t n=strlen(path);
        if(n>=sizeof(a->confirm_rom)) n=sizeof(a->confirm_rom)-1;
        memcpy(a->confirm_rom,path,n); a->confirm_rom[n]=0;
        a->confirm_kind=2; a->confirm_gi=-1;
        open_confirm(a,7,a->screen); return;
    }
    /* Leave confirm_skip set. A library ROM is handed to ui_launch_game,
     * which asks again if the skip was cleared here. That second question
     * also stopped boot_last from opening the last game. */
    int gi=game_find_rom(a,path);
    if(gi>=0){ ui_launch_game(a,gi); return; }
    a->confirm_skip=0;
    if(!rom_name_ok(path)){ ui_show_toast(a,"不是游戏文件"); return; }
    char id[32];
    const char *roots[4]; int nr=browse_roots(roots,4);
    if(browse_system_id(roots,nr,path,id,sizeof(id))!=0){
        ui_show_toast(a,"该机种暂不支持启动"); return;
    }
    System *s=NULL;
    for(int i=0;i<a->nsys;i++) if(!strcasecmp(a->systems[i].id,id)){ s=&a->systems[i]; break; }
    if(!s){ ui_show_toast(a,"该机种暂不支持启动"); return; }
    launch_prepared(a,path,s,-1);
}
static void launch_prepared(App*a,const char*rompath,System*s,int gi){
    a->qm_game=gi;
    char rom[600],core[200],cmd[1024];
    shell_quote(rompath,rom,sizeof(rom)); shell_quote(s&&s->core[0]?s->core:"",core,sizeof(core));
    int lt=s?s->ltype:0;
    /* Ports (PortMaster and friends) are bash scripts, not ROMs: they never go
     * through the emulator template. An old games.bin may still say 3. */
    int port=lt==7||(s&&!strcmp(s->id,"PORTS"));
    /* TSUCHI_LAUNCH lets another firmware (BaseOS, a NextUI card, ...) supply
     * its own emulator command line, e.g. "/opt/retroarch -L %CORE% %ROM%". */
    const char *tpl=port?NULL:getenv("TSUCHI_LAUNCH");
    int vendor=access("/mnt/mod/ctrl/RA_launch.sh",X_OK)==0;
    if(!tpl && !vendor && lt==0){
        /* No emulator hand-off on this firmware (e.g. BaseOS without a
         * TSUCHI_LAUNCH template): stay in the UI instead of exiting into a
         * black screen with no way back. */
        ui_show_toast(a,"没有模拟器启动脚本，请配置 TSUCHI_LAUNCH");
        return;
    }
    if(port){
        /* Run from the script's folder. Ports do ship their own libs, but the
         * ones that hand off to the vendor RetroArch (/mnt/vendor/deep/retro/
         * retroarch) need the 32-bit runtime libraries as well -- with an
         * empty LD_LIBRARY_PATH RetroArch dies with "liblzma.so.5: cannot
         * open shared object file" before the port ever draws. Prepend the
         * stock lib dirs and let the port's own script add to them. */
        snprintf(cmd,sizeof(cmd),
            "export LD_LIBRARY_PATH=\"/mnt/system/stock/lib32:/mnt/system/stock/libarmhf:${LD_LIBRARY_PATH:-}\"\n"
            "cd \"$(dirname %s)\" 2>/dev/null\n/bin/bash %s",rom,rom);
    }
    else if(tpl&&*tpl){ subst_cmd(tpl,rom,core,s?s->id:"",cmd,sizeof(cmd)); }
    else if(lt==1) snprintf(cmd,sizeof(cmd),"/mnt/vendor/ctrl/setNDS.sh run %s",rom);
    else if(lt==2) snprintf(cmd,sizeof(cmd),"/mnt/vendor/deep/ppsspp/PPSSPPSDL %s",rom);
    else if(lt==3) snprintf(cmd,sizeof(cmd),"/bin/bash %s",rom);
    else if(lt==6) snprintf(cmd,sizeof(cmd),"/mnt/vendor/bin/portsCtrl.dge %s",rom);
    else {
        if(!s||!s->core[0]){ ui_show_toast(a,"该机种暂不支持启动"); return; }
        snprintf(cmd,sizeof(cmd),"/mnt/mod/ctrl/RA_launch.sh %s %s",core,rom);
    }
    FILE*f=fopen("/tmp/.next.tmp","w"); if(!f){ ui_show_toast(a,"无法写入启动脚本"); return; }
    fprintf(f,"#!/bin/sh\nexport LD_LIBRARY_PATH=/usr/lib32:/usr/lib:/mnt/vendor/lib\n%s\nsync\n",cmd);
    fclose(f); chmod("/tmp/.next.tmp",0755);
    if(rename("/tmp/.next.tmp","/tmp/.next")){ ui_show_toast(a,"无法写入启动脚本"); return; }
    history_push(a,gi);         /* only once the game is really handed off */
    settings_save(a); fav_save(a);
    if(getenv("TSUCHI_NO_EXIT")){ ui_show_toast(a,"已生成 /tmp/.next"); return; }
    if(getenv("TSUCHI_INLINE_LAUNCH")){
        char pdir[600]; path_dirname(rompath,pdir,sizeof(pdir));
        run_inline(a,port,strchr(rompath,'/')?pdir:NULL); return;
    }
    disp_shutdown(a);
    exit(0);
}
void ui_launch(App*a){
    if(!a->list||a->nlist<=0){ ui_show_toast(a,"没有可启动的游戏"); return; }
    ui_launch_game(a,a->list[a->list_pos]);
}
void ui_key(App*a,int key,int down){
    if(a->input_swallow){ if(down==1) a->input_swallow=2; return; }
    if(down==1){
        if(key==K_A) sfx(a,"confirm");
        else if(key==K_B) sfx(a,"back");
        else if(key==K_UP||key==K_DOWN||key==K_LEFT||key==K_RIGHT||key==K_L||key==K_R||key==K_L2||key==K_R2) sfx(a,"nav");
    }
    if(down==0){
        if(a->held_key==key)a->held_key=0;
        return;
    }
    if(key==K_VOLUP||key==K_VOLDOWN){ if(down==1){ a->set.volume+=key==K_VOLUP?5:-5; if(a->set.volume<0)a->set.volume=0; if(a->set.volume>100)a->set.volume=100; set_volume(a); ui_show_toast(a,tr("音量 %d%%"),a->set.volume); settings_save(a); } return; }
    if(a->screen==SCR_APPS){
        int sel=a->apps_sel;
        if(key==K_LEFT&&sel<12&&sel%4>0)sel--;
        else if(key==K_RIGHT&&sel<12&&sel%4<3)sel++;
        else if(key==K_UP){ if(sel==12)sel=8; else if(sel>=4)sel-=4; }
        else if(key==K_DOWN){ if(sel<8)sel+=4; else if(sel<12)sel=12; }
        if(sel!=a->apps_sel){ a->apps_sel=sel; a->apps_anim=now_sec(); a->dirty=1; }
        if(key==K_A){
            if(a->apps_sel==12){ a->ai_page=0; a->screen=SCR_AI; a->dirty=1; return; }
            int act=APP_TILES[a->apps_sel].action;
            if(act==0){ a->screen=SCR_HOME; }
            else if(act==1){ a->screen=SCR_SYSTEMS; a->grid_sel=a->sys_index; a->grid_page=a->grid_sel/30; }
            else if(act==2){ a->screen=SCR_SEARCH; a->search_len=0; a->search_query[0]=0; a->nresults=0; a->search_focus=0; a->search_key=0; }
            else if(act==3){
                /* This used to force the favourite-only filter on, permanently,
                 * so every system showed "暂无游戏". Toggle it and say so. */
                if(a->set.fav_filter){ a->set.fav_filter=0; build_list(a); a->list_pos=0; settings_save(a); ui_show_toast(a,"显示全部游戏"); }
                else if(a->fav_count>0){ a->set.fav_filter=1; build_list(a); a->list_pos=0; settings_save(a); ui_show_toast(a,tr("只显示收藏 · %d 款"),a->fav_count); }
                else ui_show_toast(a,"还没有收藏，游戏页按 X → 收藏");
                a->screen=SCR_HOME;
            }
            else if(act==4){ a->screen=SCR_SETTINGS; a->settings_row=0; }
            else if(act==5){ read_bt(a); a->screen=SCR_SYSTEM; a->system_sel=0; }
            else if(act==6){ ui_switcher(a); }
            else if(act==7){ ui_saveshare(a); }
            else if(act==8){ app_shot(a); }
            else if(act==9){
                if(a->list&&a->nlist>0) ui_game_options(a);
                else ui_show_toast(a,"没有选中的游戏");
            }
            else if(act==12){ apps_scan(a); a->app_sel=0; a->screen=SCR_INSTALLED; }
            else if(act==11){ ui_power_menu(a); }
            a->dirty=1;
        }
        else if(key==K_B){ a->screen=SCR_HOME; a->dirty=1; }
        else if(key==K_START||key==K_MODE){ a->screen=SCR_SETTINGS; a->settings_row=0; a->dirty=1; }
        else if(key==K_Y){ a->screen=SCR_SEARCH; a->search_len=0; a->search_query[0]=0; a->nresults=0; a->search_focus=0; a->search_key=0; a->dirty=1; }
        return;
    }
    if(a->screen==SCR_SEARCH){
        if(a->search_focus==0){
            /* Arrow moves have to mark the screen dirty, otherwise the
             * keyboard highlight changes in memory but never repaints. */
            if(key==K_LEFT&&a->search_key%10>0){ a->search_key--; a->dirty=1; }
            else if(key==K_RIGHT&&a->search_key%10<9){ a->search_key++; a->dirty=1; }
            else if(key==K_UP){ if(a->search_key<10){ if(a->nresults>0){ a->search_focus=1; a->search_sel=0; } } else { a->search_key-=10; a->dirty=1; } }
            else if(key==K_DOWN&&a->search_key<30){ a->search_key+=10; a->dirty=1; }
            else if(key==K_A){
                const char*k=SKEYS[a->search_key];
                if(!strcmp(k,"DEL")){ if(a->search_len>0)a->search_len--; }
                else if(!strcmp(k,"SP")){ if(a->search_len<28){ a->search_query[a->search_len++]=' '; } }
                else if(a->search_len<28){ a->search_query[a->search_len++]=k[0]; }
                a->search_query[a->search_len]=0; search_update(a); a->dirty=1;
            }
            else if(key==K_X){ if(a->search_len>0)a->search_len--; a->search_query[a->search_len]=0; search_update(a); a->dirty=1; }
            else if(key==K_Y){ a->search_len=0; a->search_query[0]=0; a->nresults=0; a->dirty=1; }
            else if(key==K_B){ a->screen=SCR_APPS; a->dirty=1; }
            else if(key==K_START||key==K_MODE){ if(a->nresults>0){ a->search_focus=1; a->search_sel=0; } a->dirty=1; }
        } else {
            if(key==K_UP){ if(a->search_sel>0)a->search_sel--; a->dirty=1; }
            else if(key==K_DOWN){ if(a->search_sel+1<a->nresults)a->search_sel++; else a->search_focus=0; a->dirty=1; }
            else if(key==K_A){ if(a->nresults>0)ui_launch_game(a,a->search_results[a->search_sel]); }
            else if(key==K_B){ a->search_focus=0; a->dirty=1; }
            else if(key==K_X){ if(a->search_len>0)a->search_len--; a->search_query[a->search_len]=0; search_update(a); a->search_focus=0; a->dirty=1; }
            else if(key==K_Y){ a->search_len=0; a->search_query[0]=0; a->nresults=0; a->search_focus=0; a->dirty=1; }
            else if(key==K_START||key==K_MODE){ a->search_focus=0; a->dirty=1; }
        }
        return;
    }
    if(a->screen==SCR_SYSTEM){
        if(key==K_UP){ a->system_sel=(a->system_sel+9)%10; a->dirty=1; }
        else if(key==K_DOWN){ a->system_sel=(a->system_sel+1)%10; a->dirty=1; }
        else if(key==K_LEFT||key==K_RIGHT){
            int d=(key==K_RIGHT)?1:-1;
            if(a->system_sel==2){ int v=a->set.brightness+d*10; if(v<20)v=20; if(v>255)v=255; disp_brightness(a,v); a->dirty=1; }
            else if(a->system_sel==3){ a->set.volume+=d*5; if(a->set.volume<0)a->set.volume=0; if(a->set.volume>100)a->set.volume=100; set_volume(a); a->dirty=1; }
        }
        else if(key==K_A){
            int s=a->system_sel;
            if(s==0){ a->screen=SCR_NET; ui_net_scan(a); }
            else if(s==1){ a->screen=SCR_BT; a->bt_sel=0; bt_open(a); }
            else if(s==2){ a->screen=SCR_SETTINGS; a->settings_row=set_row_of(ST_BRIGHT); }
            else if(s==3){ a->screen=SCR_SETTINGS; a->settings_row=set_row_of(ST_VOLUME); }
            else if(s==4){ system("/mnt/vendor/ctrl/ntpd.sh >/dev/null 2>&1"); ui_show_toast(a,"已请求同步时间"); }
            else if(s==5||s==6){ a->screen=SCR_INFO; }
            else if(s==7){ a->screen=SCR_SSH; a->ssh_sel=0; ui_ssh_refresh(a); }
            else if(s==8){ a->confirm_action=2; a->confirm_sel=0; a->confirm_back=SCR_SYSTEM; a->screen=SCR_CONFIRM; }
            else if(s==9){ a->confirm_action=3; a->confirm_sel=0; a->confirm_back=SCR_SYSTEM; a->screen=SCR_CONFIRM; }
            a->dirty=1;
        }
        else if(key==K_B){ a->screen=SCR_APPS; a->dirty=1; }
        return;
    }
    if(a->screen==SCR_WIFIPASS){
        if(key==K_LEFT&&a->wifi_pass_key%10>0)a->wifi_pass_key--;
        else if(key==K_RIGHT&&a->wifi_pass_key%10<9)a->wifi_pass_key++;
        else if(key==K_UP&&a->wifi_pass_key>=10)a->wifi_pass_key-=10;
        else if(key==K_DOWN&&a->wifi_pass_key<30)a->wifi_pass_key+=10;
        else if(key==K_A){
            const char *k=PASS_KEYS[a->wifi_pass_sym][a->wifi_pass_key];
            if(!strcmp(k,"DEL")){ if(a->wifi_pass_len>0){ a->wifi_pass_len--; a->wifi_pass[a->wifi_pass_len]=0; } }
            else if(!strcmp(k,"SP")){ if(a->wifi_pass_len<63){ a->wifi_pass[a->wifi_pass_len++]=' '; a->wifi_pass[a->wifi_pass_len]=0; } }
            else if(!strcmp(k,"abc")) a->wifi_pass_sym=0;
            else if(a->wifi_pass_len<63){
                char ch=k[0];
                if(!a->wifi_pass_sym&&a->wifi_pass_shift&&ch>='a'&&ch<='z')ch=(char)(ch-32);
                a->wifi_pass[a->wifi_pass_len++]=ch; a->wifi_pass[a->wifi_pass_len]=0;
            }
        }
        else if(key==K_X){ if(a->wifi_pass_len>0){ a->wifi_pass_len--; a->wifi_pass[a->wifi_pass_len]=0; } }
        else if(key==K_L){ a->wifi_pass_shift=!a->wifi_pass_shift; }
        else if(key==K_R){ a->wifi_pass_sym=!a->wifi_pass_sym; a->wifi_pass_key=0; }
        else if(key==K_B){
            a->screen=(a->pass_kind==1)?SCR_SSH:(a->pass_kind==2)?SCR_COLLPICK:(a->pass_kind==3)?SCR_BT:(a->pass_kind==4||a->pass_kind==5)?SCR_CHEEVOS:(a->pass_kind==6||a->pass_kind==7)?SCR_NETPLAY:SCR_NET;
        }
        else if(key==K_START||key==K_MODE){
            if(a->pass_kind==1) ui_ssh_connect_pass(a);
            else if(a->pass_kind==3) ui_bt_connect_pin(a);
            else if(a->pass_kind==4||a->pass_kind==5) ui_cheevos_apply_osk(a);
            else if(a->pass_kind==6||a->pass_kind==7) ui_netplay_apply_osk(a);
            else net_connect_pass(a);
        }
        a->dirty=1;
        return;
    }
    if(a->screen==SCR_NET){
        if(key==K_UP&&a->net_sel>0){ a->net_sel--; a->dirty=1; }
        else if(key==K_DOWN&&a->net_sel+1<a->net_count){ a->net_sel++; a->dirty=1; }
        else if(key==K_A) ui_net_connect(a);
        else if(key==K_Y){ a->screen=SCR_NET; ui_net_scan(a); a->dirty=1; }
        else if(key==K_B){ a->screen=a->setup_return?SCR_SETUP:SCR_SYSTEM; a->setup_return=0; a->dirty=1; }
        return;
    }
    if(a->screen==SCR_BT){
        if(key==K_UP&&a->bt_sel>0){ a->bt_sel--; a->dirty=1; }
        else if(key==K_DOWN&&a->bt_sel+1<a->bt_count){ a->bt_sel++; a->dirty=1; }
        else if(key==K_A){ if(bt_connect(a)!=0) ui_show_toast(a,"请稍候…"); }
        else if(key==K_X){ if(bt_disconnect(a)!=0) ui_show_toast(a,"请稍候…"); }
        else if(key==K_Y){ if(bt_scan(a)!=0) ui_show_toast(a,"请稍候…"); }
        else if(key==K_START||key==K_MODE){ if(bt_toggle(a)!=0) ui_show_toast(a,"请稍候…"); }
        else if(key==K_SELECT){ a->pass_kind=3; a->wifi_pass_len=0; a->wifi_pass[0]=0; a->screen=SCR_WIFIPASS; }
        else if(key==K_B){ a->screen=SCR_SYSTEM; a->dirty=1; }
        a->dirty=1;
        return;
    }
    if(a->screen==SCR_BOOKS){
        if(key==K_UP&&a->book_sel>0){ a->book_sel--; a->dirty=1; }
        else if(key==K_DOWN&&a->book_sel+1<a->nbooks){ a->book_sel++; a->dirty=1; }
        else if(key==K_A) ui_book_open(a);
        else if(key==K_B){ a->screen=SCR_APPS; a->dirty=1; }
        return;
    }
    if(a->screen==SCR_READER){
        if(key==K_UP||key==K_LEFT){ if(a->book_page>0){ a->book_page--; a->dirty=1; } }
        else if(key==K_DOWN||key==K_RIGHT||key==K_A){ if(a->book_page+1<a->book_pages){ a->book_page++; a->dirty=1; } }
        else if(key==K_B){ a->screen=SCR_BOOKS; a->dirty=1; }
        return;
    }
    if(a->screen==SCR_STORE){
        if(key==K_B||key==K_A){ a->screen=SCR_APPS; a->dirty=1; }
        return;
    }
    if(a->screen==SCR_INSTALLED){
        int n=a->app_count;
        if(key==K_UP&&a->app_sel>0){ a->app_sel--; a->dirty=1; }
        else if(key==K_DOWN&&a->app_sel+1<n){ a->app_sel++; a->dirty=1; }
        else if(key==K_A) app_run(a,a->app_sel);
        else if(key==K_B){ a->screen=SCR_APPS; a->dirty=1; }
        return;
    }
    if(a->screen==SCR_SSH){
        if(key==K_UP&&a->ssh_sel>0){ a->ssh_sel--; a->dirty=1; }
        else if(key==K_DOWN&&a->ssh_sel<2){ a->ssh_sel++; a->dirty=1; }
        else if(key==K_A){ ui_ssh_toggle(a); }
        else if(key==K_X){ a->pass_kind=1; a->wifi_target[0]=0; a->wifi_pass_len=0; a->wifi_pass[0]=0;
                           a->wifi_pass_key=0; a->wifi_pass_shift=0; a->wifi_pass_sym=0; a->screen=SCR_WIFIPASS; a->dirty=1; }
        else if(key==K_B){ a->screen=SCR_SYSTEM; a->dirty=1; }
        a->dirty=1;
        return;
    }
    if(a->screen==SCR_INFO){
        if(key==K_Y){ bios_open(a, SCR_INFO); return; }
        if(key==K_B||key==K_A){ a->screen=SCR_SYSTEM; a->dirty=1; }
        return;
    }
    if(a->screen==SCR_CONFIRM){
        if(key==K_LEFT||key==K_RIGHT)a->confirm_sel=!a->confirm_sel;
        else if(key==K_A){ if(a->confirm_sel==0){ a->screen=a->confirm_back; a->dirty=1; } else {
            if(a->confirm_action==1){ FILE*f=fopen("/mnt/sdcard/tsuchi/stock","w"); if(f)fclose(f); settings_save(a); disp_shutdown(a); sync(); system("reboot"); }
            else if(a->confirm_action==2){ disp_shutdown(a); sync(); system("reboot"); }
            else if(a->confirm_action==3){ disp_shutdown(a); sync(); system("poweroff"); }
            else if(a->confirm_action==4){ factory_reset(a); disp_shutdown(a); sync(); system("reboot"); }
            else if(a->confirm_action==5){ FILE*f=fopen("/data/usb-storage-once","w"); if(f)fclose(f); settings_save(a); disp_shutdown(a); sync(); system("reboot"); }
            else if(a->confirm_action==6){ ui_history_clear(a); a->screen=a->confirm_back; a->dirty=1; }
            else if(a->confirm_action==9){
                if(ui_savemgr_delete_confirmed(a)==0) ui_show_toast(a,"%s",tr("已删除存档"));
                else ui_show_toast(a,"%s",tr("删除失败"));
            }
            else if(a->confirm_action==8){
                char lines[8][TASK_LINE]; int nl=0;
                task_run("restore",a->config,lines,8,&nl);
                task_nlog=nl<8?nl:8;
                for(int i=0;i<task_nlog;i++) snprintf(task_log[i],TASK_LINE,"%s",lines[i]);
                a->screen=SCR_TASKS; a->dirty=1;
            }
            else if(a->confirm_action==7){
                a->confirm_skip=1;
                if(a->confirm_kind==1) ui_launch_game(a,a->confirm_gi);
                else if(a->confirm_kind==2) ui_launch_path(a,a->confirm_rom);
                else { a->confirm_skip=0; a->screen=a->confirm_back; a->dirty=1; }
            }
        } }
        else if(key==K_B){ a->screen=a->confirm_back; a->dirty=1; }
        return;
    }
    if(a->screen==SCR_SETTINGS){ settings_key(a,key); return; }
    if(a->screen==SCR_KEYMAP){ keymap_key(a,key); return; }
    if(a->screen==SCR_HOTKEYS){ hotkeys_key(a,key); return; }
    if(a->screen==SCR_TIME){ time_key(a,key); return; }
    if(a->screen==SCR_POWER){ power_key(a,key); return; }
    if(a->screen==SCR_GAMEOPTS){ gameopts_key(a,key); return; }
    if(a->screen==SCR_COLLPICK){ collpick_key(a,key); return; }
    if(a->screen==SCR_AI){ ui_ai_key(a,key); return; }
    if(a->screen==SCR_SETUP){ ui_setup_key(a,key); return; }
    if(a->screen==SCR_SWITCHER){ sw_key(a,key); return; }
    if(a->screen==SCR_GAMEINFO){ info_key(a,key); return; }
    if(a->screen==SCR_THEMES){ themes_key(a,key); return; }
    if(a->screen==SCR_SCRAPE){ scrape_key(a,key); return; }
    if(a->screen==SCR_QUICKMENU){ qm_key(a,key); return; }
    if(a->screen==SCR_SAVESHARE){ share_key(a,key); return; }
    if(a->screen==SCR_TASKS){ tasks_key(a,key); return; }
    if(a->screen==SCR_BROWSE){ browse_key(a,key); return; }
    if(a->screen==SCR_PM){ if(key==K_B){ if(a->app_count<=0) apps_scan(a); a->screen=SCR_INSTALLED; a->dirty=1; } return; }
    if(a->screen==SCR_BIOS){
        if(key==K_B){
            if(bios_back==SCR_INSTALLED && a->app_count<=0) apps_scan(a);
            a->screen=bios_back>0?bios_back:SCR_INSTALLED;
            a->dirty=1;
        }
        return;
    }
    if(a->screen==SCR_ADDED){ added_key(a,key); return; }
    if(a->screen==SCR_SHOTS){ shots_key(a,key); return; }
    if(a->screen==SCR_HIDDEN){ hidden_key(a,key); return; }
    if(a->screen==SCR_LIBRARY){ library_key(a,key); return; }
    if(a->screen==SCR_CHEEVOS){ ui_cheevos_key(a,key); return; }
    if(a->screen==SCR_CHEATS){
        ui_cheats_key(a,key);
        if(a->screen==SCR_GAMEOPTS && a->games && a->opt_game>=0 && a->opt_game<a->ngames)
            opt_tuning_load(a,a->games[a->opt_game].rom);
        return;
    }
    if(a->screen==SCR_NETPLAY){ ui_netplay_key(a,key); return; }
    if(a->screen==SCR_SAVEMGR){
        ui_savemgr_key(a,key);
        if(a->screen==SCR_GAMEOPTS && a->games && a->opt_game>=0 && a->opt_game<a->ngames)
            opt_slot_scan(a);
        return;
    }
    if(a->screen==SCR_PLAYLIST){ ui_m3u_key(a,key); return; }
    if(a->screen==SCR_PICK){ ui_pick_key(a,key); return; }
    if(a->screen==SCR_CORES){ ui_cores_key(a,key); return; }
    if(a->screen==SCR_SYSTEMS){
        int old=a->grid_sel;
        if(key==K_LEFT)a->grid_sel--; else if(key==K_RIGHT)a->grid_sel++;
        else if(key==K_UP)a->grid_sel-=6; else if(key==K_DOWN)a->grid_sel+=6;
        else if(key==K_L)a->grid_page--; else if(key==K_R)a->grid_page++;
        else if(key==K_A){ ui_select_system(a,a->grid_sel); a->screen=SCR_HOME; a->dirty=1; return; }
        else if(key==K_B){ a->screen=SCR_APPS; a->dirty=1; return; }
        if(a->grid_sel<0)a->grid_sel=0; if(a->grid_sel>=a->nsys)a->grid_sel=a->nsys-1;
        int pages=(a->nsys+29)/30; if(pages<1)pages=1; if(a->grid_page<0)a->grid_page=0; if(a->grid_page>=pages)a->grid_page=pages-1;
        a->grid_page=a->grid_sel/30;
        if(old!=a->grid_sel)a->dirty=1;
        return;
    }
    /* home */
    if(key==K_UP){ if(down==1){ a->held_key=key; a->repeat_at=(uint64_t)(now_sec()*1000)+350; } ui_move(a,-1); }
    else if(key==K_DOWN){ if(down==1){ a->held_key=key; a->repeat_at=(uint64_t)(now_sec()*1000)+350; } ui_move(a,1); }
    else if(key==K_LEFT){ if(down==1){ a->held_key=key; a->repeat_at=(uint64_t)(now_sec()*1000)+350; } ui_move(a,-LIST_ROWS); }
    else if(key==K_RIGHT){ if(down==1){ a->held_key=key; a->repeat_at=(uint64_t)(now_sec()*1000)+350; } ui_move(a,LIST_ROWS); }
    else if(key==K_A){ if(down==1)ui_launch(a); }
    else if(key==K_B){ if(down==1){ a->screen=SCR_APPS; a->dirty=1; } }
    else if(key==K_X){ if(down==1)ui_game_options(a); }
    else if(key==K_Y){ if(down==1){ a->screen=SCR_SEARCH; a->search_len=0; a->search_query[0]=0; a->nresults=0; a->search_focus=0; a->search_key=0; a->dirty=1; } }
    else if(key==K_L){ if(down==1)ui_rail_step(a,-1); }
    else if(key==K_R){ if(down==1)ui_rail_step(a,1); }
    else if(key==K_L2){ if(down==1){ a->held_key=key; a->repeat_at=(uint64_t)(now_sec()*1000)+350; } ui_letter_jump(a,-1); }
    else if(key==K_R2){ if(down==1){ a->held_key=key; a->repeat_at=(uint64_t)(now_sec()*1000)+350; } ui_letter_jump(a,1); }
    else if(key==K_START||key==K_MODE){ if(down==1){ a->screen=SCR_SETTINGS; a->settings_row=0; a->dirty=1; } }
    else if(key==K_SELECT){ if(down==1) ui_random(a); }
    else if(key==K_ESC){ if(down==1){ a->screen=SCR_SETTINGS; a->settings_row=0; a->dirty=1; } }
}
int ui_animating(App*a){ return a->row_anim.active||a->rail_anim.active||a->hl_anim.active||a->fade_active; }
void ui_show_toast(App*a,const char*fmt,...){
    va_list ap; va_start(ap,fmt); vsnprintf(a->toast,sizeof(a->toast),tr(fmt),ap); va_end(ap);
    a->toast_start=now_sec(); a->toast_until=a->toast_start+1.6; a->dirty=1;
}
void ui_tick(App*a){
    double now=now_sec(); uint64_t ms=now_ms();
    if(a->row_anim.active){ if(now>=a->row_anim.start+a->row_anim.dur)a->row_anim.active=0; a->dirty=1; }
    if(a->rail_anim.active){ if(now>=a->rail_anim.start+a->rail_anim.dur)a->rail_anim.active=0; a->dirty=1; }
    if(a->hl_anim.active){ if(now>=a->hl_anim.start+a->hl_anim.dur)a->hl_anim.active=0; a->dirty=1; }
    if(a->fade_active){ if(now>=a->screen_fade+0.16){ a->fade_active=0; } a->dirty=1; }
    time_t tt=time(NULL); struct tm tm; localtime_r(&tt,&tm); int cm=tm.tm_hour*60+tm.tm_min;
    if(cm!=a->clock_min){ a->clock_min=cm; a->dirty=1; }
    { static uint64_t last_state=0; if(ms-last_state>1000){ last_state=ms; ui_state_write(a); } }
    if(ms-a->last_stat>10000){
        a->last_stat=ms;
        int ob=a->battery,ow=a->wifi;
        char old_ssid[64]; snprintf(old_ssid,sizeof(old_ssid),"%s",a->wifi_ssid);
        read_stats(a); wifi_read_ssid(a);
        if(a->screen==SCR_BT) bt_refresh(a);
        if(a->screen==SCR_SSH) ui_ssh_refresh(a);
        if(ob!=a->battery||ow!=a->wifi||strcmp(old_ssid,a->wifi_ssid))a->dirty=1;
    }
    if(a->toast[0]&&now>=a->toast_until){ a->toast[0]=0; a->dirty=1; }
    if(a->toast[0]&&(now<a->toast_start+0.13||now>a->toast_until-0.18)) a->dirty=1;
    if(!motion_off&&now-a->apps_anim<0.15) a->dirty=1;
    if(a->held_key&&ms>=a->repeat_at){ ui_key(a,a->held_key,2); a->repeat_at=ms+85; }
    if(a->screen==SCR_HOME&&!a->row_anim.active&&!a->rail_anim.active&&a->nlist>0){
        for(int d=1;d<=2;d++){ int i=a->list_pos+d; if(i<a->nlist){ int gi=a->list[i]; int found=0; for(int k=0;k<MAX_CARDS;k++) if(a->cards[k].used&&a->cards[k].game==gi){found=1;break;} if(!found){ card_get(a,gi); a->dirty=1; break; } } }
        for(int d=1;d<=2;d++){ int i=a->list_pos-d; if(i>=0){ int gi=a->list[i]; int found=0; for(int k=0;k<MAX_CARDS;k++) if(a->cards[k].used&&a->cards[k].game==gi){found=1;break;} if(!found){ card_get(a,gi); a->dirty=1; break; } } }
    }
}

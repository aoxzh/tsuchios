/* Save-state manager (SCR_SAVEMGR).
 * Lists RetroArch slots for the selected game with thumbnail, size and time.
 * A launches from that slot, X deletes after confirm, Y copies onto slot 0. */
#include "tsuchi.h"
#include "ui_internal.h"
#include "util.h"
#include "stb_image.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static SaveSlot sm_slots[16];
static int sm_n, sm_sel, sm_back, sm_pending;
static px_t *sm_thumb;
static int sm_tw, sm_th;
static char sm_thumb_path[720];

static void thumb_clear(void){
    free(sm_thumb); sm_thumb=NULL; sm_tw=sm_th=0; sm_thumb_path[0]=0;
}
static void thumb_load(App *a){
    thumb_clear();
    if(sm_sel<0||sm_sel>=sm_n||a->opt_game<0||a->opt_game>=a->ngames) return;
    char stem[160], path[700];
    path_stem(a->games[a->opt_game].rom, stem, sizeof(stem));
    if(save_slot_path(saves_dir(), stem, sm_slots[sm_sel].slot, path, (int)sizeof(path))!=0) return;
    if(snprintf(sm_thumb_path, sizeof(sm_thumb_path), "%s.png", path) >= (int)sizeof(sm_thumb_path)){
        sm_thumb_path[0]=0; return;
    }
    if(access(sm_thumb_path, R_OK)!=0){ sm_thumb_path[0]=0; return; }
    int w=0,h=0,c=0;
    unsigned char *rgba=stbi_load(sm_thumb_path, &w, &h, &c, 3);
    if(!rgba||w<1||h<1){ if(rgba) stbi_image_free(rgba); sm_thumb_path[0]=0; return; }
    const int box=220;
    int tw=box, th=box;
    if(w>h) th=box*h/w; else tw=box*w/h;
    if(tw<1) tw=1;
    if(th<1) th=1;
    sm_thumb=malloc((size_t)tw*th*sizeof(px_t));
    if(sm_thumb){
        sm_tw=tw; sm_th=th;
        for(int y=0;y<th;y++) for(int x=0;x<tw;x++){
            int sx=x*w/tw, sy=y*h/th;
            const unsigned char *q=rgba+((size_t)sy*w+sx)*3;
            sm_thumb[(size_t)y*tw+x]=rgb(q[0],q[1],q[2]);
        }
    }
    stbi_image_free(rgba);
}
static void reload(App *a){
    sm_n=0; sm_sel=0;
    if(a->games && a->opt_game>=0 && a->opt_game<a->ngames)
        sm_n=saves_for_rom(saves_dir(), a->games[a->opt_game].rom, sm_slots, 16);
    if(sm_n<0) sm_n=0;
    thumb_load(a);
}
void ui_savemgr_open(App *a, int back){
    if(back!=SCR_GAMEOPTS || a->opt_game<0 || a->opt_game>=a->ngames){
        if(a->list && a->nlist>0 && a->list_pos>=0 && a->list_pos<a->nlist)
            a->opt_game=a->list[a->list_pos];
    }
    sm_back=back;
    sm_pending=-1;
    reload(a);
    a->screen=SCR_SAVEMGR;
    a->dirty=1;
}
int ui_savemgr_delete_confirmed(App *a){
    if(sm_pending<0 || a->opt_game<0 || a->opt_game>=a->ngames) return -1;
    int rc=save_slot_delete(saves_dir(), a->games[a->opt_game].rom, sm_pending);
    sm_pending=-1;
    reload(a);
    a->screen=SCR_SAVEMGR;
    a->dirty=1;
    return rc;
}
void ui_draw_savemgr(App *a){
    Pal p=ui_pal(a);
    Canvas *c=&a->canvas;
    const char *title=(a->games && a->opt_game>=0 && a->opt_game<a->ngames)
        ? ui_disp_title(&a->games[a->opt_game]) : tr("存档管理");
    char sub[160];
    snprintf(sub, sizeof(sub), tr("%s · %d 个槽位"), title, sm_n);
    ui_page_header(a, p, tr("存档管理"), sub);
    if(sm_n<=0){
        fill_round(c, 40, 210, 640, 140, 16, rgb(30,31,38));
        stroke_round(c, 40, 210, 640, 140, 16, p.text, 30);
        draw_text_center(a, 360, 250, 20, p.text, tr("还没有即时存档"));
        draw_text_center(a, 360, 294, 14, p.dim, tr("游戏里保存后会显示在这里"));
        static const char *hk0[]={"B"};
        static const char *hl0[]={"返回"};
        ui_footer_hints(a, p, 664, hk0, hl0, 1);
        return;
    }
    const int vis=7;
    int top=sm_sel-3;
    if(top<0) top=0;
    if(top>sm_n-vis) top=sm_n-vis;
    if(top<0) top=0;
    for(int j=0;j<vis && top+j<sm_n;j++){
        int i=top+j, y=142+j*52, sel=(i==sm_sel);
        fill_round(c, 28, y, 400, 46, 12, rgb(30,31,38));
        if(sel) ui_sel_row(a, 28, y, 400, 46);
        else stroke_round(c, 28, y, 400, 46, 12, p.text, 22);
        char lab[48];
        if(sm_slots[i].slot==10) snprintf(lab,sizeof(lab),"%s", tr("自动存档"));
        else snprintf(lab,sizeof(lab), tr("槽 %d"), sm_slots[i].slot);
        draw_text(a, 48, y+12, 18, sel?p.text:p.dim, lab);
        char sz[32], meta[64];
        ui_fmt_bytes(sm_slots[i].bytes, sz, (int)sizeof(sz));
        snprintf(meta,sizeof(meta), "%s%s", sz, sm_slots[i].png?" · PNG":"");
        draw_text_right(a, 412, y+14, 14, p.dim, meta);
    }
    ui_scrollbar(a, 142, vis*52-6, vis, sm_n, sm_sel);
    fill_round(c, 444, 142, 248, 360, 14, rgb(26,27,34));
    stroke_round(c, 444, 142, 248, 360, 14, p.text, 30);
    if(sm_thumb){
        int x=444+(248-sm_tw)/2, y=158;
        blit_565_clip(c, x, y, sm_tw, sm_th, sm_thumb, sm_tw, sm_th, 8);
    } else {
        draw_text_center(a, 568, 240, 16, p.dim, tr("无缩略图"));
    }
    if(sm_sel>=0 && sm_sel<sm_n && a->games && a->opt_game>=0 && a->opt_game<a->ngames){
        char stem[160], path[700];
        path_stem(a->games[a->opt_game].rom, stem, sizeof(stem));
        if(save_slot_path(saves_dir(), stem, sm_slots[sm_sel].slot, path, (int)sizeof(path))==0){
            struct stat st;
            if(stat(path,&st)==0){
                struct tm tm; localtime_r(&st.st_mtime, &tm);
                char when[64];
                strftime(when, sizeof(when), "%Y-%m-%d %H:%M", &tm);
                draw_text_center(a, 568, 400, 14, p.dim, when);
            }
        }
    }
    static const char *hk[]={"A","X","Y","B"};
    static const char *hl[]={"从此档启动","删除","恢复到槽 0","返回"};
    ui_footer_hints(a, p, 664, hk, hl, 4);
}
void ui_savemgr_key(App *a, int key){
    if(key==K_B){
        thumb_clear();
        if(sm_back==SCR_INSTALLED) ui_return_installed(a);
        else { a->screen=sm_back>0?sm_back:SCR_APPS; a->dirty=1; }
        return;
    }
    if(sm_n<=0) return;
    if(key==K_UP){ sm_sel=(sm_sel+sm_n-1)%sm_n; thumb_load(a); }
    else if(key==K_DOWN){ sm_sel=(sm_sel+1)%sm_n; thumb_load(a); }
    else if(key==K_A){
        if(!a->games||a->opt_game<0||a->opt_game>=a->ngames) return;
        int slot=sm_slots[sm_sel].slot;
        char p[600], a2[600];
        snprintf(p,sizeof(p),"%s/entry-slot", a->config);
        snprintf(a2,sizeof(a2),"%s/entry-auto", a->config);
        if(slot==10){
            remove(p);
            FILE *f=fopen(a2,"w"); if(f){ fprintf(f,"1\n"); fclose(f); }
        } else {
            remove(a2);
            FILE *f=fopen(p,"w"); if(f){ fprintf(f,"%d\n", slot); fclose(f); }
        }
        thumb_clear();
        ui_launch_game(a, a->opt_game);
        return;
    } else if(key==K_X){
        if(!a->games||a->opt_game<0||a->opt_game>=a->ngames) return;
        sm_pending=sm_slots[sm_sel].slot;
        a->confirm_action=9;
        a->confirm_sel=0;
        a->confirm_back=SCR_SAVEMGR;
        a->screen=SCR_CONFIRM;
    } else if(key==K_Y){
        if(!a->games||a->opt_game<0||a->opt_game>=a->ngames) return;
        int from=sm_slots[sm_sel].slot;
        if(from==0){ ui_show_toast(a, "%s", tr("已经是槽 0")); }
        else if(save_slot_copy(saves_dir(), a->games[a->opt_game].rom, from, 0)==0){
            ui_show_toast(a, "%s", tr("已恢复到槽 0"));
            reload(a);
        } else ui_show_toast(a, "%s", tr("恢复失败"));
    }
    a->dirty=1;
}

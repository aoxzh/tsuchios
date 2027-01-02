/* Multi-disc playlist helper (SCR_PLAYLIST).
 * Lists disc sets that have no .m3u yet. A writes the playlist. */
#include "tsuchi.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define M3U_UI_MAX 32

static M3uGroup mu_items[M3U_UI_MAX];
static int mu_n, mu_sel, mu_trunc;

static void m3u_rescan(void){
    const char *roots[4];
    int nr=browse_roots(roots, 4);
    mu_n=m3u_scan(roots, nr, mu_items, M3U_UI_MAX, &mu_trunc);
    if(mu_n<0) mu_n=0;
    if(mu_sel>=mu_n) mu_sel=mu_n>0?mu_n-1:0;
    if(mu_sel<0) mu_sel=0;
}
void ui_m3u_open(App *a){
    mu_sel=0;
    m3u_rescan();
    a->screen=SCR_PLAYLIST;
    a->dirty=1;
}
void ui_draw_m3u(App *a){
    Pal p=ui_pal(a);
    Canvas *c=&a->canvas;
    char sub[80];
    snprintf(sub, sizeof(sub), tr("%d 组待生成"), mu_n);
    ui_page_header(a, p, tr("多碟列表"), sub);
    if(mu_n<=0){
        fill_round(c, 40, 210, 640, 140, 16, rgb(30,31,38));
        stroke_round(c, 40, 210, 640, 140, 16, p.text, 30);
        draw_text_center(a, 360, 250, 20, p.text, tr("没有需要合并的多碟游戏"));
        draw_text_center(a, 360, 294, 14, p.dim, tr("已有 .m3u 的碟片不会再列出来"));
        static const char *hk0[]={"B"};
        static const char *hl0[]={"返回"};
        ui_footer_hints(a, p, 664, hk0, hl0, 1);
        return;
    }
    const int vis=7;
    int top=mu_sel-3;
    if(top<0) top=0;
    if(top>mu_n-vis) top=mu_n-vis;
    if(top<0) top=0;
    for(int j=0;j<vis && top+j<mu_n;j++){
        int i=top+j, y=142+j*68, sel=(i==mu_sel);
        fill_round(c, 32, y, 656, 60, 12, rgb(30,31,38));
        if(sel) ui_sel_row(a, 32, y, 656, 60);
        else stroke_round(c, 32, y, 656, 60, 12, p.text, 22);
        char tf[160];
        draw_text(a, 52, y+8, 18, sel?p.text:p.dim, ui_fit_text(a, 18, mu_items[i].stem, 500, tf, sizeof(tf)));
        char line[200];
        snprintf(line, sizeof(line), tr("%d 张碟 · %s"), mu_items[i].ndisc, path_basename(mu_items[i].folder));
        draw_text(a, 52, y+34, 13, p.dim, line);
    }
    ui_scrollbar(a, 142, vis*68-8, vis, mu_n, mu_sel);
    static const char *hk[]={"A","B"};
    static const char *hl[]={"生成 .m3u","返回"};
    ui_footer_hints(a, p, 664, hk, hl, 2);
}
void ui_m3u_key(App *a, int key){
    if(key==K_B){
        ui_return_installed(a);
        return;
    }
    if(mu_n<=0) return;
    if(key==K_UP) mu_sel=(mu_sel+mu_n-1)%mu_n;
    else if(key==K_DOWN) mu_sel=(mu_sel+1)%mu_n;
    else if(key==K_A){
        if(m3u_write(&mu_items[mu_sel])==0){
            if(a->config[0]){
                char cache[512];
                int kn=snprintf(cache, sizeof(cache), "%s/index.cache", a->config);
                if(kn>0 && kn<(int)sizeof(cache)) unlink(cache);
            }
            ui_show_toast(a, tr("已写入 %s.m3u"), mu_items[mu_sel].stem);
            m3u_rescan();
            a->dirty=1;
            return;
        }
        ui_show_toast(a, "%s", tr("写入失败或文件已存在"));
    }
    a->dirty=1;
}

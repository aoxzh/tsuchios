/* Per-game RetroArch .cht cheat toggle screen (SCR_CHEATS).
 * Reads and updates the same-stem <rom>.cht file atomically via src/cheats.c;
 * play.sh stages enabled cheat files into RetroArch's cheat_database_path. */
#include "tsuchi.h"
#include "ui_internal.h"

#include <stdio.h>
#include <string.h>

#define CHEAT_UI_MAX 64

static CheatEntry ch_items[CHEAT_UI_MAX];
static int ch_count, ch_sel, ch_has_file;
static char ch_path[640];

void ui_cheats_open(App *a){
    ch_count = 0;
    ch_sel = 0;
    ch_has_file = 0;
    ch_path[0] = 0;
    if(a->games && a->opt_game >= 0 && a->opt_game < a->ngames){
        if(cheat_path_for_rom(a->games[a->opt_game].rom, ch_path, (int)sizeof(ch_path)) == 0){
            int n = cheat_load(ch_path, ch_items, CHEAT_UI_MAX);
            if(n >= 0){
                ch_count = n;
                ch_has_file = 1;
            }
        }
    }
    a->screen = SCR_CHEATS;
    a->dirty = 1;
}

void ui_draw_cheats(App *a){
    Pal p = ui_pal(a);
    Canvas *c = &a->canvas;
    const char *gtitle = (a->games && a->opt_game >= 0 && a->opt_game < a->ngames)
        ? ui_disp_title(&a->games[a->opt_game]) : tr("金手指");
    int on = 0;
    for(int i = 0; i < ch_count; i++) if(ch_items[i].enabled) on++;
    char sub[192];
    if(ch_has_file)
        snprintf(sub, sizeof(sub), tr("%s · 已启用 %d / %d"), gtitle, on, ch_count);
    else
        snprintf(sub, sizeof(sub), "%s", gtitle);
    ui_page_header(a, p, tr("金手指"), sub);

    if(!ch_has_file || ch_count == 0){
        fill_round(c, 40, 210, 640, 140, 16, rgb(30, 31, 38));
        stroke_round(c, 40, 210, 640, 140, 16, p.text, 30);
        draw_text_center(a, 360, 250, 20, p.text, tr("未找到同名 .cht 金手指文件"));
        draw_text_center(a, 360, 294, 14, p.dim, tr("将 <游戏名>.cht 放到 ROM 同目录即可在此开关"));
        static const char *hk0[] = {"B"};
        static const char *hl0[] = {"返回"};
        ui_footer_hints(a, p, 664, hk0, hl0, 1);
        return;
    }

    const int vis = 8;
    int top = ch_sel - 3;
    if(top < 0) top = 0;
    if(top > ch_count - vis) top = ch_count - vis;
    if(top < 0) top = 0;
    px_t okc = rgb(78, 200, 128);

    for(int j = 0; j < vis && top + j < ch_count; j++){
        int i = top + j;
        int y = 148 + j * 58, sel = (i == ch_sel);
        int en = ch_items[i].enabled;
        fill_round(c, 32, y, 656, 50, 12, rgb(30, 31, 38));
        if(sel) ui_sel_row(a, 32, y, 656, 50);
        else stroke_round(c, 32, y, 656, 50, 12, en ? okc : p.text, en ? 70 : 22);

        int bx = 52, by = y + 14;
        fill_round(c, bx, by, 22, 22, 6, en ? okc : rgb(22, 23, 28));
        stroke_round(c, bx, by, 22, 22, 6, en ? okc : p.text, en ? 220 : 48);
        if(en) draw_text_center(a, bx + 11, by + 2, 16, rgb(18, 20, 22), "\xE2\x9C\x93");

        char df[120];
        const char *ds = ui_fit_text(a, 18, ch_items[i].desc, 430, df, sizeof(df));
        draw_text(a, bx + 34, y + 14, 18, sel ? p.text : (en ? p.text : p.dim), ds);

        if(ch_items[i].code[0]){
            char cf[48];
            const char *cs = ui_fit_text(a, 13, ch_items[i].code, 140, cf, sizeof(cf));
            draw_text_right(a, 668, y + 17, 13, p.dim, cs);
        }
    }
    ui_scrollbar(a, 148, vis * 58 - 8, vis, ch_count, ch_sel);

    static const char *hk[] = {"A", "X", "B"};
    static const char *hl[] = {"开关", "全部关闭", "返回"};
    ui_footer_hints(a, p, 664, hk, hl, 3);
}

void ui_cheats_key(App *a, int key){
    if(key == K_B){
        a->screen = SCR_GAMEOPTS;
        a->dirty = 1;
        return;
    }
    if(!ch_has_file || ch_count <= 0) return;
    if(key == K_UP) ch_sel = (ch_sel + ch_count - 1) % ch_count;
    else if(key == K_DOWN) ch_sel = (ch_sel + 1) % ch_count;
    else if(key == K_A){
        ch_items[ch_sel].enabled = !ch_items[ch_sel].enabled;
        if(cheat_save(ch_path, ch_items, ch_count) == 0)
            ui_show_toast(a, ch_items[ch_sel].enabled ? tr("已启用") : tr("已关闭"));
        else
            ui_show_toast(a, tr("保存失败"));
    } else if(key == K_X){
        int changed = 0;
        for(int i = 0; i < ch_count; i++) if(ch_items[i].enabled){ ch_items[i].enabled = 0; changed = 1; }
        if(changed && cheat_save(ch_path, ch_items, ch_count) == 0)
            ui_show_toast(a, tr("已全部关闭"));
    }
    a->dirty = 1;
}

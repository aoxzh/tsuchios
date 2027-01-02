/* Emulator runtime & cores overview screen (SCR_CORES).
 * Shows whether the 32-bit RetroArch runtime is installed on TF1 or TF2,
 * lists per-system core readiness, lets users create all standard Roms/Bios/
 * Saves folders with one press (X), or jump straight to BIOS check (Y). */
#include "tsuchi.h"
#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct {
    const char *sys;
    const char *label;
    const char *core;
} CoreRow;

static const CoreRow CORE_ROWS[] = {
    {"FC",        "FC / NES",            "fceumm"},
    {"SFC",       "SFC / SNES",          "snes9x2005_plus"},
    {"GB/GBC",    "GB / GBC",            "gambatte"},
    {"GBA",       "GBA",                 "mgba"},
    {"MD",        "MD / SMS / GG",       "genesis_plus_gx"},
    {"PS",        "PlayStation (PS1)",   "pcsx_rearmed"},
    {"PSP",       "PSP",                 "ppsspp"},
    {"NDS",       "Nintendo DS",         "melonds"},
    {"N64",       "Nintendo 64",         "mupen64plus_next"},
    {"PCE",       "PC Engine / CD",      "mednafen_pce_fast"},
    {"NEOGEO",    "Neo Geo / Arcade",    "fbneo"},
    {"DREAMCAST", "Dreamcast",           "flycast"},
    {"SATURN",    "Sega Saturn",         "yabasanshiro"},
    {"NGP",       "Neo Geo Pocket",      "race"},
    {"WS",        "WonderSwan",          "mednafen_wswan"},
    {"PICO",      "PICO-8",              "fake08"},
};
#define CORE_ROW_N ((int)(sizeof(CORE_ROWS) / sizeof(CORE_ROWS[0])))

static RuntimeInfo rt_info;
static int rt_sel, rt_back;

static void cores_refresh(void){
    runtime_probe(NULL, &rt_info);
}

void ui_cores_open(App *a, int back){
    rt_back = back;
    rt_sel = 0;
    cores_refresh();
    a->screen = SCR_CORES;
    a->dirty = 1;
}

void ui_draw_cores(App *a){
    Pal p = ui_pal(a);
    Canvas *c = &a->canvas;
    char sub[384], subf[384];
    if(rt_info.ready)
        snprintf(sub, sizeof(sub), tr("已就绪 · %d 个核心 · %s"), rt_info.core_count, rt_info.root);
    else
        snprintf(sub, sizeof(sub), "%s", tr("未检测到模拟器运行时"));
    ui_page_header(a, p, tr("模拟器核心"), ui_fit_text(a, 14, sub, 640, subf, sizeof(subf)));

    /* Status summary card */
    px_t okc = rgb(78, 200, 128);
    px_t warnc = rgb(235, 168, 72);
    px_t sc = rt_info.ready ? okc : warnc;
    fill_round(c, 32, 134, 656, 108, 16, rt_info.ready ? rgb(26, 40, 34) : rgb(42, 34, 24));
    stroke_round(c, 32, 134, 656, 108, 16, sc, 110);
    fill_round(c, 54, 158, 8, 8, 4, sc);

    if(rt_info.ready){
        char head[120];
        snprintf(head, sizeof(head), tr("RetroArch 运行时已就绪（共 %d 个核心）"), rt_info.core_count);
        draw_text(a, 72, 150, 19, okc, head);
        char detail[384];
        snprintf(detail, sizeof(detail), tr("位置: %s · 独立应用: PPSSPP %s / Drastic %s"),
                 rt_info.root,
                 rt_info.has_ppsspp ? tr("有") : tr("无"),
                 rt_info.has_drastic ? tr("有") : tr("无"));
        char df[384];
        draw_text(a, 54, 184, 14, p.text, ui_fit_text(a, 14, detail, 612, df, sizeof(df)));
        draw_text(a, 54, 210, 13, p.dim, tr("按 X 可一键补齐 Roms / Bios / Saves 目录，按 Y 检查 BIOS 固件"));
    } else {
        draw_text(a, 72, 150, 19, warnc, tr("尚未安装模拟器运行时"));
        draw_text(a, 54, 183, 14, p.text,
                  tr("最简方式：把 stock/ 或 tsuchi-runtime.tar.gz 放到游戏卡根目录重启"));
        draw_text(a, 54, 209, 13, p.dim,
                  tr("电脑一键脚本：make_runtime.sh --image <原厂镜像> --push tsuchi.local"));
    }

    const int vis = 6;
    int top = rt_sel - 2;
    if(top < 0) top = 0;
    if(top > CORE_ROW_N - vis) top = CORE_ROW_N - vis;
    if(top < 0) top = 0;

    for(int j = 0; j < vis && top + j < CORE_ROW_N; j++){
        int i = top + j;
        int y = 260 + j * 62, sel = (i == rt_sel);
        int ok = rt_info.ready && runtime_core_present(rt_info.root, CORE_ROWS[i].core);
        fill_round(c, 32, y, 656, 54, 12, rgb(30, 31, 38));
        if(sel) ui_sel_row(a, 32, y, 656, 54);
        else stroke_round(c, 32, y, 656, 54, 12, ok ? okc : p.text, ok ? 48 : 22);

        draw_text(a, 52, y + 8, 18, sel ? p.text : (ok ? p.text : p.dim), CORE_ROWS[i].label);
        char cinfo[96];
        snprintf(cinfo, sizeof(cinfo), "Roms/%s · %s_libretro.so", CORE_ROWS[i].sys, CORE_ROWS[i].core);
        draw_text(a, 52, y + 32, 12, p.dim, cinfo);

        const char *badge = ok ? tr("已就绪") : tr("未安装");
        int bw = text_width(a, 14, badge) + 20;
        if(bw < 64) bw = 64;
        int bx = 670 - bw;
        fill_round_alpha(c, bx, y + 14, bw, 26, 8, ok ? okc : p.dim, ok ? 38 : 24);
        stroke_round(c, bx, y + 14, bw, 26, 8, ok ? okc : p.dim, ok ? 130 : 48);
        draw_text_center(a, bx + bw / 2, y + 19, 14, ok ? okc : p.dim, badge);
    }
    ui_scrollbar(a, 260, vis * 62 - 8, vis, CORE_ROW_N, rt_sel);

    static const char *hk[] = {"X", "Y", "B"};
    static const char *hl[] = {"初始化目录", "固件检查", "返回"};
    ui_footer_hints(a, p, 664, hk, hl, 3);
}

static const char *card_target_dir(void){
    const char *e = getenv("TSUCHI_CARD");
    if(e && e[0]) return e;
    struct stat st;
    if(stat("/mnt/sdcard", &st) == 0 && S_ISDIR(st.st_mode)) return "/mnt/sdcard";
    return NULL;
}

void ui_cores_key(App *a, int key){
    if(key == K_UP) rt_sel = (rt_sel + CORE_ROW_N - 1) % CORE_ROW_N;
    else if(key == K_DOWN) rt_sel = (rt_sel + 1) % CORE_ROW_N;
    else if(key == K_X){
        const char *root = card_target_dir();
        int n = root ? runtime_init_dirs(root) : -1;
        if(n > 0) ui_show_toast(a, tr("已创建 %d 个游戏与固件目录"), n);
        else if(n == 0) ui_show_toast(a, "%s", tr("所有默认目录已存在"));
        else ui_show_toast(a, "%s", tr("未找到可写的游戏卡"));
    } else if(key == K_Y){
        ui_bios_open(a, SCR_CORES);
        return;
    } else if(key == K_B){
        if(rt_back == SCR_SETUP){ a->screen = SCR_SETUP; a->dirty = 1; }
        else if(rt_back > 0 && rt_back != SCR_INSTALLED){ a->screen = rt_back; a->dirty = 1; }
        else ui_return_installed(a);
        return;
    }
    a->dirty = 1;
}

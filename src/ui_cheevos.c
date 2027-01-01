/* RetroAchievements configuration screen (SCR_CHEEVOS).
 * Shares the launcher's on-screen keyboard (SCR_WIFIPASS: pass_kind=4 user,
 * pass_kind=5 password) and persists to <config>/cheevos.conf via cheevos.c. */
#include "tsuchi.h"
#include "ui_internal.h"

#include <stdio.h>
#include <string.h>

static CheevosCfg ch_cfg;
static int ch_sel;

void ui_cheevos_open(App *a){
    cheevos_load(a->config, &ch_cfg);
    ch_sel = 0;
    a->screen = SCR_CHEEVOS;
    a->dirty = 1;
}

void ui_cheevos_apply_osk(App *a){
    if(a->pass_kind == 4){
        snprintf(ch_cfg.username, sizeof(ch_cfg.username), "%s", a->wifi_pass);
        cheevos_save(a->config, &ch_cfg);
        ui_show_toast(a, tr("用户名已保存"));
    } else if(a->pass_kind == 5){
        snprintf(ch_cfg.password, sizeof(ch_cfg.password), "%s", a->wifi_pass);
        cheevos_save(a->config, &ch_cfg);
        ui_show_toast(a, tr("密码已保存"));
    }
    a->wifi_pass_len = 0;
    a->wifi_pass[0] = 0;
    a->screen = SCR_CHEEVOS;
    a->dirty = 1;
}

static void open_osk_for(App *a, int kind, const char *initial){
    a->pass_kind = kind;
    a->wifi_target[0] = 0;
    if(initial && initial[0]){
        snprintf(a->wifi_pass, sizeof(a->wifi_pass), "%s", initial);
        a->wifi_pass_len = (int)strlen(a->wifi_pass);
    } else {
        a->wifi_pass[0] = 0;
        a->wifi_pass_len = 0;
    }
    a->wifi_pass_key = 0;
    a->wifi_pass_shift = 0;
    a->wifi_pass_sym = 0;
    a->screen = SCR_WIFIPASS;
    a->dirty = 1;
}

void ui_draw_cheevos(App *a){
    Pal p = ui_pal(a);
    Canvas *c = &a->canvas;
    int ready = ch_cfg.enable && ch_cfg.username[0] && ch_cfg.password[0];
    char sub[128];
    if(ready)
        snprintf(sub, sizeof(sub), "%s · %s", tr("已启用"), ch_cfg.username);
    else if(ch_cfg.enable)
        snprintf(sub, sizeof(sub), "%s", tr("请填写账号和密码"));
    else
        snprintf(sub, sizeof(sub), "%s", tr("连接 retroachievements.org 解锁复古游戏成就"));
    ui_page_header(a, p, tr("复古成就"), sub);

    /* Status summary card */
    px_t okc = rgb(78, 200, 128);
    fill_round(c, 40, 138, 640, 96, 16, ready ? rgb(28, 42, 35) : rgb(30, 31, 38));
    stroke_round(c, 40, 138, 640, 96, 16, ready ? okc : p.text, ready ? 110 : 32);
    fill_round(c, 62, 162, 8, 8, 4, ready ? okc : p.dim);
    draw_text(a, 80, 154, 19, ready ? okc : p.text,
              ready ? (ch_cfg.hardcore ? tr("成就已就绪 · 硬核模式") : tr("成就已就绪 · 常规模式"))
                    : tr("尚未启用成就"));
    draw_text(a, 62, 190, 14, p.dim,
              ch_cfg.hardcore ? tr("硬核模式会在 RetroArch 中禁用读档、回溯与作弊")
                              : tr("账号信息以 0600 权限保存在本地，启动 RetroArch 时自动生效"));

    const char *labels[5] = {
        tr("启用成就"), tr("用户名"), tr("密码"), tr("硬核模式"), tr("游玩状态显示")
    };
    char vals[5][80];
    snprintf(vals[0], sizeof(vals[0]), "%s", ch_cfg.enable ? tr("开") : tr("关"));
    snprintf(vals[1], sizeof(vals[1]), "%s", ch_cfg.username[0] ? ch_cfg.username : tr("未设置"));
    snprintf(vals[2], sizeof(vals[2]), "%s", ch_cfg.password[0] ? "••••••••" : tr("未设置"));
    snprintf(vals[3], sizeof(vals[3]), "%s", ch_cfg.hardcore ? tr("开") : tr("关"));
    snprintf(vals[4], sizeof(vals[4]), "%s", ch_cfg.rich_presence ? tr("开") : tr("关"));

    for(int i = 0; i < 5; i++){
        int y = 260 + i * 66, sel = (i == ch_sel);
        int is_text = (i == 1 || i == 2);
        int is_on = (i == 0 && ch_cfg.enable) || (i == 3 && ch_cfg.hardcore) || (i == 4 && ch_cfg.rich_presence);
        fill_round(c, 32, y, 656, 54, 12, rgb(30, 31, 38));
        if(sel) ui_sel_row(a, 32, y, 656, 54);
        else stroke_round(c, 32, y, 656, 54, 12, p.text, 24);
        draw_text(a, 54, y + 16, 20, sel ? p.text : p.dim, labels[i]);
        if(is_text){
            draw_text_right(a, 646, y + 17, 17, sel ? p.text : p.dim, vals[i]);
            draw_text_right(a, 670, y + 16, 18, sel ? p.accent : p.dim, "\xE2\x80\xBA");
        } else {
            draw_text_right(a, 664, y + 17, 18, sel ? p.text : (is_on ? p.accent : p.dim), vals[i]);
        }
    }

    static const char *hk[] = {"A", "←→", "B"};
    static const char *hl[] = {"编辑", "切换", "返回"};
    ui_footer_hints(a, p, 664, hk, hl, 3);
}

void ui_cheevos_key(App *a, int key){
    if(key == K_UP) ch_sel = (ch_sel + 4) % 5;
    else if(key == K_DOWN) ch_sel = (ch_sel + 1) % 5;
    else if(key == K_LEFT || key == K_RIGHT){
        if(ch_sel == 0){ ch_cfg.enable = !ch_cfg.enable; cheevos_save(a->config, &ch_cfg); }
        else if(ch_sel == 3){ ch_cfg.hardcore = !ch_cfg.hardcore; cheevos_save(a->config, &ch_cfg); }
        else if(ch_sel == 4){ ch_cfg.rich_presence = !ch_cfg.rich_presence; cheevos_save(a->config, &ch_cfg); }
    } else if(key == K_A){
        if(ch_sel == 0){ ch_cfg.enable = !ch_cfg.enable; cheevos_save(a->config, &ch_cfg); }
        else if(ch_sel == 1){ open_osk_for(a, 4, ch_cfg.username); return; }
        else if(ch_sel == 2){ open_osk_for(a, 5, ""); return; }
        else if(ch_sel == 3){ ch_cfg.hardcore = !ch_cfg.hardcore; cheevos_save(a->config, &ch_cfg); }
        else if(ch_sel == 4){ ch_cfg.rich_presence = !ch_cfg.rich_presence; cheevos_save(a->config, &ch_cfg); }
    } else if(key == K_B){
        a->screen = SCR_SETTINGS;
    }
    a->dirty = 1;
}

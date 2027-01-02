/* LAN Netplay configuration screen (SCR_NETPLAY).
 * Shares the launcher's on-screen keyboard (SCR_WIFIPASS: pass_kind=6 host IP,
 * pass_kind=7 nickname) and persists to <config>/netplay.conf via netplay.c. */
#include "tsuchi.h"
#include "ui_internal.h"

#include <stdio.h>
#include <string.h>

static NetplayCfg np_cfg;
static int np_sel;

static const int NP_PORTS[] = {55435, 55436, 55437, 55438, 55440};
#define NP_PORTS_N ((int)(sizeof(NP_PORTS)/sizeof(NP_PORTS[0])))

void ui_netplay_open(App *a){
    netplay_load(a->config, &np_cfg);
    np_sel = 0;
    a->screen = SCR_NETPLAY;
    a->dirty = 1;
}

void ui_netplay_apply_osk(App *a){
    if(a->pass_kind == 6){
        snprintf(np_cfg.host_ip, sizeof(np_cfg.host_ip), "%s", a->wifi_pass);
        netplay_save(a->config, &np_cfg);
        ui_show_toast(a, tr("房主地址已保存"));
    } else if(a->pass_kind == 7){
        if(a->wifi_pass[0]) snprintf(np_cfg.nickname, sizeof(np_cfg.nickname), "%.*s", (int)sizeof(np_cfg.nickname)-1, a->wifi_pass);
        netplay_save(a->config, &np_cfg);
        ui_show_toast(a, tr("昵称已保存"));
    }
    a->wifi_pass_len = 0;
    a->wifi_pass[0] = 0;
    a->screen = SCR_NETPLAY;
    a->dirty = 1;
}

static void open_np_osk(App *a, int kind, const char *initial){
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
    a->wifi_pass_sym = (kind == 6) ? 1 : 0; /* numbers/dots handy for IP entry */
    a->screen = SCR_WIFIPASS;
    a->dirty = 1;
}

void ui_draw_netplay(App *a){
    Pal p = ui_pal(a);
    Canvas *c = &a->canvas;
    const char *my_ip = a->wifi_ip[0] ? a->wifi_ip : "tsuchi.local";
    char sub[128];
    if(np_cfg.mode == 1)
        snprintf(sub, sizeof(sub), tr("房主模式 · %s:%d"), my_ip, np_cfg.port);
    else if(np_cfg.mode == 2)
        snprintf(sub, sizeof(sub), tr("客户端模式 · %s:%d"),
                 np_cfg.host_ip[0] ? np_cfg.host_ip : tr("未设置"), np_cfg.port);
    else
        snprintf(sub, sizeof(sub), "%s", tr("同一局域网下双机同步联机（RetroArch Netplay）"));
    ui_page_header(a, p, tr("局域网联机"), sub);

    /* Status banner card */
    px_t okc = rgb(78, 200, 128);
    px_t clc = rgb(96, 152, 232);
    int host_on = (np_cfg.mode == 1);
    int cli_ready = (np_cfg.mode == 2 && np_cfg.host_ip[0] != 0);
    px_t bc = host_on ? okc : (cli_ready ? clc : p.text);
    fill_round(c, 40, 136, 640, 92, 16, host_on ? rgb(28, 42, 35) : (cli_ready ? rgb(26, 34, 46) : rgb(30, 31, 38)));
    stroke_round(c, 40, 136, 640, 92, 16, bc, (host_on || cli_ready) ? 115 : 32);
    fill_round(c, 62, 159, 8, 8, 4, (host_on || cli_ready) ? bc : p.dim);

    char st_title[120];
    if(host_on)
        snprintf(st_title, sizeof(st_title), tr("已就绪：作为房主开房（本机 %s:%d）"), my_ip, np_cfg.port);
    else if(cli_ready)
        snprintf(st_title, sizeof(st_title), tr("已就绪：启动游戏后自动加入 %s:%d"), np_cfg.host_ip, np_cfg.port);
    else if(np_cfg.mode == 2)
        snprintf(st_title, sizeof(st_title), "%s", tr("请先填写房主 IP 地址"));
    else
        snprintf(st_title, sizeof(st_title), "%s", tr("局域网联机未开启"));
    draw_text(a, 80, 151, 18, (host_on || cli_ready) ? bc : p.text, st_title);
    draw_text(a, 62, 186, 13, p.dim,
              tr("两台设备需连接同一 Wi-Fi，并使用完全相同的 ROM 文件与模拟核心"));

    const char *labels[6] = {
        tr("联机模式"), tr("房主地址"), tr("端口"), tr("昵称"), tr("延迟帧数"), tr("观战模式")
    };
    char vals[6][80];
    snprintf(vals[0], sizeof(vals[0]), "%s",
             np_cfg.mode == 1 ? tr("房主 (Host)") : (np_cfg.mode == 2 ? tr("加入 (Client)") : tr("关闭")));
    snprintf(vals[1], sizeof(vals[1]), "%s", np_cfg.host_ip[0] ? np_cfg.host_ip : tr("未设置"));
    snprintf(vals[2], sizeof(vals[2]), "%d", np_cfg.port);
    snprintf(vals[3], sizeof(vals[3]), "%s", np_cfg.nickname[0] ? np_cfg.nickname : "TsuchiPlayer");
    snprintf(vals[4], sizeof(vals[4]), tr("%d 帧"), np_cfg.frames);
    snprintf(vals[5], sizeof(vals[5]), "%s", np_cfg.spectator ? tr("开") : tr("关"));

    for(int i = 0; i < 6; i++){
        int y = 250 + i * 62, sel = (i == np_sel);
        int is_text = (i == 1 || i == 3);
        int is_active = (i == 0 && np_cfg.mode > 0) || (i == 5 && np_cfg.spectator);
        fill_round(c, 32, y, 656, 52, 12, rgb(30, 31, 38));
        if(sel) ui_sel_row(a, 32, y, 656, 52);
        else stroke_round(c, 32, y, 656, 52, 12, p.text, 24);
        draw_text(a, 54, y + 15, 19, sel ? p.text : p.dim, labels[i]);
        if(is_text){
            draw_text_right(a, 646, y + 16, 17, sel ? p.text : p.dim, vals[i]);
            draw_text_right(a, 670, y + 15, 18, sel ? p.accent : p.dim, "\xE2\x80\xBA");
        } else {
            char vb[96];
            if(sel) snprintf(vb, sizeof(vb), "\xE2\x80\xB9 %s \xE2\x80\xBA", vals[i]);
            else snprintf(vb, sizeof(vb), "%s", vals[i]);
            draw_text_right(a, 664, y + 16, 17, sel ? p.text : (is_active ? p.accent : p.dim), vb);
        }
    }

    static const char *hk[] = {"A", "←→", "B"};
    static const char *hl[] = {"编辑", "切换", "返回"};
    ui_footer_hints(a, p, 664, hk, hl, 3);
}

static void step_port(int dir){
    int idx = 0;
    for(int i = 0; i < NP_PORTS_N; i++) if(NP_PORTS[i] == np_cfg.port){ idx = i; break; }
    np_cfg.port = NP_PORTS[(idx + dir + NP_PORTS_N) % NP_PORTS_N];
}

void ui_netplay_key(App *a, int key){
    if(key == K_UP) np_sel = (np_sel + 5) % 6;
    else if(key == K_DOWN) np_sel = (np_sel + 1) % 6;
    else if(key == K_LEFT || key == K_RIGHT){
        int d = (key == K_RIGHT) ? 1 : -1;
        if(np_sel == 0){ np_cfg.mode = (np_cfg.mode + d + 3) % 3; netplay_save(a->config, &np_cfg); }
        else if(np_sel == 2){ step_port(d); netplay_save(a->config, &np_cfg); }
        else if(np_sel == 4){ np_cfg.frames = (np_cfg.frames + d + 7) % 7; netplay_save(a->config, &np_cfg); }
        else if(np_sel == 5){ np_cfg.spectator = !np_cfg.spectator; netplay_save(a->config, &np_cfg); }
    } else if(key == K_A){
        if(np_sel == 0){ np_cfg.mode = (np_cfg.mode + 1) % 3; netplay_save(a->config, &np_cfg); }
        else if(np_sel == 1){ open_np_osk(a, 6, np_cfg.host_ip); return; }
        else if(np_sel == 2){ step_port(1); netplay_save(a->config, &np_cfg); }
        else if(np_sel == 3){ open_np_osk(a, 7, np_cfg.nickname); return; }
        else if(np_sel == 4){ np_cfg.frames = (np_cfg.frames + 1) % 7; netplay_save(a->config, &np_cfg); }
        else if(np_sel == 5){ np_cfg.spectator = !np_cfg.spectator; netplay_save(a->config, &np_cfg); }
    } else if(key == K_B){
        a->screen = SCR_SETTINGS;
    }
    a->dirty = 1;
}

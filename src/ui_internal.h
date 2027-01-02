#pragma once
#include "tsuchi.h"

/* Drawing vocabulary shared by the ui_* screen files. This is internal to the
 * launcher UI: not an OS API, and not included outside src/ui*.c. */

typedef struct { px_t text, dim, accent, accent2; } Pal;

Pal ui_pal(App *a);
void ui_dim(App *a, int alpha);
void ui_sel_row(App *a, int x, int y, int w, int h);
void ui_scrollbar(App *a, int y, int h, int shown, int total, int sel);
void ui_header(App *a, Pal p);
void ui_page_header(App *a, Pal p, const char *title, const char *sub);
const char *ui_fit_text(App *a, int size, const char *s, int maxw, char *out, int n);
void ui_footer_hints(App *a, Pal p, int y, const char *const *keys, const char *const *labels, int n);
void ui_sys_badge(App *a, Pal p, int x, int y, int size, const char *id, int sel);
void ui_hints(App *a, Pal p, double now);
void ui_toast(App *a, Pal p, double now);

void ui_books_scan(App *a);
void ui_book_open(App *a);
void ui_draw_books(App *a);
void ui_draw_reader(App *a);

void ui_system_script(App *a, const char *name, char *out, size_t n);
void ui_draw_ssh(App *a);
void ui_ssh_connect_pass(App *a);
void ui_draw_bt(App *a);
void ui_bt_connect_pin(App *a);
void ui_net_scan(App *a);
void ui_net_connect(App *a);
void ui_draw_net(App *a);
void ui_draw_ai(App *a);
void ui_ai_key(App *a, int key);
void ui_draw_setup(App *a);
void ui_setup_key(App *a, int key);
void ui_draw_info(App *a);
void ui_cheevos_open(App *a);
void ui_cheevos_apply_osk(App *a);
void ui_draw_cheevos(App *a);
void ui_cheevos_key(App *a, int key);
void ui_cheats_open(App *a);
void ui_draw_cheats(App *a);
void ui_cheats_key(App *a, int key);
void ui_netplay_open(App *a);
void ui_netplay_apply_osk(App *a);
void ui_draw_netplay(App *a);
void ui_netplay_key(App *a, int key);
void ui_savemgr_open(App *a, int back);
void ui_draw_savemgr(App *a);
void ui_savemgr_key(App *a, int key);
int ui_savemgr_delete_confirmed(App *a);
void ui_m3u_open(App *a);
void ui_draw_m3u(App *a);
void ui_m3u_key(App *a, int key);
void ui_pick_open(App *a);
void ui_draw_pick(App *a);
void ui_pick_key(App *a, int key);
void ui_cores_open(App *a, int back);
void ui_draw_cores(App *a);
void ui_cores_key(App *a, int key);
void ui_bios_open(App *a, int back);
void ui_return_installed(App *a);
void ui_fmt_bytes(long long bytes, char *out, int cap);
double ui_free_gb(const char *path);
const char *ui_disp_title(Game *g);

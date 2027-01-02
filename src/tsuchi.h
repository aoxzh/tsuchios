#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include "stb_truetype.h"

#define SCREEN_W 720
#define SCREEN_H 720
#define DISP_STRIDE 1280
#define CARD_W 300
#define CARD_H 340
#define CARD_STEP 330
#define MAX_SYSTEMS 64
#define MAX_GAMES 20000
#define MAX_GLYPHS 8192
#define ATLAS_W 2048
#define ATLAS_H 2048
#define MAX_ICONS 80
#define MAX_CARDS 24
/* Game list (home): names on the left, the cover on the right at its own
 * aspect ratio, nothing drawn when a game has no cover. */
#define COVER_W 300
#define COVER_H 300
#define LIST_X 20
#define LIST_W 360
#define LIST_TOP 166
#define ROW_H 48
#define LIST_ROWS 10
#define HISTORY_MAX 60
/* ambient glow is baked into the background; card shadow is a precomputed mask */
#define SHADOW_W 344
#define SHADOW_H 380
#define SHADOW_DX (-22)
#define SHADOW_DY (-18)

typedef uint32_t px_t;
typedef struct { px_t *p; int w, h, stride; } Canvas;

typedef struct {
    char id[24], name[64], icon[64], core[64];
    uint32_t first, count, accent, ltype;
} System;

typedef struct {
    uint32_t sys, flags, cover_off, cover_size, accent;
    uint16_t cw, ch;
    char title[128], title_clean[128], rom[256];
    char img[192];              /* artwork next to the ROM, used when the pack has none */
} Game;

typedef struct { int w, h; uint8_t *rgba; char name[64]; int invert, mono; } Icon;
/* Offline metadata, from an EmulationStation gamelist.xml next to the ROMs,
 * a <rom>.txt sidecar, or local screenshots. All paths in image/video are
 * absolute and already checked to exist. */
typedef struct {
    char name[128], desc[2048];
    char image[512], video[512];
    char genre[64], developer[64], publisher[64], release[32], rating[16], players[16];
    int has_desc, has_image, has_video;
} GameMeta;
int meta_load(const char *rom, GameMeta *m);

/* Theme packages: a zip with theme.txt at the root or in one top-level
 * folder. theme_import_zip() extracts it under <themes>/ and returns the
 * folder name; theme_store_load() reads "Name|https://..." lines. */
typedef struct { char name[64]; char url[512]; } ThemeStoreEntry;
typedef struct {
    char name[64], author[48], version[16], url[512], image[512], desc[256];
} ThemeCatalogEntry;
int theme_import_zip(const char *zip, const char *themes_dir, char *out_name, int n);
int theme_store_load(const char *path, ThemeStoreEntry *out, int max);
int theme_catalog_parse(const char *json, ThemeCatalogEntry *out, int max);
int theme_catalog_load(const char *cache, ThemeCatalogEntry *out, int max);
int theme_catalog_fetch(const char *url, const char *cache, char *msg, int n);

/* Optional online metadata: a configurable JSON endpoint (ScreenScraper-style
 * or a flat endpoint) that is cached into gamelist.xml + a local screenshot.
 * Offline metadata in metadata.c stays the fallback. */
typedef struct {
    char name[128], desc[2048], genre[64], developer[64], publisher[64];
    char release[32], rating[16], players[16];
    char image[1024], video[1024];
} ScrapeResult;
int scrape_parse(const char *json, ScrapeResult *out);
int scrape_game(const char *rom, const char *sys_id, const char *config_dir, char *msg, int n);
int scrape_status(const char *config_dir, char *service, int n);  /* 1 = configured */

/* Game video preview through an external player (mpv/ffplay/...). The player
 * is optional; -2 means none was found so the UI can say so. */
int video_player_available(void);
int video_cmd(const char *video, char *out, int n);
int video_play(const char *video, char *msg, int n);

/* In-game quick menu: RetroArch network commands + save-state helpers. */
int qm_command_for(const char *action, const char **cmd);
int qm_action_count(void);
const char *qm_action_name(int i);
const char *qm_action_cmd(int i);
int qm_send(const char *action, char *reply, int n);
int ra_command(const char *cmd, char *reply, int n);
void ra_message(const char *fmt, ...);
void ra_quit(void);
int qm_session(const char *ingame, int *pid, int *port);
void qm_state_path(const char *saves, const char *rom, int slot, char *out, int n);
int qm_newest_slot(const char *saves, const char *rom);
int qm_newest_state(const char *saves, const char *rom, char *out, int n);
int qm_promote_newest(const char *saves, const char *rom, char *msg, int n);
int qm_save_slot(const char *saves, const char *rom, int slot, char *msg, int n);

/* LAN save sharing: HTTP server for save states/battery saves, and a client
 * that pushes one game's saves to another handheld. */
int saveshare_name_ok(const char *name);
int saveshare_game_files(const char *dir, const char *stem, char out[][900], int max);
int saveshare_incoming_count(const char *incoming);
int saveshare_import(const char *dir, const char *incoming, char *msg, int n);
int saveshare_send_file(const char *host, int port, const char *path, char *msg, int n);
int saveshare_send_game(const char *host, int port, const char *dir, const char *stem, char *msg, int n);
int saveshare_serve(const char *dir, const char *incoming, int port, int seconds);
typedef struct { int used; int game; px_t *card; int w, h; uint64_t last; } Card;

typedef struct {
    int used; uint32_t key; int size, cp;
    int x, y, w, h, xoff, yoff, adv;
} Glyph;

typedef struct {
    int theme, volume, brightness, fav_filter, last_system, last_game;
    int icon_pack;              /* 0 classic (Smartisan) .. ICON_PACKS-1, see icon_pack_title */
    int sort;                   /* SORT_NAME / SORT_RECENT / SORT_PLAYED */
    int lang;                   /* 0 中文 (source strings), 1 English (<assets>/lang/en.txt) */
    int reduce_motion;          /* no carousel / page fades / toast slide (accessibility) */
    int high_contrast;          /* black background, white text, yellow accent */
} Settings;
#define ICON_PACKS 4
enum { SORT_NAME, SORT_RECENT, SORT_PLAYED, SORT_MODES };

typedef struct { double start, dur, from, to; int active; } Anim;
typedef enum { SCR_HOME = 0, SCR_SETTINGS = 1, SCR_SYSTEMS = 2, SCR_CONFIRM = 3, SCR_APPS = 4, SCR_SYSTEM = 5, SCR_NET = 6, SCR_INFO = 7, SCR_SEARCH = 8, SCR_WIFIPASS = 9, SCR_STORE = 10, SCR_BOOKS = 11, SCR_READER = 12, SCR_INSTALLED = 13, SCR_BT = 14, SCR_SSH = 15,
               SCR_KEYMAP = 16, SCR_HOTKEYS = 17, SCR_TIME = 18, SCR_POWER = 19, SCR_GAMEOPTS = 20,
               SCR_COLLPICK = 21, SCR_AI = 22, SCR_SETUP = 23, SCR_SWITCHER = 24, SCR_GAMEINFO = 25,
               SCR_THEMES = 26, SCR_SCRAPE = 27, SCR_QUICKMENU = 28, SCR_SAVESHARE = 29,
               SCR_TASKS = 30, SCR_BROWSE = 31, SCR_PM = 32, SCR_BIOS = 33,
               SCR_ADDED = 34, SCR_SHOTS = 35, SCR_HIDDEN = 36, SCR_LIBRARY = 37,
               SCR_CHEEVOS = 38, SCR_CHEATS = 39, SCR_NETPLAY = 40,
               SCR_SAVEMGR = 41, SCR_PLAYLIST = 42, SCR_PICK = 43,
               SCR_CORES = 44, SCR_COUNT = 45 } Screen;
enum {
    K_UP = 2001, K_DOWN, K_LEFT, K_RIGHT,
    K_A = 2010, K_B, K_X, K_Y, K_L, K_R, K_START, K_SELECT, K_MODE,
    K_VOLUP, K_VOLDOWN, K_ESC,
    K_L2, K_R2   /* triggers: letter jump on the game list. L1/R1 stay on the rail */
};

/* A colour theme. Two are built in (石墨, 深蓝); more come from
 * <assets>/themes/ *.txt ("key=#rrggbb" lines, see themes/README.txt). */
typedef struct {
    char name[32], name_en[32];
    px_t text, dim, accent, accent2;     /* type and highlights */
    px_t bg_top, bg_bot, glow;           /* background gradient, top highlight */
    px_t tile_top, tile_bot;             /* app tiles */
    px_t card_top, card_bot;             /* cover placeholder */
    char bg_image[400];                  /* optional background picture (full path) */
    char font[400];                      /* optional TTF (full path), "" = assets/font.ttf */
    char sound[32];                      /* optional sound pack under <assets>/sfx/ */
    char source[400];                    /* theme.txt it came from, or "builtin:N" */
    int icon_pack;                       /* icon pack picked with the theme, -1 = keep */
} Theme;
#define MAX_THEMES 24

typedef struct App {
    /* data */
    uint8_t *filedata; size_t filesize;
    System *systems; int nsys;
    Game *games; int ngames;
    int *list; int nlist;
    int sys_index, list_pos, list_top;
    /* Recently played: <config>/history.txt, newest first. When recent_mode
     * is set the list is the history instead of sys_index's games; the rail
     * shows it as the first entry, before the systems. */
    int recent[HISTORY_MAX]; int nrecent; int recent_mode;
    /* Collections: named lists of ROM paths (<config>/collections.txt).
     * Paths, not indices, so they survive a rescan. coll_start[c]..coll_start[c+1]
     * indexes coll_paths. coll_mode >= 0 means the home list is a collection. */
    char coll_name[8][40];
    int coll_start[9];
    int ncoll, coll_mode, coll_total, coll_cap;
    char (*coll_paths)[256];
    /* Play time per game (<config>/playtime.txt), indexed like games[]. */
    uint32_t *play_secs; uint16_t *play_count;
    uint8_t *fav; int fav_count;
    uint8_t *hide;
    Settings set;
    Theme themes[MAX_THEMES]; int nthemes;
    char assets[256], config[256];
    char roms_hint[256];        /* ROM roots tried, for the empty-library screen */

    /* font */
    unsigned char *fontdata; stbtt_fontinfo font;
    uint8_t *atlas; int atlas_x, atlas_y, atlas_row;
    Glyph glyphs[MAX_GLYPHS];

    /* icons / cards */
    Icon icons[MAX_ICONS]; int nicons;
    Card cards[MAX_CARDS];
    int pack_fd; uint8_t *pack; size_t pack_size;
    uint8_t *search_data; int search_count; char (*spy)[96]; char (*sini)[48];
    char search_query[32]; int search_len; int search_sel; int search_focus; int search_key;
    int search_results[200]; int nresults;
    px_t *bg; uint8_t *glow; uint8_t *shadow;

    /* display */
    int disp_fd, ion_fd, fb_fd;
    int buf_fd[5]; px_t *buf[5]; int cur_buf; int disp_ok;
    px_t *fb_map; size_t fb_size; px_t *backbuf;
    int fb_pitch, fb_ox, fb_oy;  /* framebuffer row length (pixels) and where the 720x720 UI sits in it */
    int fb_w, fb_h, fb_scaled, fb_rot; /* native panel size; scaled=1 when letterboxed; rot=CCW deg */
    px_t *prevbuf;              /* last presented frame, for page cross-fades */
    uint64_t next_frame; uint64_t last_beat;

    /* input */
    int input_fd; int hat_x, hat_y, stick_x, stick_y; int pressed[768]; /* KEY_MAX of the 4.9 vendor kernel */
    int held_key; uint64_t held_since, repeat_at;

    /* ui */
    Canvas canvas;
    Screen screen;
    int settings_row;
    int grid_page, grid_sel;
    int confirm_action, confirm_sel;
    int confirm_kind;           /* 1 = confirm_gi, 2 = confirm_rom */
    int confirm_gi;
    int confirm_skip;           /* agent launch skips the question once */
    char confirm_rom[256];
    Screen confirm_back;
    int apps_sel, system_sel, net_sel, net_count;
    double apps_anim;
    char net_ssid[20][64]; int net_signal[20]; int net_sec[20];
    char wifi_pass[64], wifi_target[64]; int wifi_pass_len, wifi_pass_key, wifi_pass_shift, wifi_pass_sym;
    char books[16][128]; int nbooks, book_sel;
    char *book_text; int book_len, book_page, book_pages; int book_offsets[128]; char book_title[128];
    int installed_sel;
    int covers;
    double screen_fade; int fade_screen; int fade_active;
    int bt_state; char wifi_ssid[64]; char wifi_ip[32];
    /* bluetooth page */
    int bt_ready, bt_powered, bt_scanning, bt_count, bt_sel;
    char bt_name[12][48], bt_mac[12][18]; int bt_paired[12], bt_connected[12];
    char bt_note[80];
    /* app list (built-ins + discovered launch.sh folders) and SSH page */
    int app_count, app_sel;
    char app_name[48][40], app_sub[48][64], app_run[48][256], app_icon[48][32];
    int ssh_on, ssh_default, ssh_sel, pass_kind;   /* pass_kind: 0 wifi, 1 ssh */
    char toast[128]; double toast_until; double toast_start;
    Anim row_anim, rail_anim, hl_anim;
    int dirty, running;
    int input_swallow;          /* 1: keys are eaten (intro); set to 2 when one arrives */
    /* settings page: scrolling list, sub-pages */
    float set_scroll; int key_sel, hk_sel, time_sel, power_sel;
    int time_v[5];              /* date/time editor: Y M D h m */
    Screen sub_back;
    /* game options (X on the home screen): per-game core choice */
    int opt_game, opts_sel, opt_core_sel, nopt_cores;
    int collpick_sel;           /* row on the "add to collection" page */
    int ai_page;                /* AI guide page (L/R) */
    int setup_sel, setup_return;/* first-run checklist; return from net/time */
    int opt_bios;               /* 0 n/a, 1 present, 2 missing (game options) */
    /* game switcher: 4 recent games per page with their auto-save previews */
    int sw_page, sw_sel, sw_back, sw_gi[4], sw_auto[4];
    int sw_tw[4], sw_th[4]; char sw_when[4][24];
    px_t *sw_thumb[4];
    /* game info page */
    GameMeta meta; Screen info_back;
    px_t *meta_shot; int meta_w, meta_h;
    int themes_sel; Screen themes_back;
    int scrape_sel; Screen scrape_back;
    int qm_sel, qm_slot, qm_game;   /* in-game quick menu (pause screen) */
    int share_sel; Screen share_back; int share_pid;   /* LAN save sharing */    char opt_core[48];          /* "" = the system's default core */
    char opt_cores[20][48];     /* installed candidates for this system */
    int opt_slots[10], nopt_slots, opt_slot_sel;  /* Saves/<rom>.state<N> */
    px_t *opt_thumb; int opt_thumb_w, opt_thumb_h; char opt_thumb_path[768];
    int clock_min, battery, wifi;
    uint64_t last_stat;
} App;

/* gfx.c */
uint64_t now_ms(void);
double now_sec(void);
px_t rgb(int r, int g, int b);
px_t mix(px_t a, px_t b, int t);           /* t 0..255 */
px_t shade(px_t c, int pct);
void canvas_clear(Canvas *c, px_t color);
void fill_rect(Canvas *c, int x, int y, int w, int h, px_t color);
void fill_rect_alpha(Canvas *c, int x, int y, int w, int h, px_t color, int alpha);
void fill_round(Canvas *c, int x, int y, int w, int h, int r, px_t color);
void fill_round_alpha(Canvas *c, int x, int y, int w, int h, int r, px_t color, int alpha);
void stroke_round(Canvas *c, int x, int y, int w, int h, int r, px_t color, int alpha);
void vgrad(Canvas *c, int x, int y, int w, int h, px_t top, px_t bottom);
void vgrad_round(Canvas *c, int x, int y, int w, int h, int r, px_t top, px_t bottom);
void blit_565(Canvas *c, int x, int y, int w, int h, const px_t *src, int sw, int sh);
void blit_565_clip(Canvas *c, int x, int y, int w, int h, const px_t *src, int sw, int sh, int r);
void draw_icon(Canvas *c, Icon *ic, int x, int y, int size, px_t tint, int alpha);
void build_bg(App *a);
void draw_glow(App *a, int cx, int cy, int radius, px_t color, int alpha);
void draw_card_shadow(App *a, int x, int y, int alpha);
void save_bmp(Canvas *c, const char *path);

/* font */
Glyph *font_glyph(App *a, int size, int cp);
/* Accessibility: scale all text by pct (100 = normal, 115 = large). Clears
 * the glyph cache so already-cached sizes are not reused at the new scale. */
void text_scale_set(App *a, int pct);
/* Load a TTF and reset the glyph atlas; NULL/"" returns to <assets>/font.ttf.
 * A file that fails to load leaves the current font in place. */
int font_apply(App *a, const char *path);
/* UI language: tr() maps a Chinese source string to the loaded translation
 * (exact match) or returns it unchanged. draw_text/text_width apply it, so
 * static labels need no call-site changes; format strings are wrapped. */
const char *tr(const char *s);
void lang_apply(App *a);       /* (re)load the table for a->set.lang */
void themes_load(App *a);      /* built-ins + <assets>/themes/ *.txt */
const Theme *theme(App *a);    /* the current one (a->set.theme, clamped) */
void theme_select(App *a, int idx);   /* switch theme (and its icon pack), rebuild the background */
int text_width(App *a, int size, const char *s);
void draw_text(App *a, int x, int y, int size, px_t color, const char *s);
void draw_text_center(App *a, int cx, int y, int size, px_t color, const char *s);
void draw_text_right(App *a, int rx, int y, int size, px_t color, const char *s);
int text_cap(App *a, int size);
void draw_text_base(App *a, int x, int base, int size, px_t color, const char *s);
void draw_text_shadow(App *a, int x, int y, int size, px_t color, const char *s);
int draw_text_ellipsis(App *a, int cx, int y, int size, px_t color, const char *s, int maxw);

/* icons / cards */
Icon *icon_get(App *a, const char *name);
void icons_reset(App *a);                   /* after the icon pack changes */
const char *icon_pack_title(int pack);
void draw_placeholder_card(App *a, Canvas *c, int x, int y, Game *g);
Card *card_get(App *a, int game);        /* fitted cover, NULL while loading or without one */
int game_has_cover(App *a, const Game *g);
int card_settled(App *a, int game);         /* cover decoded or known missing */
void cards_prefetch(App *a);

/* data.c */
int data_load(App *a);
int cores_installed_count(void);
void search_build(App *a);
void settings_load(App *a);
void settings_save(App *a);
void fav_load(App *a);
void fav_save(App *a);
void build_list(App *a);
/* Name order and letter jump. alpha_fold drops () [] labels, case-folds
 * ASCII and turns CJK into pinyin. alpha_search_keys is that fold plus one
 * English alias, which is what the search index stores. */
void alpha_fold(const char *title, char *out, int cap);
char alpha_bucket(const char *title);
int  alpha_cmp(const char *a, const char *b);
/* Same order as alpha_cmp, using keys already produced by alpha_fold. */
int  alpha_cmp_folded(const char *fa, const char *fb);
int  alpha_find(int n, char letter, char (*bucket_at)(int index, void *ctx), void *ctx);
int  alpha_seek(int n, int pos, int dir, char (*bucket_at)(int index, void *ctx), void *ctx);
void alpha_search_keys(const char *title, char *full, int fcap, char *ini, int icap);
/* Maintenance tasks (tasks.c). Lines are fixed Chinese source strings; the
 * UI translates them. Nothing in this module deletes ROMs or saves. */
#define TASK_LINE 80
int task_count(void);
const char *task_id(int i);
const char *task_title(int i);
const char *task_blurb(int i);
int task_wants_restart(const char *id);
int task_run(const char *id, const char *config, char lines[][TASK_LINE], int max_lines, int *nlines);
/* Factory reset of one config directory. Removes settings, the button map,
 * Wi-Fi, scraper and save-share addresses, and every game-*.txt file.
 * Keeps favourites, collections, the hidden list, history, and play time.
 * A path containing ".." is rejected. Returns 0, or -1 if dir is unsafe.
 * Does not touch /data/os; the caller unlinks those switches itself. */
int settings_wipe(const char *dir);
/* Newest regular .tar.gz in dir. 0 and the full path, 1 if none, -1 if unsafe. */
int backup_newest(const char *dir, char *out, int cap);
/* Folder listing under the ROM roots. rel is "" or "SYS/subdir" with no "..". */
typedef struct { char name[160]; int is_dir; } BrowseEnt;
int browse_roots(const char **out, int max);
int browse_list(const char **roots, int nroots, const char *rel, BrowseEnt *out, int max, int *truncated);
int browse_resolve(const char **roots, int nroots, const char *rel, const char *name, char *out, int cap);
/* First directory under a ROM root: ".../Roms/GBA/disc/a.gba" -> "GBA". */
int browse_system_id(const char **roots, int nroots, const char *full, char *out, int cap);
/* depth 0 = files in dir only. Each extra level enters subfolders.
 * Imgs, media and saves are not entered. */
int dir_walk(const char *dir, int depth,
             int (*keep)(const char *name, void *ctx),
             void (*onfile)(const char *path, void *ctx), void *ctx);
int rom_name_ok(const char *name);
/* system<TAB>path for ROM files. depth 0 is the system folder only; 2 also
 * includes two subfolder levels. Imgs, media, saves, and APPS are skipped. */
int games_list(const char **roots, int nroots, int depth, FILE *out);
/* playtime.txt: longest sessions first, at most 8. Missing file returns 0. */
typedef struct { unsigned secs; unsigned launches; char rom[180]; } ActivityRow;
int activity_top(const char *path, ActivityRow *out, int max);
/* Theme files in dir, after the two built-in themes. Same order as the launcher. */
typedef struct { char id[80]; char name[64]; char name_en[64]; char accent[8]; } ThemeInfo;
int theme_list(const char *dir, ThemeInfo *out, int max);
/* fav.txt: one ROM path per line. A missing file reads as empty. */
int fav_paths_write(const char *path, const char *const *roms, int n);
int fav_paths_read(const char *path, char rows[][180], int max);
int fav_paths_rewrite(const char *path, const char *const *keep, int nkeep,
                      int (*in_library)(const char *rom, void *ctx), void *ctx);
/* Search follows the same hide and favourites-only rules as the game list. */
int search_include(int hidden, int fav_only, int favourite);
/* game-gov.txt: 0 power-save, 1 balanced, 2 performance. -1 if unset. */
int gov_lookup(const char *path, const char *rom);
int gov_set(const char *path, const char *rom, int mode);
/* game-thread.txt: 0 one thread, 1 video_threaded. -1 if unset. */
int vthread_lookup(const char *path, const char *rom);
int vthread_set(const char *path, const char *rom, int mode);
/* game-scale.txt: 0 stretch, 1 video_scale_integer. -1 if unset. */
int iscale_lookup(const char *path, const char *rom);
int iscale_set(const char *path, const char *rom, int mode);
/* game-mute.txt: 0 sound on, 1 audio_mute. -1 if unset. */
int amute_lookup(const char *path, const char *rom);
int amute_set(const char *path, const char *rom, int mode);
/* game-smooth.txt: 0 sharp pixels, 1 video_smooth. -1 if unset. */
int vsmooth_lookup(const char *path, const char *rom);
int vsmooth_set(const char *path, const char *rom, int mode);
/* game-rewind.txt: 0 off, 1 rewind_enable. -1 if unset. Not an overlay. */
int rewind_lookup(const char *path, const char *rom);
int rewind_set(const char *path, const char *rom, int mode);
/* game-ffwd.txt: 0 unlimited, 2–5 times. -1 if unset. Not an overlay. */
int ffwd_lookup(const char *path, const char *rom);
int ffwd_set(const char *path, const char *rom, int mode);
/* game-vol.txt: dB -12..12. 0 means found and returns 0. Missing returns -1. */
int gvol_lookup(const char *path, const char *rom, int *db);
int gvol_set(const char *path, const char *rom, int db);
int gvol_clear(const char *path, const char *rom);
/* game-aspect.txt: RetroArch aspect_ratio_index 0, 1, 5, or 22. -1 if unset. */
int aspect_lookup(const char *path, const char *rom);
int aspect_set(const char *path, const char *rom, int mode);
/* game-rotate.txt: video_rotation 0–3 quarter turns. -1 if unset. */
int rotate_lookup(const char *path, const char *rom);
int rotate_set(const char *path, const char *rom, int mode);
/* game-ahead.txt: 0 off, 1–4 run_ahead_frames. -1 if unset. No second instance. */
int ahead_lookup(const char *path, const char *rom);
int ahead_set(const char *path, const char *rom, int mode);
/* game-delay.txt: video_frame_delay 0–8 ms. 0 is stored. -1 if unset. */
int fdelay_lookup(const char *path, const char *rom);
int fdelay_set(const char *path, const char *rom, int mode);
/* game-asave.txt: 0 neither, 1 save, 2 load, 3 both. -1 if unset. */
int asave_lookup(const char *path, const char *rom);
int asave_set(const char *path, const char *rom, int mode);
/* game-crop.txt: 0 full frame, 1 crop overscan. -1 if unset. */
int crop_lookup(const char *path, const char *rom);
int crop_set(const char *path, const char *rom, int mode);
/* game-latency.txt: audio_latency 32, 64, 96, or 128 ms. -1 if unset. */
int latency_lookup(const char *path, const char *rom);
int latency_set(const char *path, const char *rom, int mode);
/* game-vsync.txt: 0 video_vsync off, 1 on. -1 if unset. */
int vsync_lookup(const char *path, const char *rom);
int vsync_set(const char *path, const char *rom, int mode);
/* game-audsync.txt: 0 audio_sync off, 1 on. -1 if unset. */
int audsync_lookup(const char *path, const char *rom);
int audsync_set(const char *path, const char *rom, int mode);
/* game-bfi.txt: 0 black frames off, 1 on. -1 if unset. */
int bfi_lookup(const char *path, const char *rom);
int bfi_set(const char *path, const char *rom, int mode);
/* game-rstep.txt: rewind_granularity 1, 2, 4, 6, or 8. -1 if unset. */
int rstep_lookup(const char *path, const char *rom);
int rstep_set(const char *path, const char *rom, int mode);
/* game-ffskip.txt: 0 fastforward_frameskip off, 1 on. -1 if unset. */
int ffskip_lookup(const char *path, const char *rom);
int ffskip_set(const char *path, const char *rom, int mode);
/* game-hsync.txt: 0 hard sync off, 1–3 frames. -1 if unset. */
int hsync_lookup(const char *path, const char *rom);
int hsync_set(const char *path, const char *rom, int mode);
/* game-arate.txt: audio_out_rate 44100 or 48000. -1 if unset. */
int arate_lookup(const char *path, const char *rom);
int arate_set(const char *path, const char *rom, int mode);
/* game-chain.txt: video_max_swapchain_images 2 or 3. -1 if unset. */
int chain_lookup(const char *path, const char *rom);
int chain_set(const char *path, const char *rom, int mode);
/* game-sindex.txt: 0 stay on slot, 1 advance after save. -1 if unset. */
int sindex_lookup(const char *path, const char *rom);
int sindex_set(const char *path, const char *rom, int mode);
/* game-skew.txt: hundredths 0, 2, 5, or 10. -1 if unset. */
int skew_lookup(const char *path, const char *rom);
int skew_set(const char *path, const char *rom, int mode);
/* game-sram.txt: seconds 0, 10, 30, 60, or 300. -1 if unset. */
int sram_lookup(const char *path, const char *rom);
int sram_set(const char *path, const char *rom, int mode);
/* game-vswap.txt: swap interval 1, 2, 3, or 4. -1 if unset. */
int vswap_lookup(const char *path, const char *rom);
int vswap_set(const char *path, const char *rom, int mode);
/* game-ipoll.txt: 0 early, 1 normal, 2 late. -1 if unset. */
int ipoll_lookup(const char *path, const char *rom);
int ipoll_set(const char *path, const char *rom, int mode);
/* game-rbuf.txt: rewind buffer megabytes 10, 20, 50, or 100. -1 if unset. */
int rbuf_lookup(const char *path, const char *rom);
int rbuf_set(const char *path, const char *rom, int mode);
/* game-resamp.txt: 0 sinc, 1 nearest. -1 if unset. */
int resamp_lookup(const char *path, const char *rom);
int resamp_set(const char *path, const char *rom, int mode);
/* game-mlat.txt: max frame latency 1, 2, or 3. -1 if unset. */
int mlat_lookup(const char *path, const char *rom);
int mlat_set(const char *path, const char *rom, int mode);
/* game-tper.txt: turbo period 2, 4, 6, 8, or 10 frames. -1 if unset. */
int tper_lookup(const char *path, const char *rom);
int tper_set(const char *path, const char *rom, int mode);
/* game-rctl.txt: 0 rate control off, 1 on. -1 if unset. */
int rctl_lookup(const char *path, const char *rom);
int rctl_set(const char *path, const char *rom, int mode);
/* game-fdauto.txt: 0 automatic frame delay off, 1 on. -1 if unset. */
int fdauto_lookup(const char *path, const char *rom);
int fdauto_set(const char *path, const char *rom, int mode);
/* game-tmode.txt: 0 classic, 1 single button, 2 toggle. -1 if unset. */
int tmode_lookup(const char *path, const char *rom);
int tmode_set(const char *path, const char *rom, int mode);
/* zones.c — the 22 settings time zones, index 0 is Beijing / Shanghai. */
int zone_count(void);
const char *zone_id(int i);
const char *zone_label(int i);
int zone_index(const char *id);
int zone_picked(void);
/* hidden.txt: one ROM path per line. The home list skips these. */
int hidden_has(const char *path, const char *rom);
int hidden_set(const char *path, const char *rom, int hide);
int hidden_read(const char *path, char rows[][180], int max);
void hidden_load(App *a);
/* Save states next to RetroArch: slot 0 is .state, 10 is .state.auto. */
typedef struct { int slot; long long bytes; int png; } SaveSlot;
int saves_for_stem(const char *dir, const char *stem, SaveSlot *out, int max);
int saves_for_rom(const char *dir, const char *rom, SaveSlot *out, int max);
const char *saves_dir(void);
/* Delete one slot and its thumbnail. Copy one slot onto another, thumbnail too.
 * SRAM is never touched. Paths containing ".." are rejected. */
int save_slot_path(const char *dir, const char *stem, int slot, char *out, int cap);
int save_slot_delete(const char *dir, const char *rom, int slot);
int save_slot_copy(const char *dir, const char *rom, int from, int to);
/* Multi-disc sets that have no .m3u yet. Does not delete a ROM. */
typedef struct {
    char folder[240];
    char stem[120];
    int ndisc;
    int disc_no[8];
    char file[8][160];
} M3uGroup;
int m3u_scan(const char **roots, int nroots, M3uGroup *out, int max, int *truncated);
int m3u_write(const M3uGroup *g);
/* Pick one game index from ids[]. mode 0 any, 1 never played, 2 least played. */
int pick_choose(int n, const int *ids, const unsigned char *hide,
                const uint16_t *play_count, const uint32_t *play_secs,
                int mode, unsigned seed, int *out_gi);
/* Folded-title collisions under the ROM roots. Each line is key<TAB>path. */
int dupe_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated);
/* Missing files named by .m3u, .cue, or .gdi in the same folder. */
int playlist_missing(const char *path, char missing[][80], int max);
/* Every basename a playlist names. Lines are 1 or 0, then the name.
 * 1 means a non-empty file is in the same folder. A path containing ".." is rejected. */
int playlist_tracks(const char *path, char lines[][96], int max, int *trunc);
int playlist_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated);
/* List rows whose ROM path is gone. Lines are kind<TAB>path.
 * kind is history, fav, hidden, or collection. Does not delete a ROM. */
int stale_scan(const char *config, char lines[][240], int max, int *truncated);
/* Drop one stale row. Refuses a path that is still on the card. */
int stale_drop(const char *config, const char *kind, const char *path);
/* ROMs with no Imgs/<stem>.png beside them. Does not open covers.pack.
 * A root containing ".." is rejected. */
int sidecar_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated);
/* ROM files by mtime, newest first. Each line is mtime<TAB>path.
 * This is file time, not play history. A root containing ".." is rejected. */
int added_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated);
/* game-cores.txt lines that are a plain core name and a path without "..". */
int core_overrides(const char *path, char lines[][240], int max, int *trunc);
/* Same-stem .ips or .bps beside a ROM. Lines are kind<TAB>path. The patch is not read or applied. */
int patch_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated);
/* Same-stem .cht beside a ROM. The file is not read and cheats are not enabled. */
int cheat_scan(const char **roots, int nroots, char lines[][240], int max, int *truncated);
/* BIOS the game-options page warns about. 0 = not needed, 1 = present, 2 = missing.
 * bios_report lines are id<TAB>ok or id<TAB>missing[<TAB>file]. A dir with ".." is rejected. */
const char *bios_folder(void);
int bios_status(const char *dir, const char *id);
int bios_report(const char *dir, char rows[][96], int max, int *trunc);
/* PortMaster userspace files. root is "/" on device, a temp dir in tests. */
int pm_need_count(void);
const char *pm_need_path(int i);
int pm_need_ok(const char *root, int i);
int pm_ready(const char *root);
/* Emulator runtime probing and games-card folder scaffold (src/runtime.c). */
typedef struct {
    int ready;
    int core_count;
    int has_ppsspp;
    int has_drastic;
    char root[320];
} RuntimeInfo;
int runtime_probe(const char *override_root, RuntimeInfo *out);
int runtime_core_present(const char *root, const char *core_name);
int runtime_init_dirs(const char *card_root);
int game_find_rom(App *a, const char *rom);
/* LAN status page. No authentication. POST is limited to check, clear-scan
 * and clear-catalog. seconds<=0 runs until the process is killed. */
int webdash_status(const char *config, const char *state_path, char *out, int cap);
int webdash_serve(const char *config, const char *state_path, int port, int seconds);
void history_load(App *a);
void playtime_text(App*a,int gi,char*out,int n);
void playtime_close(App*a);   /* end the session the last launch opened */
void history_push(App *a, int game);      /* on launch; saves */
void collection_load(App *a);
int  collection_create(App *a, const char *name);       /* -1: bad/duplicate/full */
int  collection_has(App *a, int idx, const char *rom);
int  collection_toggle(App *a, int idx, const char *rom); /* 1 added, 0 removed, -1 error */
Game *current_game(App *a);
System *current_system(App *a);

/* device.c — H700 hardware profile read from BaseOS /etc/baseos-release */
typedef struct {
    char target[32];
    char device[32];
    char model[64];
    int  rotation_ccw;   /* 0, 90, 180, 270 (RG28XX = 90) */
    int  has_wifi;       /* 0 on RG28XX, 1 otherwise */
    int  has_bt;         /* 0 on RG28XX, 1 otherwise */
    int  has_lid;        /* 1 on clamshells (rg35xxsp, rg34xxsp, rgsp) */
    int  led_rings;      /* 2: rgcubexx/rg40xxh, 1: rg40xxv, 0: none */
    int  has_sticks;     /* 0, 1, or 2 analogue sticks */
} DeviceProfile;
int device_load(const char *release_path, DeviceProfile *out);
const DeviceProfile *device_profile(void);
void device_reload(void);

/* disp.c / scale.c */
int disp_init(App *a);
Canvas *disp_canvas(App *a);
void disp_present(App *a);
void disp_scale_geometry(int fb_w,int fb_h,int *dw,int *dh,int *ox,int *oy);
void disp_logical_size(int fb_w,int fb_h,int rot_ccw,int *lw,int *lh);
void disp_rotate_point(int rot_ccw,int lw,int lh,int lx,int ly,int *px,int *py);
void disp_blit_canvas(const px_t *src,const px_t *prev,int blend,
                      px_t *dst,int fb_w,int fb_h,int fb_pitch,int rot_ccw);
void disp_shutdown(App *a);
int disp_check_layer(App *a);
void disp_brightness(App *a, int value);
void disp_throttle(App *a);
void tsuchi_beat(App *a);

/* screens.c: the only screen-name table (state JSON, FIFO, osctl help). */
const char *screen_name(int screen);
int screen_from_name(const char *name);   /* -1 when not remotely openable */
int screen_remote(int screen);
int screen_count(void);
int screen_id_at(int index);

/* input.c */
int input_init(App *a);
void input_poll(App *a, int timeout_ms);
void input_after_game(App *a);       /* drop what the game's buttons queued */
void input_keylog(int seconds);      /* raw evdev dump for remote diagnosis */
void ui_state_write(App *a);         /* /tmp/tsuchi.state for tsuchi-ctl / agents */
int  ui_screenshot(App *a, const char *path);
int  ui_launch_query(App *a, const char *query);
int  ui_open_app(App *a, const char *name);
int  ui_ssh_toggle(App *a);
int  ui_ssh_set_password(App *a, const char *pass);
void ui_ssh_refresh(App *a);

/* sfx.c */
int sfx_init(App *a);
void sfx_reload(App *a);   /* theme sound pack changed */
void sfx_play(App *a, const char *name);
void sfx_shutdown(App *a);

/* bt.c */
int bt_open(App *a);
int bt_scan(App *a);
int bt_connect(App *a);
int bt_pair_pin(App *a, const char *pin);
int bt_disconnect(App *a);
int bt_toggle(App *a);
int bt_busy(void);
void bt_refresh(App *a);

/* wifi.c — 0 none, 1 wpa_supplicant (BaseOS), 2 nmcli (stock firmware) */
int wifi_backend(void);
int wifi_start(App *a);                 /* background bring-up; never blocks */
int wifi_scan(App *a, char (*ssid)[64], int *sig, int *sec, int max);
int wifi_connect_saved(App *a, const char *ssid);   /* 0 ok, 1 failed, 2 not ready, -1 unknown */
int wifi_connect_psk(App *a, const char *ssid, const char *psk);
void wifi_read_ssid(App *a);

/* ui.c */
void ui_init(App *a);
void ui_open_screen(App *a, int screen);
void ui_letter_goto(App *a, const char *spec);
void ui_history_clear(App *a);
void ui_hidden_reload(App *a);
void ui_render(App *a);
void ui_tick(App *a);
void ui_key(App *a, int key, int down);
void ui_launch(App *a);
void ui_launch_game(App *a, int game_index);
void ui_launch_path(App *a, const char *rompath);
void ui_search_set(App *a, const char *q);
int ui_animating(App *a);
void ui_show_toast(App *a, const char *fmt, ...);
void ui_select_system(App *a, int idx);
void ui_move(App *a, int delta);
void ui_power_menu(App *a);
void ui_game_options(App *a);
void ui_collection_pick(App *a);
void ui_switcher(App *a);
void ui_game_info(App *a);
void ui_themes(App *a);
void ui_scrape(App *a);
void ui_quickmenu(App *a);
void ui_saveshare(App *a);
/* Agent-facing setters that go through the same path as the settings page. */
void ui_set_volume(App *a, int v);
void ui_set_theme(App *a, int n);
void ui_set_lang(App *a, int l);
void ui_set_sort(App *a, int n);
void ui_set_contrast(App *a, int on);
void ui_set_motion(App *a, int on);
void ui_settings_jump(App *a, int row);

/* sysconf.c — <config>/system.conf, shared with the power daemon and the
 * OS scripts. Order matches the key table in sysconf.c. */
enum {
    SC_INTRO, SC_BATTERY_PCT, SC_SCREEN_OFF, SC_SLEEP_AFTER, SC_OFF_AFTER_SLEEP,
    SC_POWER_SHORT, SC_CPU, SC_AB_SWAP, SC_XY_SWAP, SC_HDMI, SC_USB,
    SC_COLOR_TEMP, SC_LED, SC_LED_BRIGHT, SC_RUMBLE, SC_LED_RGB, SC_RA_MENU_BTN,
    SC_KM_A, SC_KM_B, SC_KM_X, SC_KM_Y, SC_KM_L1, SC_KM_R1, SC_KM_L2, SC_KM_R2,
    SC_KM_SELECT, SC_KM_START,
    SC_HK_MENU, SC_HK_EXIT, SC_HK_SAVE, SC_HK_LOAD, SC_HK_FF, SC_HK_FPS, SC_HK_SHOT,
    SC_SLEEP_MODE,
    SC_AUTO_SAVE, SC_AUTO_RESUME,
    SC_LARGE_TEXT,
    SC_SCAN_NESTED,
    SC_HOUR12,          /* 0 = 24-hour launcher clock, 1 = 12-hour with AM/PM */
    SC_LOW_BAT,         /* status-bar tint at or below this percent; 0 off */
    SC_UI_SOUND,        /* 1 = launcher click sounds, 0 = quiet. Not game audio */
    SC_SHOW_FILE,       /* 1 = list the file stem, 0 = cleaned title */
    SC_CONFIRM_LAUNCH,  /* 1 = ask before starting a game from the UI */
    SC_BOOT_LAST,       /* 1 = first launcher start after boot opens the last ROM */
    SC_COUNT
};
/* bootlast.c — optional boot into the last played ROM. Off unless boot_last=1. */
int boot_last_on(int value);
int boot_last_claim(const char *flag);
int boot_last_pick(const char *history, const char *hidden, char *out, int cap);
void sysconf_load(const char *config);
int  sysconf_save(const char *config);
int  sysconf_get(int key);
void sysconf_set(int key, int value);
int  sysconf_key(const char *name);
const char *sysconf_name(int key);
long sysconf_stamp(const char *config);

/* batlow.c — launcher battery tint. Not an in-game overlay. */
int battery_low_at(int level, int threshold);
/* uisound.c — launcher clicks only. 1 is on. */
int ui_sound_on(int setting);
/* dispname.c — cleaned title or the file stem. */
const char *disp_name(const char *clean, const char *raw, int show_file);
/* launchask.c — 1 asks before a UI launch. */
int launch_needs_confirm(int setting);
int launch_confirm_ask(int setting, int skip);
/* shots.c — names and mtimes in one screenshot folder. No image bytes. */
int shot_list(const char *dir, char lines[][240], int max, int *trunc);
const char *shots_folder(void);
/* counts.c — ROM files per system folder. Lines are name<TAB>count. */
int rom_counts(const char **roots, int nroots, char lines[][96], int max, int *trunc);

/* clockfmt.c — launcher clock text. Not an in-game overlay. */
int clock_format(int hour, int min, int hour12, char *out, int cap);

/* hw.c — hardware behind the settings */
enum { LB_A, LB_B, LB_X, LB_Y, LB_L1, LB_R1, LB_L2, LB_R2, LB_SELECT, LB_START, LB_COUNT };
enum { HK_MENU, HK_EXIT, HK_SAVE, HK_LOAD, HK_FF, HK_FPS, HK_SHOT, HK_COUNT };
#define HW_LED_MODES 8
#define HK_OPTS (LB_COUNT + 2)      /* MENU alone, MENU + each button, off */
const char *hw_cpu_name(int mode);
void hw_cpu_apply(int mode);
void hw_color_temp_apply(int v);
void hw_rumble(int ms);
int  hw_led_present(void);
const char *hw_led_name(int mode);
void hw_led_apply(int mode, int bright, px_t accent);
void hw_led_off(void);
int  hw_zone_count(void);
const char *hw_zone_label(int i);
const char *hw_zone_id(int i);
int  hw_zone_current(void);
int  hw_zone_set(int i);
struct tm;
int  hw_time_set(const struct tm *t);
const char *hw_lb_name(int lb);
int  hw_phys_for(int lb);
int  hw_logical_for(int phys);
const char *hw_hk_label(int h);
int  hw_hk_default(int h);
void hw_hk_value(int opt, char *out, int n);
int  hw_ra_override_write(const char *config);
void hw_usb_apply(int mode);
void hw_apply_all(App *a);

/* intro.c — opening animation */
void intro_play(App *a);
void intro_frames(App *a, const char *prefix);

/* cheevos.c — RetroAchievements configuration (mode 0600, headless) */
typedef struct {
    int enable;
    int hardcore;
    int rich_presence;
    char username[64];
    char password[96];
} CheevosCfg;
int cheevos_load(const char *config_dir, CheevosCfg *out);
int cheevos_save(const char *config_dir, const CheevosCfg *cfg);
int cheevos_write_ra_cfg(const CheevosCfg *cfg, const char *out_path);
int cheevos_status_json(const char *config_dir, char *out, int cap);

/* cheats.c — per-game RetroArch .cht reader/writer (headless) */
typedef struct {
    char desc[96];
    char code[128];
    int enabled;
} CheatEntry;
int cheat_path_for_rom(const char *rom, char *out, int cap);
int cheat_load(const char *cht_path, CheatEntry *out, int max);
int cheat_save(const char *cht_path, const CheatEntry *entries, int count);
int cheat_enabled_count(const char *cht_path, int *total_out);

/* netplay.c — LAN Netplay configuration (headless) */
typedef struct {
    int mode;            /* 0 off, 1 host, 2 client */
    int port;            /* 1024..65535, default 55435 */
    int frames;          /* 0..10 delay frames */
    int spectator;       /* 0|1 (client mode) */
    char host_ip[64];
    char nickname[48];
} NetplayCfg;
int netplay_load(const char *config_dir, NetplayCfg *out);
int netplay_save(const char *config_dir, const NetplayCfg *cfg);
int netplay_write_ra_cfg(const NetplayCfg *cfg, const char *out_path);
int netplay_status_json(const char *config_dir, char *out, int cap);

/* power.c — tsuchi --powerd */
int powerd_main(const char *config);

/* main.c */
extern App g_app;
extern char **g_argv;   /* for re-exec after a port changed the Ports folder */

/* The screen registry: one name per page, used by the state JSON, the FIFO
 * control surface and osctl. Adding a page means adding one entry here and the
 * enum value in tsuchi.h. */
#include "tsuchi.h"

#include <string.h>

typedef struct {
    int id;
    const char *name;
    const char *alias;   /* second accepted name, or NULL */
    int remote;          /* May osctl/FIFO open it without extra context? */
} ScreenDef;

static const ScreenDef SCREENS[] = {
    {SCR_HOME,       "home",      NULL,    1},
    {SCR_SETTINGS,   "settings",  NULL,    1},
    {SCR_SYSTEMS,    "systems",   NULL,    1},
    {SCR_CONFIRM,    "confirm",   NULL,    0},
    {SCR_APPS,       "apps",      NULL,    1},
    {SCR_SYSTEM,     "system",    NULL,    1},
    {SCR_NET,        "net",       NULL,    1},
    {SCR_INFO,       "info",      "about", 1},
    {SCR_SEARCH,     "search",    NULL,    1},
    {SCR_WIFIPASS,   "wifipass",  NULL,    0},
    {SCR_STORE,      "store",     NULL,    1},
    {SCR_BOOKS,      "books",     NULL,    0},
    {SCR_READER,     "reader",    NULL,    0},
    {SCR_INSTALLED,  "installed", NULL,    1},
    {SCR_BT,         "bt",        NULL,    1},
    {SCR_SSH,        "ssh",       NULL,    1},
    {SCR_KEYMAP,     "keymap",    NULL,    1},
    {SCR_HOTKEYS,    "hotkeys",   NULL,    1},
    {SCR_TIME,       "time",      NULL,    1},
    {SCR_POWER,      "power",     NULL,    1},
    {SCR_GAMEOPTS,   "gameopts",  NULL,    1},
    {SCR_COLLPICK,   "collpick",  NULL,    1},
    {SCR_AI,         "ai",        NULL,    1},
    {SCR_SETUP,      "setup",     NULL,    1},
    {SCR_SWITCHER,   "switcher",  NULL,    1},
    {SCR_GAMEINFO,   "gameinfo",  NULL,    1},
    {SCR_THEMES,     "themes",    NULL,    1},
    {SCR_SCRAPE,     "scrape",    NULL,    1},
    {SCR_QUICKMENU,  "quickmenu", NULL,    1},
    {SCR_SAVESHARE,  "saveshare", NULL,    1},
    {SCR_TASKS,      "tasks",     NULL,    1},
    {SCR_BROWSE,     "browse",    NULL,    1},
    {SCR_PM,         "pmcheck",   NULL,    1},
    {SCR_BIOS,       "bios",      NULL,    1},
    {SCR_ADDED,      "added",     NULL,    1},
    {SCR_SHOTS,      "shots",     NULL,    1},
    {SCR_HIDDEN,     "hidden",    NULL,    1},
    {SCR_LIBRARY,    "library",   NULL,    1},
    {SCR_CHEEVOS,    "cheevos",   NULL,    1},
    {SCR_CHEATS,     "cheats",    NULL,    1},
    {SCR_NETPLAY,    "netplay",   NULL,    1},
    {SCR_SAVEMGR,    "savemgr",   NULL,    1},
    {SCR_PLAYLIST,   "playlist",  NULL,    1},
    {SCR_PICK,       "pick",      NULL,    1},
    {SCR_CORES,      "cores",     NULL,    1},
};

#define SCREEN_N ((int)(sizeof(SCREENS) / sizeof(SCREENS[0])))

const char *screen_name(int screen) {
    for (int i = 0; i < SCREEN_N; i++)
        if (SCREENS[i].id == screen) return SCREENS[i].name;
    return "?";
}

int screen_from_name(const char *name) {
    if (!name) return -1;
    for (int i = 0; i < SCREEN_N; i++) {
        if (!SCREENS[i].remote) continue;
        if (!strcmp(name, SCREENS[i].name)) return SCREENS[i].id;
        if (SCREENS[i].alias && !strcmp(name, SCREENS[i].alias)) return SCREENS[i].id;
    }
    return -1;
}

int screen_remote(int screen) {
    for (int i = 0; i < SCREEN_N; i++)
        if (SCREENS[i].id == screen) return SCREENS[i].remote;
    return 0;
}

int screen_count(void) { return SCREEN_N; }

int screen_id_at(int index) {
    return index >= 0 && index < SCREEN_N ? SCREENS[index].id : -1;
}

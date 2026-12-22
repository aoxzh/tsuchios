/* <config>/system.conf: device settings shared by the launcher, the power
 * daemon (tsuchi --powerd) and the OS scripts (tsuchi-sleep, the RetroArch
 * override). Plain "key=value" lines so a shell script can read one with
 * sed and an agent can edit it over SSH; unknown keys are kept on save. */
#define _GNU_SOURCE
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct { const char *key; int def; } Key;
/* Order matches the SC_* enum in tsuchi.h. */
static const Key keys[SC_COUNT] = {
    {"intro",1},          /* opening animation on the first launch after boot */
    {"battery_pct",1},    /* show the battery percentage in the status bar */
    {"screen_off",5},     /* minutes idle before the backlight goes off, 0 never */
    {"sleep_after",15},   /* minutes idle before suspend, 0 never */
    {"off_after_sleep",0},/* hours asleep before powering off, 0 never */
    {"power_short",0},    /* short POWER press: 0 sleep, 1 power menu, 2 nothing */
    {"cpu",1},            /* 0 power saving, 1 balanced, 2 performance */
    {"ab_swap",0},        /* swap A/B (Nintendo vs Xbox layout), launcher + games */
    {"xy_swap",0},        /* swap X/Y */
    {"hdmi",1},           /* 1 switch to HDMI when a cable is plugged in, 0 never */
    {"usb",0},            /* 0 ADB debugging, 1 charge only */
    {"color_temp",0},     /* panel colour temperature -255..255 */
    {"led",1},            /* RGB lights: 0 off, 1 theme colour, 2.. presets */
    {"led_bright",128},   /* 0..255 */
    {"rumble",1},         /* short buzz on sleep/wake/menu */
    {"led_rgb",0xE58A5C}, /* the resolved light colour (theme accent), for the daemon */
    /* RetroArch joypad index of MENU. BaseOS documents the MENU key as
     * BTN_MODE, index 12 in code order; `tsuchi --keylog` on the device
     * confirms it, and this key fixes it without a rebuild. */
    {"ra_menu_btn",12},
    /* button mapping: physical button (stock layout 0=A..9=START) driving
     * each logical one; identity by default (hw.c) */
    {"km_a",0},{"km_b",1},{"km_x",2},{"km_y",3},{"km_l1",4},{"km_r1",5},
    {"km_l2",6},{"km_r2",7},{"km_select",8},{"km_start",9},
    /* in-game hotkeys, MENU + button (hw.c: 0 MENU alone, 1+n button n,
     * 11 off). Defaults follow the stock firmware's table. */
    {"hk_menu",0},{"hk_exit",1+9},{"hk_save",1+5},{"hk_load",1+4},
    {"hk_ff",1+7},{"hk_fps",1+3},{"hk_shot",1+6},
    /* sleep: 0 standby (screen, lights and game off, Wi-Fi and SSH stay up,
     * so an agent can still reach the device), 1 suspend to RAM (saves the
     * most battery, nothing answers until POWER) */
    {"sleep_mode",0},
    /* quick resume (GarlicOS/MinUI/NextUI style): save a per-game .state.auto
     * when the emulator exits, and optionally load it on the next launch. */
    {"auto_save",1},
    {"auto_resume",0},
    /* accessibility: render all text 15% larger (layout stays put) */
    {"large_text",0},
    /* 1 = also index ROMs in subfolders of each system (depth 2). Off keeps
     * the fast one-level scan. Takes effect on the next library scan. */
    {"scan_nested",0},
    /* 0 = 24-hour clock in the launcher, 1 = 12-hour with AM/PM.
     * The game screen is unchanged. */
    {"hour12",0},
    /* Tint the launcher battery icon at or below this percent. 0 is off.
     * The game screen is unchanged. */
    {"low_bat",15},
    /* 1 plays launcher nav/confirm/back/error clicks. 0 is quiet.
     * Game audio is unchanged. */
    {"ui_sound",1},
    /* 0 shows the cleaned title. 1 shows the file stem. */
    {"show_file",0},
    /* 1 asks before a game starts from the UI. 0 starts immediately.
     * osctl launch skips the question. */
    {"confirm_launch",0},
    /* 1 = the first launcher start after boot opens the last played ROM.
     * 0 keeps the fast boot into the launcher. A frontend restart does not
     * launch again: the claim file is on tmpfs and cleared by the reboot. */
    {"boot_last",0},
};

static int vals[SC_COUNT];
static char extra[2048];          /* lines we do not know, written back as-is */
static char conf_path[512];

static void set_path(const char *config){ snprintf(conf_path,sizeof(conf_path),"%s/system.conf",config); }

int sysconf_key(const char *name){
    for(int i=0;i<SC_COUNT;i++) if(!strcmp(keys[i].key,name)) return i;
    return -1;
}
const char *sysconf_name(int k){ return k>=0&&k<SC_COUNT?keys[k].key:"?"; }

void sysconf_load(const char *config){
    set_path(config);
    for(int i=0;i<SC_COUNT;i++) vals[i]=keys[i].def;
    extra[0]=0;
    FILE *f=fopen(conf_path,"r"); if(!f) return;
    char line[256];
    while(fgets(line,sizeof(line),f)){
        char *nl=strpbrk(line,"\r\n"); if(nl)*nl=0;
        char *eq=strchr(line,'=');
        if(line[0]=='#'||!eq){ continue; }
        *eq=0; int k=sysconf_key(line);
        if(k>=0) vals[k]=atoi(eq+1);
        else if(strlen(extra)+strlen(line)+strlen(eq+1)+3<sizeof(extra)){
            strcat(extra,line); strcat(extra,"="); strcat(extra,eq+1); strcat(extra,"\n");
        }
    }
    fclose(f);
}
int sysconf_get(int k){ return k>=0&&k<SC_COUNT?vals[k]:0; }
void sysconf_set(int k,int v){ if(k>=0&&k<SC_COUNT) vals[k]=v; }

int sysconf_save(const char *config){
    set_path(config);
    char tmp[520]; snprintf(tmp,sizeof(tmp),"%s.tmp",conf_path);
    FILE *f=fopen(tmp,"w"); if(!f) return -1;
    fprintf(f,"# TsuchiOS device settings (written by the launcher; safe to edit)\n");
    for(int i=0;i<SC_COUNT;i++) fprintf(f,"%s=%d\n",keys[i].key,vals[i]);
    fputs(extra,f);
    fclose(f);
    return rename(tmp,conf_path);
}
/* mtime of the file, so the daemon can pick up the launcher's changes. */
long sysconf_stamp(const char *config){
    set_path(config); struct stat st;
    return stat(conf_path,&st)==0?(long)st.st_mtime:0;
}

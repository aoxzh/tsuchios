#define _GNU_SOURCE
#include "tsuchi.h"
#include "paths.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <signal.h>
#include <errno.h>
#include <pthread.h>

struct ion_allocation_data { size_t len, align; unsigned int heap_id_mask, flags; int handle; };
struct ion_fd_data { int handle, fd; };
#define ION_IOC_ALLOC _IOWR('I',0,struct ion_allocation_data)
#define ION_IOC_SHARE _IOWR('I',4,struct ion_fd_data)
static int ion_shot_alloc(size_t len,int *outfd,void **outp){
    int ifd=open("/dev/ion",O_RDWR); if(ifd<0){perror("ion");return -1;}
    struct ion_allocation_data ad; memset(&ad,0,sizeof(ad));
    ad.len=len; ad.align=4096; ad.heap_id_mask=1; ad.flags=3; ad.handle=-1;
    if(ioctl(ifd,ION_IOC_ALLOC,&ad)){perror("ion alloc");close(ifd);return -1;}
    struct ion_fd_data f; f.handle=ad.handle; f.fd=-1;
    if(ioctl(ifd,ION_IOC_SHARE,&f)){perror("ion share");close(ifd);return -1;}
    close(ifd);
    void *p=mmap(NULL,len,PROT_READ|PROT_WRITE,MAP_SHARED,f.fd,0);
    if(p==MAP_FAILED){perror("ion mmap");close(f.fd);return -1;}
    *outfd=f.fd; *outp=p; return 0;
}
App g_app;

static void *heartbeat_thread(void *arg){
    App*a=(App*)arg;
    for(;;){ tsuchi_beat(a); usleep(500000); }
    return NULL;
}

static void usage(const char *p){
    fprintf(stderr,"usage: %s [--shot out.bmp] [--theme 0|1] [--icons 0-3] [--sys N] [--pos N] [--screen home|settings|systems|confirm|ai]\n",p);
    fprintf(stderr,"       %s --bench N | --cards N | --search-debug --query TEXT\n",p);
    fprintf(stderr,"       %s --keytest | --keylog [seconds] | --wifitest | --fifo-test [seconds]\n",p);
    fprintf(stderr,"       %s --collection-list | --collection-add NAME | --collection-toggle NAME ROM | --collection-remove NAME ROM\n",p);
    fprintf(stderr,"       %s --games     list ROMs under the ROM roots, two subfolders deep\n",p);
    fprintf(stderr,"       %s --activity [playtime.txt]   longest sessions: seconds, launches, rom\n",p);
    fprintf(stderr,"       %s --themes [dir]   theme index, id, name, English name, accent\n",p);
    fprintf(stderr,"       %s --gov-get FILE ROM | --gov-set FILE ROM 0|1|2 | --gov-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --vthread-get FILE ROM | --vthread-set FILE ROM 0|1 | --vthread-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --iscale-get FILE ROM | --iscale-set FILE ROM 0|1 | --iscale-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --amute-get FILE ROM | --amute-set FILE ROM 0|1 | --amute-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --vsmooth-get FILE ROM | --vsmooth-set FILE ROM 0|1 | --vsmooth-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --zones            the 22 time zones, and which one is current\n",p);
    fprintf(stderr,"       %s --rewind-get FILE ROM | --rewind-set FILE ROM 0|1 | --rewind-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --ffwd-get FILE ROM | --ffwd-set FILE ROM 0|2|3|4|5 | --ffwd-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --gvol-get FILE ROM | --gvol-set FILE ROM -12..12 | --gvol-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --aspect-get FILE ROM | --aspect-set FILE ROM 0|1|5|22 | --aspect-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --rotate-get FILE ROM | --rotate-set FILE ROM 0|1|2|3 | --rotate-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --ahead-get FILE ROM | --ahead-set FILE ROM 0|1|2|3|4 | --ahead-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --fdelay-get FILE ROM | --fdelay-set FILE ROM 0..8 | --fdelay-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --asave-get FILE ROM | --asave-set FILE ROM 0|1|2|3 | --asave-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --crop-get FILE ROM | --crop-set FILE ROM 0|1 | --crop-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --latency-get FILE ROM | --latency-set FILE ROM 32|64|96|128 | --latency-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --vsync-get FILE ROM | --vsync-set FILE ROM 0|1 | --vsync-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --audsync-get FILE ROM | --audsync-set FILE ROM 0|1 | --audsync-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --bfi-get FILE ROM | --bfi-set FILE ROM 0|1 | --bfi-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --rstep-get FILE ROM | --rstep-set FILE ROM 1|2|4|6|8 | --rstep-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --ffskip-get FILE ROM | --ffskip-set FILE ROM 0|1 | --ffskip-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --hsync-get FILE ROM | --hsync-set FILE ROM 0|1|2|3 | --hsync-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --arate-get FILE ROM | --arate-set FILE ROM 44100|48000 | --arate-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --chain-get FILE ROM | --chain-set FILE ROM 2|3 | --chain-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --sindex-get FILE ROM | --sindex-set FILE ROM 0|1 | --sindex-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --skew-get FILE ROM | --skew-set FILE ROM 0|2|5|10 | --skew-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --sram-get FILE ROM | --sram-set FILE ROM 0|10|30|60|300 | --sram-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --vswap-get FILE ROM | --vswap-set FILE ROM 1|2|3|4 | --vswap-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --ipoll-get FILE ROM | --ipoll-set FILE ROM 0|1|2 | --ipoll-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --rbuf-get FILE ROM | --rbuf-set FILE ROM 10|20|50|100 | --rbuf-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --resamp-get FILE ROM | --resamp-set FILE ROM 0|1 | --resamp-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --mlat-get FILE ROM | --mlat-set FILE ROM 1|2|3 | --mlat-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --tper-get FILE ROM | --tper-set FILE ROM 2|4|6|8|10 | --tper-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --rctl-get FILE ROM | --rctl-set FILE ROM 0|1 | --rctl-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --fdauto-get FILE ROM | --fdauto-set FILE ROM 0|1 | --fdauto-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --tmode-get FILE ROM | --tmode-set FILE ROM 0|1|2 | --tmode-clear FILE ROM\n",p);
    fprintf(stderr,"       %s --hide-list FILE | --hide-add FILE ROM | --hide-remove FILE ROM\n",p);
    fprintf(stderr,"       %s --saves DIR ROM    list save slots: slot, bytes, thumbnail\n",p);
    fprintf(stderr,"       %s --saves-del DIR ROM SLOT   delete one save slot and its thumbnail\n",p);
    fprintf(stderr,"       %s --saves-copy DIR ROM FROM TO   copy one save slot onto another\n",p);
    fprintf(stderr,"       %s --m3u              multi-disc sets that have no .m3u yet\n",p);
    fprintf(stderr,"       %s --m3u-make FOLDER STEM   write FOLDER/STEM.m3u for one scanned set\n",p);
    fprintf(stderr,"       %s --dupes            folded titles that belong to more than one ROM\n",p);
    fprintf(stderr,"       %s --missing          playlist entries whose files are not in the same folder\n",p);
    fprintf(stderr,"       %s --stale            list rows whose ROM path is gone\n",p);
    fprintf(stderr,"       %s --geometry W H     letterbox square for a framebuffer; does not switch HDMI\n",p);
    fprintf(stderr,"       %s --bios             BIOS files the game-options page warns about\n",p);
    fprintf(stderr,"       %s --sidecar          ROMs with no Imgs/<stem>.png beside them\n",p);
    fprintf(stderr,"       %s --added            ROMs by file time, newest first\n",p);
    fprintf(stderr,"       %s --overrides FILE   per-game cores from game-cores.txt\n",p);
    fprintf(stderr,"       %s --patches          .ips/.bps beside a ROM; does not apply them\n",p);
    fprintf(stderr,"       %s --cheats           .cht beside a ROM; does not read or enable it\n",p);
    fprintf(stderr,"       %s --tracks FILE      names inside one m3u, cue, or gdi\n",p);
    fprintf(stderr,"       %s --shots DIR        screenshot names, newest first; no image bytes\n",p);
    fprintf(stderr,"       %s --counts           ROM files per system folder\n",p);
}
static int dir_ok(const char *p){ struct stat st; return p&&*p&&stat(p,&st)==0&&S_ISDIR(st.st_mode); }
/* The launcher has to find its assets on several possible layouts: the stock
 * firmware, BaseOS frontend cards, a USB test drive... */
static const char *resolve_assets(void){
    const char *e=getenv("TSUCHI_ASSETS");
    if(e&&dir_ok(e)) return e;
    static const char *cand[]={"/mnt/sdcard/tsuchi","/mnt/mmc/tsuchi","/mnt/tf2/tsuchi",
                               "/mnt/system/tsuchi","/mnt/tf1/tsuchi",
                               "/data/tsuchi","/userdata/tsuchi","/mnt/data/tsuchi",NULL};
    for(int i=0;cand[i];i++) if(dir_ok(cand[i])) return cand[i];
    return "/mnt/sdcard/tsuchi";
}
static const char *resolve_config(void){
    const char *e=getenv("TSUCHI_CONFIG");
    if(e) return e;
    static char pick[256];
    /* /data is BaseOS's persistent ext4 partition; /mnt/data is only a
     * directory on the OS rootfs (lost on an OS update), so prefer /data. */
    static const char *cand[]={"/data/tsuchi","/mnt/data/tsuchi","/userdata/tsuchi",
                               "/var/lib/tsuchi","/tmp/tsuchi",NULL};
    for(int i=0;cand[i];i++){
        if(mkdir(cand[i],0755)!=0 && errno!=EEXIST) continue;
        if(access(cand[i],W_OK)==0){ snprintf(pick,sizeof(pick),"%s",cand[i]); return pick; }
    }
    return "/tmp";
}
char **g_argv;
int main(int argc,char**argv){
    g_argv=argv;
    App*a=&g_app; memset(a,0,sizeof(*a));
    a->coll_mode=-1;   /* 0 would mean "collection 0" once collections load */
    /* stdout is a log file when the launcher starts us. Unbuffered writes mean
     * a crash (SIGSEGV on the first frame, say) still leaves the lines that
     * came before it; block buffering used to swallow the whole startup log and
     * leave nothing to debug with. */
    setvbuf(stdout,NULL,_IOLBF,0);
    a->disp_fd=-1; a->ion_fd=-1; a->fb_fd=-1; a->pack_fd=-1; a->input_fd=-1; a->running=1;
    const char *shot=NULL; int arg_recent=0, arg_sort=-1, arg_lang=-1, arg_icons=-1, arg_theme=-1,arg_sys=-1,arg_pos=-1,seconds=-1,fifo_test=0,shot_stride=SCREEN_W,shot_ion=0,cards=0,search_debug=0,bench=0,keytest=0,wifitest=0,keylog=0,keylog_sec=15; const char *screen=NULL; const char *query=NULL;
    const char *assets=resolve_assets(); const char *config=resolve_config();
    const char *intro_out=NULL;
    const char *ra_cmd=NULL;
    const char *ss_dir=NULL,*ss_in=NULL,*ss_host=NULL,*ss_file=NULL;
    int ss_port=0,ss_seconds=0;
    int coll_list=0,coll_toggle=0,coll_remove=0; const char *coll_name_arg=NULL,*coll_rom_arg=NULL;
    int task_mode=0; const char *task_arg=NULL;
    int games_mode=0;
    int activity_mode=0; const char *activity_path=NULL;
    int themes_mode=0; const char *themes_dir=NULL;
    int gov_op=0; const char *gov_file=NULL,*gov_rom=NULL; int gov_mode_n=-1;
    int vt_op=0; const char *vt_file=NULL,*vt_rom=NULL; int vt_mode_n=-1;
    int sc_op=0; const char *sc_file=NULL,*sc_rom=NULL; int sc_mode_n=-1;
    int mu_op=0; const char *mu_file=NULL,*mu_rom=NULL; int mu_mode_n=-1;
    int sm_op=0; const char *sm_file=NULL,*sm_rom=NULL; int sm_mode_n=-1;
    int zones_mode=0;
    int rw_op=0; const char *rw_file=NULL,*rw_rom=NULL; int rw_mode_n=-1;
    int ff_op=0; const char *ff_file=NULL,*ff_rom=NULL; int ff_mode_n=-1;
    int gv_op=0; const char *gv_file=NULL,*gv_rom=NULL; int gv_db=-1;
    int as_op=0; const char *as_file=NULL,*as_rom=NULL; int as_mode_n=-1;
    int rot_op=0; const char *rot_file=NULL,*rot_rom=NULL; int rot_mode_n=-1;
    int ah_op=0; const char *ah_file=NULL,*ah_rom=NULL; int ah_mode_n=-1;
    int dl_op=0; const char *dl_file=NULL,*dl_rom=NULL; int dl_mode_n=-1;
    int av_op=0; const char *av_file=NULL,*av_rom=NULL; int av_mode_n=-1;
    int cr_op=0; const char *cr_file=NULL,*cr_rom=NULL; int cr_mode_n=-1;
    int ly_op=0; const char *ly_file=NULL,*ly_rom=NULL; int ly_mode_n=-1;
    int vy_op=0; const char *vy_file=NULL,*vy_rom=NULL; int vy_mode_n=-1;
    int au_op=0; const char *au_file=NULL,*au_rom=NULL; int au_mode_n=-1;
    int bf_op=0; const char *bf_file=NULL,*bf_rom=NULL; int bf_mode_n=-1;
    int rs_op=0; const char *rs_file=NULL,*rs_rom=NULL; int rs_mode_n=-1;
    int fk_op=0; const char *fk_file=NULL,*fk_rom=NULL; int fk_mode_n=-1;
    int hs_op=0; const char *hs_file=NULL,*hs_rom=NULL; int hs_mode_n=-1;
    int rt_op=0; const char *rt_file=NULL,*rt_rom=NULL; int rt_mode_n=-1;
    int cn_op=0; const char *cn_file=NULL,*cn_rom=NULL; int cn_mode_n=-1;
    int si_op=0; const char *si_file=NULL,*si_rom=NULL; int si_mode_n=-1;
    int sk_op=0; const char *sk_file=NULL,*sk_rom=NULL; int sk_mode_n=-1;
    int sr_op=0; const char *sr_file=NULL,*sr_rom=NULL; int sr_mode_n=-1;
    int sw_op=0; const char *sw_file=NULL,*sw_rom=NULL; int sw_mode_n=-1;
    int pl_op=0; const char *pl_file=NULL,*pl_rom=NULL; int pl_mode_n=-1;
    int rb_op=0; const char *rb_file=NULL,*rb_rom=NULL; int rb_mode_n=-1;
    int rm_op=0; const char *rm_file=NULL,*rm_rom=NULL; int rm_mode_n=-1;
    int ml_op=0; const char *ml_file=NULL,*ml_rom=NULL; int ml_mode_n=-1;
    int tp_op=0; const char *tp_file=NULL,*tp_rom=NULL; int tp_mode_n=-1;
    int rc_op=0; const char *rc_file=NULL,*rc_rom=NULL; int rc_mode_n=-1;
    int fa_op=0; const char *fa_file=NULL,*fa_rom=NULL; int fa_mode_n=-1;
    int tm_op=0; const char *tm_file=NULL,*tm_rom=NULL; int tm_mode_n=-1;
    int hide_op=0; const char *hide_file=NULL,*hide_rom=NULL;
    int saves_mode=0; const char *saves_path=NULL,*saves_rom=NULL;
    int saves_del=0, saves_copy=0, saves_slot=0, saves_from=0, saves_to=0;
    int m3u_mode=0, m3u_make=0; const char *m3u_folder=NULL, *m3u_stem=NULL;
    int dupes_mode=0;
    int missing_mode=0;
    int stale_mode=0;
    int geom_mode=0, geom_w=0, geom_h=0;
    int bios_mode=0;
    int side_mode=0;
    int added_mode=0;
    int ov_mode=0; const char *ov_file=NULL;
    int patch_mode=0;
    int cheat_mode=0;
    int tracks_mode=0; const char *tracks_file=NULL;
    int shots_mode=0; const char *shots_dir_arg=NULL;
    int counts_mode=0;
    int web_mode=0, web_port=8765, web_seconds=0; const char *web_state=NULL;
    for(int i=1;i<argc;i++){
        /* multi-call: the power daemon is this binary too (launch_frontend.sh) */
        /* agents / scripts: tsuchi [--config DIR] --get | --set key=value ...
         * Same file and same side effects as the settings page. */
        if(!strcmp(argv[i],"--get")||!strcmp(argv[i],"--set")){
            for(int j=1;j+1<argc;j++) if(!strcmp(argv[j],"--config")) config=argv[j+1];
            mkdir(config,0755); sysconf_load(config);
            int rc=0, changed=0;
            for(int j=i;j<argc;j++){
                if(strcmp(argv[j],"--set")||j+1>=argc) continue;
                char kv[128]; snprintf(kv,sizeof(kv),"%s",argv[++j]);
                char *eq=strchr(kv,'='); int k=-1;
                if(eq){ *eq=0; k=sysconf_key(kv); }
                if(k<0){ fprintf(stderr,"unknown setting: %s\n",kv); rc=2; continue; }
                sysconf_set(k,atoi(eq+1)); changed=1;
            }
            if(changed&&!getenv("TSUCHI_NO_HW")){
                hw_cpu_apply(sysconf_get(SC_CPU)); hw_color_temp_apply(sysconf_get(SC_COLOR_TEMP));
                hw_led_apply(sysconf_get(SC_LED),sysconf_get(SC_LED_BRIGHT),(px_t)sysconf_get(SC_LED_RGB));
                hw_usb_apply(sysconf_get(SC_USB)); }
            if(changed){ sysconf_save(config); hw_ra_override_write(config);
                FILE*pf=fopen(TS_POWERD_PID,"r"); int pid=0; if(pf){ if(fscanf(pf,"%d",&pid)!=1)pid=0; fclose(pf); }
                if(pid>0) kill(pid,SIGHUP); }
            printf("{");
            for(int k=0;k<SC_COUNT;k++) printf("%s\"%s\":%d",k?",":"",sysconf_name(k),sysconf_get(k));
            printf("}\n");
            return rc;
        }
        if(!strcmp(argv[i],"--powerd")){ for(int j=i+1;j+1<argc;j++) if(!strcmp(argv[j],"--config")) config=argv[j+1];
            mkdir(config,0755); sysconf_load(config); return powerd_main(config); }
        if(!strcmp(argv[i],"--shot")&&i+1<argc)shot=argv[++i];
        else if(!strcmp(argv[i],"--theme")&&i+1<argc)arg_theme=atoi(argv[++i]);
        else if(!strcmp(argv[i],"--icons")&&i+1<argc)arg_icons=atoi(argv[++i]);
        else if(!strcmp(argv[i],"--recent"))arg_recent=1;
        else if(!strcmp(argv[i],"--sort")&&i+1<argc)arg_sort=atoi(argv[++i]);
        else if(!strcmp(argv[i],"--lang")&&i+1<argc)arg_lang=atoi(argv[++i]);
        else if(!strcmp(argv[i],"--sys")&&i+1<argc)arg_sys=atoi(argv[++i]);
        else if(!strcmp(argv[i],"--pos")&&i+1<argc)arg_pos=atoi(argv[++i]);
        else if(!strcmp(argv[i],"--screen")&&i+1<argc)screen=argv[++i];
        else if(!strcmp(argv[i],"--query")&&i+1<argc)query=argv[++i];
        /* collections for agents: list, create, toggle one ROM */
        else if(!strcmp(argv[i],"--collection-list"))coll_list=1;
        else if(!strcmp(argv[i],"--collection-add")&&i+1<argc)coll_name_arg=argv[++i];
        else if(!strcmp(argv[i],"--collection-toggle")&&i+2<argc){ coll_toggle=1; coll_name_arg=argv[++i]; coll_rom_arg=argv[++i]; }
        else if(!strcmp(argv[i],"--collection-remove")&&i+2<argc){ coll_remove=1; coll_name_arg=argv[++i]; coll_rom_arg=argv[++i]; }
        else if(!strcmp(argv[i],"--task")&&i+1<argc){ task_mode=1; task_arg=argv[++i]; }
        else if(!strcmp(argv[i],"--games")) games_mode=1;
        else if(!strcmp(argv[i],"--activity")){
            activity_mode=1;
            if(i+1<argc&&argv[i+1][0]!='-') activity_path=argv[++i];
        }
        else if(!strcmp(argv[i],"--themes")){
            themes_mode=1;
            if(i+1<argc&&argv[i+1][0]!='-') themes_dir=argv[++i];
        }
        else if(!strcmp(argv[i],"--gov-get")&&i+2<argc){ gov_op=1; gov_file=argv[++i]; gov_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--gov-set")&&i+3<argc){ gov_op=2; gov_file=argv[++i]; gov_rom=argv[++i]; gov_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--gov-clear")&&i+2<argc){ gov_op=3; gov_file=argv[++i]; gov_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--vthread-get")&&i+2<argc){ vt_op=1; vt_file=argv[++i]; vt_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--vthread-set")&&i+3<argc){ vt_op=2; vt_file=argv[++i]; vt_rom=argv[++i]; vt_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--vthread-clear")&&i+2<argc){ vt_op=3; vt_file=argv[++i]; vt_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--iscale-get")&&i+2<argc){ sc_op=1; sc_file=argv[++i]; sc_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--iscale-set")&&i+3<argc){ sc_op=2; sc_file=argv[++i]; sc_rom=argv[++i]; sc_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--iscale-clear")&&i+2<argc){ sc_op=3; sc_file=argv[++i]; sc_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--amute-get")&&i+2<argc){ mu_op=1; mu_file=argv[++i]; mu_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--amute-set")&&i+3<argc){ mu_op=2; mu_file=argv[++i]; mu_rom=argv[++i]; mu_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--amute-clear")&&i+2<argc){ mu_op=3; mu_file=argv[++i]; mu_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--vsmooth-get")&&i+2<argc){ sm_op=1; sm_file=argv[++i]; sm_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--vsmooth-set")&&i+3<argc){ sm_op=2; sm_file=argv[++i]; sm_rom=argv[++i]; sm_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--vsmooth-clear")&&i+2<argc){ sm_op=3; sm_file=argv[++i]; sm_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--zones")) zones_mode=1;
        else if(!strcmp(argv[i],"--rewind-get")&&i+2<argc){ rw_op=1; rw_file=argv[++i]; rw_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--rewind-set")&&i+3<argc){ rw_op=2; rw_file=argv[++i]; rw_rom=argv[++i]; rw_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--rewind-clear")&&i+2<argc){ rw_op=3; rw_file=argv[++i]; rw_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--ffwd-get")&&i+2<argc){ ff_op=1; ff_file=argv[++i]; ff_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--ffwd-set")&&i+3<argc){ ff_op=2; ff_file=argv[++i]; ff_rom=argv[++i]; ff_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--ffwd-clear")&&i+2<argc){ ff_op=3; ff_file=argv[++i]; ff_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--gvol-get")&&i+2<argc){ gv_op=1; gv_file=argv[++i]; gv_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--gvol-set")&&i+3<argc){ gv_op=2; gv_file=argv[++i]; gv_rom=argv[++i]; gv_db=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--gvol-clear")&&i+2<argc){ gv_op=3; gv_file=argv[++i]; gv_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--aspect-get")&&i+2<argc){ as_op=1; as_file=argv[++i]; as_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--aspect-set")&&i+3<argc){ as_op=2; as_file=argv[++i]; as_rom=argv[++i]; as_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--aspect-clear")&&i+2<argc){ as_op=3; as_file=argv[++i]; as_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--rotate-get")&&i+2<argc){ rot_op=1; rot_file=argv[++i]; rot_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--rotate-set")&&i+3<argc){ rot_op=2; rot_file=argv[++i]; rot_rom=argv[++i]; rot_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--rotate-clear")&&i+2<argc){ rot_op=3; rot_file=argv[++i]; rot_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--ahead-get")&&i+2<argc){ ah_op=1; ah_file=argv[++i]; ah_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--ahead-set")&&i+3<argc){ ah_op=2; ah_file=argv[++i]; ah_rom=argv[++i]; ah_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--ahead-clear")&&i+2<argc){ ah_op=3; ah_file=argv[++i]; ah_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--fdelay-get")&&i+2<argc){ dl_op=1; dl_file=argv[++i]; dl_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--fdelay-set")&&i+3<argc){ dl_op=2; dl_file=argv[++i]; dl_rom=argv[++i]; dl_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--fdelay-clear")&&i+2<argc){ dl_op=3; dl_file=argv[++i]; dl_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--asave-get")&&i+2<argc){ av_op=1; av_file=argv[++i]; av_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--asave-set")&&i+3<argc){ av_op=2; av_file=argv[++i]; av_rom=argv[++i]; av_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--asave-clear")&&i+2<argc){ av_op=3; av_file=argv[++i]; av_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--crop-get")&&i+2<argc){ cr_op=1; cr_file=argv[++i]; cr_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--crop-set")&&i+3<argc){ cr_op=2; cr_file=argv[++i]; cr_rom=argv[++i]; cr_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--crop-clear")&&i+2<argc){ cr_op=3; cr_file=argv[++i]; cr_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--latency-get")&&i+2<argc){ ly_op=1; ly_file=argv[++i]; ly_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--latency-set")&&i+3<argc){ ly_op=2; ly_file=argv[++i]; ly_rom=argv[++i]; ly_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--latency-clear")&&i+2<argc){ ly_op=3; ly_file=argv[++i]; ly_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--vsync-get")&&i+2<argc){ vy_op=1; vy_file=argv[++i]; vy_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--vsync-set")&&i+3<argc){ vy_op=2; vy_file=argv[++i]; vy_rom=argv[++i]; vy_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--vsync-clear")&&i+2<argc){ vy_op=3; vy_file=argv[++i]; vy_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--audsync-get")&&i+2<argc){ au_op=1; au_file=argv[++i]; au_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--audsync-set")&&i+3<argc){ au_op=2; au_file=argv[++i]; au_rom=argv[++i]; au_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--audsync-clear")&&i+2<argc){ au_op=3; au_file=argv[++i]; au_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--bfi-get")&&i+2<argc){ bf_op=1; bf_file=argv[++i]; bf_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--bfi-set")&&i+3<argc){ bf_op=2; bf_file=argv[++i]; bf_rom=argv[++i]; bf_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--bfi-clear")&&i+2<argc){ bf_op=3; bf_file=argv[++i]; bf_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--rstep-get")&&i+2<argc){ rs_op=1; rs_file=argv[++i]; rs_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--rstep-set")&&i+3<argc){ rs_op=2; rs_file=argv[++i]; rs_rom=argv[++i]; rs_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--rstep-clear")&&i+2<argc){ rs_op=3; rs_file=argv[++i]; rs_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--ffskip-get")&&i+2<argc){ fk_op=1; fk_file=argv[++i]; fk_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--ffskip-set")&&i+3<argc){ fk_op=2; fk_file=argv[++i]; fk_rom=argv[++i]; fk_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--ffskip-clear")&&i+2<argc){ fk_op=3; fk_file=argv[++i]; fk_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--hsync-get")&&i+2<argc){ hs_op=1; hs_file=argv[++i]; hs_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--hsync-set")&&i+3<argc){ hs_op=2; hs_file=argv[++i]; hs_rom=argv[++i]; hs_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--hsync-clear")&&i+2<argc){ hs_op=3; hs_file=argv[++i]; hs_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--arate-get")&&i+2<argc){ rt_op=1; rt_file=argv[++i]; rt_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--arate-set")&&i+3<argc){ rt_op=2; rt_file=argv[++i]; rt_rom=argv[++i]; rt_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--arate-clear")&&i+2<argc){ rt_op=3; rt_file=argv[++i]; rt_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--chain-get")&&i+2<argc){ cn_op=1; cn_file=argv[++i]; cn_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--chain-set")&&i+3<argc){ cn_op=2; cn_file=argv[++i]; cn_rom=argv[++i]; cn_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--chain-clear")&&i+2<argc){ cn_op=3; cn_file=argv[++i]; cn_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--sindex-get")&&i+2<argc){ si_op=1; si_file=argv[++i]; si_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--sindex-set")&&i+3<argc){ si_op=2; si_file=argv[++i]; si_rom=argv[++i]; si_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--sindex-clear")&&i+2<argc){ si_op=3; si_file=argv[++i]; si_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--skew-get")&&i+2<argc){ sk_op=1; sk_file=argv[++i]; sk_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--skew-set")&&i+3<argc){ sk_op=2; sk_file=argv[++i]; sk_rom=argv[++i]; sk_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--skew-clear")&&i+2<argc){ sk_op=3; sk_file=argv[++i]; sk_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--sram-get")&&i+2<argc){ sr_op=1; sr_file=argv[++i]; sr_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--sram-set")&&i+3<argc){ sr_op=2; sr_file=argv[++i]; sr_rom=argv[++i]; sr_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--sram-clear")&&i+2<argc){ sr_op=3; sr_file=argv[++i]; sr_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--vswap-get")&&i+2<argc){ sw_op=1; sw_file=argv[++i]; sw_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--vswap-set")&&i+3<argc){ sw_op=2; sw_file=argv[++i]; sw_rom=argv[++i]; sw_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--vswap-clear")&&i+2<argc){ sw_op=3; sw_file=argv[++i]; sw_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--ipoll-get")&&i+2<argc){ pl_op=1; pl_file=argv[++i]; pl_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--ipoll-set")&&i+3<argc){ pl_op=2; pl_file=argv[++i]; pl_rom=argv[++i]; pl_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--ipoll-clear")&&i+2<argc){ pl_op=3; pl_file=argv[++i]; pl_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--rbuf-get")&&i+2<argc){ rb_op=1; rb_file=argv[++i]; rb_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--rbuf-set")&&i+3<argc){ rb_op=2; rb_file=argv[++i]; rb_rom=argv[++i]; rb_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--rbuf-clear")&&i+2<argc){ rb_op=3; rb_file=argv[++i]; rb_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--resamp-get")&&i+2<argc){ rm_op=1; rm_file=argv[++i]; rm_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--resamp-set")&&i+3<argc){ rm_op=2; rm_file=argv[++i]; rm_rom=argv[++i]; rm_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--resamp-clear")&&i+2<argc){ rm_op=3; rm_file=argv[++i]; rm_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--mlat-get")&&i+2<argc){ ml_op=1; ml_file=argv[++i]; ml_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--mlat-set")&&i+3<argc){ ml_op=2; ml_file=argv[++i]; ml_rom=argv[++i]; ml_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--mlat-clear")&&i+2<argc){ ml_op=3; ml_file=argv[++i]; ml_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--tper-get")&&i+2<argc){ tp_op=1; tp_file=argv[++i]; tp_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--tper-set")&&i+3<argc){ tp_op=2; tp_file=argv[++i]; tp_rom=argv[++i]; tp_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--tper-clear")&&i+2<argc){ tp_op=3; tp_file=argv[++i]; tp_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--rctl-get")&&i+2<argc){ rc_op=1; rc_file=argv[++i]; rc_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--rctl-set")&&i+3<argc){ rc_op=2; rc_file=argv[++i]; rc_rom=argv[++i]; rc_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--rctl-clear")&&i+2<argc){ rc_op=3; rc_file=argv[++i]; rc_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--fdauto-get")&&i+2<argc){ fa_op=1; fa_file=argv[++i]; fa_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--fdauto-set")&&i+3<argc){ fa_op=2; fa_file=argv[++i]; fa_rom=argv[++i]; fa_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--fdauto-clear")&&i+2<argc){ fa_op=3; fa_file=argv[++i]; fa_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--tmode-get")&&i+2<argc){ tm_op=1; tm_file=argv[++i]; tm_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--tmode-set")&&i+3<argc){ tm_op=2; tm_file=argv[++i]; tm_rom=argv[++i]; tm_mode_n=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--tmode-clear")&&i+2<argc){ tm_op=3; tm_file=argv[++i]; tm_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--hide-list")&&i+1<argc){ hide_op=1; hide_file=argv[++i]; }
        else if(!strcmp(argv[i],"--hide-add")&&i+2<argc){ hide_op=2; hide_file=argv[++i]; hide_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--hide-remove")&&i+2<argc){ hide_op=3; hide_file=argv[++i]; hide_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--saves")&&i+2<argc){ saves_mode=1; saves_path=argv[++i]; saves_rom=argv[++i]; }
        else if(!strcmp(argv[i],"--saves-del")&&i+3<argc){ saves_del=1; saves_path=argv[++i]; saves_rom=argv[++i]; saves_slot=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--saves-copy")&&i+4<argc){ saves_copy=1; saves_path=argv[++i]; saves_rom=argv[++i]; saves_from=atoi(argv[++i]); saves_to=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--m3u")) m3u_mode=1;
        else if(!strcmp(argv[i],"--m3u-make")&&i+2<argc){ m3u_make=1; m3u_folder=argv[++i]; m3u_stem=argv[++i]; }
        else if(!strcmp(argv[i],"--dupes")) dupes_mode=1;
        else if(!strcmp(argv[i],"--missing")) missing_mode=1;
        else if(!strcmp(argv[i],"--stale")) stale_mode=1;
        else if(!strcmp(argv[i],"--geometry")&&i+2<argc){ geom_mode=1; geom_w=atoi(argv[++i]); geom_h=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--bios")) bios_mode=1;
        else if(!strcmp(argv[i],"--sidecar")) side_mode=1;
        else if(!strcmp(argv[i],"--added")) added_mode=1;
        else if(!strcmp(argv[i],"--overrides")&&i+1<argc){ ov_mode=1; ov_file=argv[++i]; }
        else if(!strcmp(argv[i],"--patches")) patch_mode=1;
        else if(!strcmp(argv[i],"--cheats")) cheat_mode=1;
        else if(!strcmp(argv[i],"--tracks")&&i+1<argc){ tracks_mode=1; tracks_file=argv[++i]; }
        else if(!strcmp(argv[i],"--shots")&&i+1<argc){ shots_mode=1; shots_dir_arg=argv[++i]; }
        else if(!strcmp(argv[i],"--counts")) counts_mode=1;
        else if(!strcmp(argv[i],"--seconds")&&i+1<argc)seconds=atoi(argv[++i]);
        else if(!strcmp(argv[i],"--stride")&&i+1<argc)shot_stride=atoi(argv[++i]);
        else if(!strcmp(argv[i],"--ion"))shot_ion=1;
        else if(!strcmp(argv[i],"--search-debug"))search_debug=1;
        else if(!strcmp(argv[i],"--cards")&&i+1<argc)cards=atoi(argv[++i]);
        else if(!strcmp(argv[i],"--bench")&&i+1<argc)bench=atoi(argv[++i]);
        else if(!strcmp(argv[i],"--keytest"))keytest=1;
        else if(!strcmp(argv[i],"--wifitest"))wifitest=1;
        else if(!strcmp(argv[i],"--keylog")){ keylog=1; if(i+1<argc&&argv[i+1][0]!='-')keylog_sec=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--fifo-test")){ fifo_test=1; if(i+1<argc&&argv[i+1][0]!='-')fifo_test=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--ra-cmd")&&i+1<argc)ra_cmd=argv[++i];
        else if(!strcmp(argv[i],"--saveserve")&&i+3<argc){
            ss_dir=argv[++i]; ss_in=argv[++i]; ss_port=atoi(argv[++i]);
            if(i+1<argc&&argv[i+1][0]!='-')ss_seconds=atoi(argv[++i]);
        }
        else if(!strcmp(argv[i],"--savesend")&&i+3<argc){
            ss_host=argv[++i]; ss_port=atoi(argv[++i]); ss_file=argv[++i];
        }
        else if(!strcmp(argv[i],"--webdash")&&i+3<argc){
            web_mode=1; config=argv[++i]; web_state=argv[++i]; web_port=atoi(argv[++i]);
            if(i+1<argc&&argv[i+1][0]!='-') web_seconds=atoi(argv[++i]);
        }
        else if(!strcmp(argv[i],"--assets")&&i+1<argc)assets=argv[++i];
        else if(!strcmp(argv[i],"--intro-frames")&&i+1<argc)intro_out=argv[++i];
        else if(!strcmp(argv[i],"--config")&&i+1<argc)config=argv[++i];
        else if(!strcmp(argv[i],"-h")||!strcmp(argv[i],"--help")){ usage(argv[0]); return 0; }
    }
    snprintf(a->assets,sizeof(a->assets),"%s",assets);
    snprintf(a->config,sizeof(a->config),"%s",config);
    mkdir(a->config,0755);
    if(web_mode){
        if(web_port<=0||web_port>65535){ fprintf(stderr,"webdash: bad port\n"); return 2; }
        return webdash_serve(a->config, web_state&&*web_state?web_state:TS_STATE, web_port, web_seconds);
    }
    if(ra_cmd){
        if(!strcmp(ra_cmd,"status")){
            const char *ig=getenv("TSUCHI_INGAME"); if(!ig||!*ig) ig=TS_INGAME;
            int pid=0, port=0, on=qm_session(ig,&pid,&port);
            printf("{\"running\":%s,\"pid\":%d,\"port\":%s}\n",on?"true":"false",pid,port?"true":"false");
            return on?0:1;
        }
        const char *cmd=NULL;
        if(qm_command_for(ra_cmd,&cmd)!=0){
            fprintf(stderr,"ra-cmd: unknown action '%s'\n",ra_cmd); return 2;
        }
        int rc;
        if(!strcmp(ra_cmd,"exit")){
            const char *ig=getenv("TSUCHI_INGAME"); if(!ig||!*ig) ig=TS_INGAME;
            int pid=0, port=0;
            qm_session(ig,&pid,&port);
            ra_command("SAVE_STATE",NULL,0); usleep(300000);
            ra_command("SAVE_FILES",NULL,0); usleep(200000);
            ra_quit();
            /* QUIT is unreliable on some RetroArch builds (libretro#4718).
             * The process group is ours; end it if it is still there. */
            if(pid>0){ usleep(500000); if(kill(-pid,SIGTERM)!=0) kill(pid,SIGTERM); }
            rc=0;
        }
        else rc=qm_send(ra_cmd,NULL,0);
        printf("{\"ok\":%s,\"action\":\"%s\",\"command\":\"%s\"}\n",rc==0?"true":"false",ra_cmd,cmd?cmd:"");
        return rc==0?0:1;
    }
    if(ss_dir){
        if(!ss_in||!*ss_in){ fprintf(stderr,"saveserve: no incoming dir\n"); return 2; }
        if(ss_port<=0||ss_port>65535){ fprintf(stderr,"saveserve: bad port\n"); return 2; }
        return saveshare_serve(ss_dir,ss_in,ss_port,ss_seconds);
    }
    if(ss_host){
        if(ss_port<=0||ss_port>65535||!ss_file){ fprintf(stderr,"savesend: bad args\n"); return 2; }
        char msg[240];
        int rc=saveshare_send_file(ss_host,ss_port,ss_file,msg,sizeof(msg));
        printf("{\"ok\":%s,\"message\":\"%s\"}\n",rc==0?"true":"false",msg);
        return rc==0?0:1;
    }
    if(coll_list||coll_name_arg){
        collection_load(a);
        if(coll_list){
            for(int c=0;c<a->ncoll;c++)
                printf("%s\t%d\n",a->coll_name[c],a->coll_start[c+1]-a->coll_start[c]);
            return 0;
        }
        int idx=collection_create(a,coll_name_arg);
        if(idx<0){ fprintf(stderr,"collection name invalid or list full\n"); return 2; }
        if(coll_toggle){
            int r=collection_toggle(a,idx,coll_rom_arg);
            if(r<0){ fprintf(stderr,"collection update failed\n"); return 1; }
            printf("%s\t%s\n",r?"added":"removed",a->coll_name[idx]);
            return 0;
        }
        if(coll_remove){
            if(!collection_has(a,idx,coll_rom_arg)){ printf("absent\t%s\n",a->coll_name[idx]); return 0; }
            int r=collection_toggle(a,idx,coll_rom_arg);
            if(r<0){ fprintf(stderr,"collection update failed\n"); return 1; }
            printf("removed\t%s\n",a->coll_name[idx]);
            return 0;
        }
        printf("%s\n",a->coll_name[idx]);
        return 0;
    }
    if(gov_op){
        if(gov_op==1){
            int m=gov_lookup(gov_file,gov_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=gov_op==3?-1:gov_mode_n;
        if(gov_set(gov_file,gov_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(dupes_mode){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[40][240];
        int trunc=0;
        int n=dupe_scan(roots,nr,lines,40,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(trunc) fprintf(stderr,"dupes: truncated\n");
        return 0;
    }
    if(missing_mode){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[40][240];
        int trunc=0;
        int n=playlist_scan(roots,nr,lines,40,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(trunc) fprintf(stderr,"missing: truncated\n");
        return 0;
    }
    if(stale_mode){
        char lines[40][240];
        int trunc=0;
        int n=stale_scan(a->config,lines,40,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(trunc) fprintf(stderr,"stale: truncated\n");
        return 0;
    }
    if(geom_mode){
        if(geom_w<1||geom_h<1||geom_w>8192||geom_h>8192) return 1;
        int dw=0,dh=0,ox=0,oy=0;
        disp_scale_geometry(geom_w,geom_h,&dw,&dh,&ox,&oy);
        printf("{\"w\":%d,\"h\":%d,\"draw_w\":%d,\"draw_h\":%d,\"ox\":%d,\"oy\":%d}\n",geom_w,geom_h,dw,dh,ox,oy);
        return 0;
    }
    if(bios_mode){
        char rows[16][96];
        int trunc=0;
        int n=bios_report(bios_folder(),rows,16,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",rows[i]);
        if(trunc) fprintf(stderr,"bios: truncated\n");
        return 0;
    }
    if(side_mode){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[40][240];
        int trunc=0;
        int n=sidecar_scan(roots,nr,lines,40,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(trunc) fprintf(stderr,"sidecar: truncated\n");
        return 0;
    }
    if(added_mode){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[40][240];
        int trunc=0;
        int n=added_scan(roots,nr,lines,40,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(trunc) fprintf(stderr,"added: truncated\n");
        return 0;
    }
    if(ov_mode){
        char lines[40][240];
        int trunc=0;
        int n=core_overrides(ov_file,lines,40,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(trunc) fprintf(stderr,"overrides: truncated\n");
        return 0;
    }
    if(patch_mode){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[40][240];
        int trunc=0;
        int n=patch_scan(roots,nr,lines,40,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(trunc) fprintf(stderr,"patches: truncated\n");
        return 0;
    }
    if(cheat_mode){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[40][240];
        int trunc=0;
        int n=cheat_scan(roots,nr,lines,40,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(trunc) fprintf(stderr,"cheats: truncated\n");
        return 0;
    }
    if(tracks_mode){
        char lines[32][96];
        int trunc=0;
        int n=playlist_tracks(tracks_file,lines,32,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(trunc) fprintf(stderr,"tracks: truncated\n");
        return 0;
    }
    if(shots_mode){
        char lines[40][240];
        int trunc=0;
        int n=shot_list(shots_dir_arg,lines,40,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(trunc) fprintf(stderr,"shots: truncated\n");
        return 0;
    }
    if(counts_mode){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[40][96];
        int trunc=0;
        int n=rom_counts(roots,nr,lines,40,&trunc);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(trunc) fprintf(stderr,"counts: truncated\n");
        return 0;
    }
    if(saves_mode){
        SaveSlot slots[16];
        int n=saves_for_rom(saves_path,saves_rom,slots,16);
        if(n<0) return 1;
        for(int i=0;i<n;i++)
            printf("%d\t%lld\t%d\n",slots[i].slot,slots[i].bytes,slots[i].png);
        return 0;
    }
    if(saves_del){
        if(save_slot_delete(saves_path,saves_rom,saves_slot)!=0) return 1;
        printf("deleted\n");
        return 0;
    }
    if(saves_copy){
        if(save_slot_copy(saves_path,saves_rom,saves_from,saves_to)!=0) return 1;
        printf("copied\n");
        return 0;
    }
    if(m3u_mode||m3u_make){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        M3uGroup groups[32];
        int trunc=0;
        int n=m3u_scan(roots,nr,groups,32,&trunc);
        if(n<0) return 1;
        if(m3u_make){
            for(int i=0;i<n;i++){
                if(!strcmp(groups[i].folder,m3u_folder)&&!strcasecmp(groups[i].stem,m3u_stem)){
                    if(m3u_write(&groups[i])!=0) return 1;
                    printf("%s/%s.m3u\n",groups[i].folder,groups[i].stem);
                    return 0;
                }
            }
            return 1;
        }
        for(int i=0;i<n;i++)
            printf("%s\t%s\t%d\n",groups[i].folder,groups[i].stem,groups[i].ndisc);
        if(trunc) fprintf(stderr,"m3u: truncated\n");
        return 0;
    }
    if(hide_op){
        if(hide_op==1){
            char rows[64][180];
            int n=hidden_read(hide_file,rows,64);
            if(n<0) return 1;
            for(int i=0;i<n;i++) printf("%s\n",rows[i]);
            return 0;
        }
        if(hidden_set(hide_file,hide_rom,hide_op==2)!=0) return 1;
        printf("%s\n",hide_op==2?"hidden":"shown");
        return 0;
    }
    if(vt_op){
        if(vt_op==1){
            int m=vthread_lookup(vt_file,vt_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=vt_op==3?-1:vt_mode_n;
        if(vthread_set(vt_file,vt_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(sc_op){
        if(sc_op==1){
            int m=iscale_lookup(sc_file,sc_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=sc_op==3?-1:sc_mode_n;
        if(iscale_set(sc_file,sc_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(mu_op){
        if(mu_op==1){
            int m=amute_lookup(mu_file,mu_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=mu_op==3?-1:mu_mode_n;
        if(amute_set(mu_file,mu_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(sm_op){
        if(sm_op==1){
            int m=vsmooth_lookup(sm_file,sm_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=sm_op==3?-1:sm_mode_n;
        if(vsmooth_set(sm_file,sm_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(zones_mode){
        int cur=hw_zone_current();
        int n=zone_count();
        for(int i=0;i<n;i++){
            const char *id=zone_id(i);
            const char *lb=zone_label(i);
            printf("%d\t%s\t%s\t%d\n",i,id?id:"",lb?lb:"",i==cur);
        }
        return 0;
    }
    if(rw_op){
        if(rw_op==1){
            int m=rewind_lookup(rw_file,rw_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=rw_op==3?-1:rw_mode_n;
        if(rewind_set(rw_file,rw_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(ff_op){
        if(ff_op==1){
            int m=ffwd_lookup(ff_file,ff_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=ff_op==3?-1:ff_mode_n;
        if(ffwd_set(ff_file,ff_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(gv_op){
        if(gv_op==1){
            int db=0;
            if(gvol_lookup(gv_file,gv_rom,&db)!=0){ printf("none\n"); return 1; }
            printf("%d\n",db);
            return 0;
        }
        if(gv_op==3){
            if(gvol_clear(gv_file,gv_rom)!=0) return 1;
            printf("cleared\n");
            return 0;
        }
        if(gvol_set(gv_file,gv_rom,gv_db)!=0) return 1;
        printf("ok\n");
        return 0;
    }
    if(as_op){
        if(as_op==1){
            int m=aspect_lookup(as_file,as_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=as_op==3?-1:as_mode_n;
        if(aspect_set(as_file,as_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(rot_op){
        if(rot_op==1){
            int m=rotate_lookup(rot_file,rot_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=rot_op==3?-1:rot_mode_n;
        if(rotate_set(rot_file,rot_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(ah_op){
        if(ah_op==1){
            int m=ahead_lookup(ah_file,ah_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=ah_op==3?-1:ah_mode_n;
        if(ahead_set(ah_file,ah_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(dl_op){
        if(dl_op==1){
            int m=fdelay_lookup(dl_file,dl_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=dl_op==3?-1:dl_mode_n;
        if(fdelay_set(dl_file,dl_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(av_op){
        if(av_op==1){
            int m=asave_lookup(av_file,av_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=av_op==3?-1:av_mode_n;
        if(asave_set(av_file,av_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(cr_op){
        if(cr_op==1){
            int m=crop_lookup(cr_file,cr_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=cr_op==3?-1:cr_mode_n;
        if(crop_set(cr_file,cr_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(ly_op){
        if(ly_op==1){
            int m=latency_lookup(ly_file,ly_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=ly_op==3?-1:ly_mode_n;
        if(latency_set(ly_file,ly_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(vy_op){
        if(vy_op==1){
            int m=vsync_lookup(vy_file,vy_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=vy_op==3?-1:vy_mode_n;
        if(vsync_set(vy_file,vy_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(au_op){
        if(au_op==1){
            int m=audsync_lookup(au_file,au_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=au_op==3?-1:au_mode_n;
        if(audsync_set(au_file,au_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(bf_op){
        if(bf_op==1){
            int m=bfi_lookup(bf_file,bf_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=bf_op==3?-1:bf_mode_n;
        if(bfi_set(bf_file,bf_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(rs_op){
        if(rs_op==1){
            int m=rstep_lookup(rs_file,rs_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=rs_op==3?-1:rs_mode_n;
        if(rstep_set(rs_file,rs_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(fk_op){
        if(fk_op==1){
            int m=ffskip_lookup(fk_file,fk_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=fk_op==3?-1:fk_mode_n;
        if(ffskip_set(fk_file,fk_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(hs_op){
        if(hs_op==1){
            int m=hsync_lookup(hs_file,hs_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=hs_op==3?-1:hs_mode_n;
        if(hsync_set(hs_file,hs_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(rt_op){
        if(rt_op==1){
            int m=arate_lookup(rt_file,rt_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=rt_op==3?-1:rt_mode_n;
        if(arate_set(rt_file,rt_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(cn_op){
        if(cn_op==1){
            int m=chain_lookup(cn_file,cn_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=cn_op==3?-1:cn_mode_n;
        if(chain_set(cn_file,cn_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(si_op){
        if(si_op==1){
            int m=sindex_lookup(si_file,si_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=si_op==3?-1:si_mode_n;
        if(sindex_set(si_file,si_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(sk_op){
        if(sk_op==1){
            int m=skew_lookup(sk_file,sk_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=sk_op==3?-1:sk_mode_n;
        if(skew_set(sk_file,sk_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(sr_op){
        if(sr_op==1){
            int m=sram_lookup(sr_file,sr_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=sr_op==3?-1:sr_mode_n;
        if(sram_set(sr_file,sr_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(sw_op){
        if(sw_op==1){
            int m=vswap_lookup(sw_file,sw_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=sw_op==3?-1:sw_mode_n;
        if(vswap_set(sw_file,sw_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(pl_op){
        if(pl_op==1){
            int m=ipoll_lookup(pl_file,pl_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=pl_op==3?-1:pl_mode_n;
        if(ipoll_set(pl_file,pl_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(rb_op){
        if(rb_op==1){
            int m=rbuf_lookup(rb_file,rb_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=rb_op==3?-1:rb_mode_n;
        if(rbuf_set(rb_file,rb_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(rm_op){
        if(rm_op==1){
            int m=resamp_lookup(rm_file,rm_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=rm_op==3?-1:rm_mode_n;
        if(resamp_set(rm_file,rm_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(ml_op){
        if(ml_op==1){
            int m=mlat_lookup(ml_file,ml_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=ml_op==3?-1:ml_mode_n;
        if(mlat_set(ml_file,ml_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(tp_op){
        if(tp_op==1){
            int m=tper_lookup(tp_file,tp_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=tp_op==3?-1:tp_mode_n;
        if(tper_set(tp_file,tp_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(rc_op){
        if(rc_op==1){
            int m=rctl_lookup(rc_file,rc_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=rc_op==3?-1:rc_mode_n;
        if(rctl_set(rc_file,rc_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(fa_op){
        if(fa_op==1){
            int m=fdauto_lookup(fa_file,fa_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=fa_op==3?-1:fa_mode_n;
        if(fdauto_set(fa_file,fa_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(tm_op){
        if(tm_op==1){
            int m=tmode_lookup(tm_file,tm_rom);
            if(m<0){ printf("none\n"); return 1; }
            printf("%d\n",m);
            return 0;
        }
        int mode=tm_op==3?-1:tm_mode_n;
        if(tmode_set(tm_file,tm_rom,mode)!=0) return 1;
        printf("%s\n",mode<0?"cleared":"ok");
        return 0;
    }
    if(themes_mode){
        char path[512];
        const char *dir=themes_dir;
        if(!dir){
            int k=snprintf(path,sizeof(path),"%s/themes",assets);
            if(k<=0||k>=(int)sizeof(path)) return 1;
            dir=path;
        }
        ThemeInfo rows[40];
        int n=theme_list(dir,rows,40);
        if(n<0) return 1;
        for(int i=0;i<n;i++)
            printf("%d\t%s\t%s\t%s\t%s\n",i,rows[i].id,rows[i].name,rows[i].name_en,rows[i].accent);
        return 0;
    }
    if(activity_mode){
        char path[512];
        if(!activity_path){
            int k=snprintf(path,sizeof(path),"%s/playtime.txt",config);
            if(k<=0||k>=(int)sizeof(path)) return 1;
            activity_path=path;
        }
        ActivityRow rows[8];
        int n=activity_top(activity_path,rows,8);
        if(n<0) return 1;
        for(int i=0;i<n;i++) printf("%u\t%u\t%s\n",rows[i].secs,rows[i].launches,rows[i].rom);
        return 0;
    }
    if(games_mode){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        games_list(roots,nr,2,stdout);
        return 0;
    }
    if(task_mode){
        if(task_arg&&!strcmp(task_arg,"list")){
            for(int i=0;i<task_count();i++) printf("%s\t%s\n",task_id(i),task_title(i));
            return 0;
        }
        char lines[8][TASK_LINE]; int n=0;
        int rc=task_run(task_arg,config,lines,8,&n);
        for(int i=0;i<n;i++) printf("%s\n",lines[i]);
        if(rc==2){ fprintf(stderr,"unknown task: %s\n",task_arg?task_arg:""); return 2; }
        return rc==0?0:1;
    }
    if(keylog){ input_keylog(keylog_sec>0?keylog_sec:15); return 0; }
    sysconf_load(a->config);
    if(data_load(a)){ fprintf(stderr,"data load failed\n"); return 1; }
    if(arg_theme>=0&&arg_theme<a->nthemes) a->set.theme=arg_theme;
    if(arg_icons>=0&&arg_icons<ICON_PACKS) a->set.icon_pack=arg_icons;
    if(arg_lang==0||arg_lang==1) a->set.lang=arg_lang;   /* ui_init applies it */
    if(arg_sort>=0&&arg_sort<SORT_MODES){ a->set.sort=arg_sort; build_list(a); }
    if(arg_sys>=0&&arg_sys<a->nsys){ a->sys_index=arg_sys; build_list(a); a->list_pos=0; }
    if(arg_pos>=0&&a->nlist>0){ if(arg_pos>=a->nlist)arg_pos=a->nlist-1; a->list_pos=arg_pos; }
    ui_init(a);
    if(fifo_test>0){
        /* Headless FIFO/agent self-test: no framebuffer, no audio, no hardware.
         * Used by tools/tests/test-ui-ack.sh to verify the ack protocol. */
        input_init(a);
        double start=now_sec();
        while(now_sec()-start<fifo_test){ input_poll(a,100); ui_tick(a); a->dirty=0; }
        return 0;
    }
    if(arg_recent&&a->nrecent>0){ a->recent_mode=1; a->list_pos=arg_pos>0?arg_pos:0; build_list(a); }
    if(cards>0){
        int n=cards<a->nlist?cards:a->nlist;
        for(int i=0;i<n;i++){ fprintf(stderr,"card %d/%d game %d\n",i,n,a->list[i]); fflush(stderr); card_get(a,a->list[i]); }
        fprintf(stderr,"cards done\n");
        if(!shot) return 0;
    }
    if(intro_out){ intro_frames(a,intro_out); return 0; }
    if(bench>0){
        /* Offscreen render benchmark: no display access, same draw path. */
        size_t blen=(size_t)SCREEN_W*SCREEN_H*sizeof(px_t);
        px_t *buf=malloc(blen); if(!buf)return 1;
        memset(buf,0,blen);
        a->canvas.p=buf; a->canvas.w=SCREEN_W; a->canvas.h=SCREEN_H; a->canvas.stride=SCREEN_W;
        a->screen=SCR_HOME;
        if(a->nlist>0){ a->list_pos=a->nlist/2; a->row_anim.active=0; a->row_anim.from=a->row_anim.to=0; }
        for(int d=-3;d<=3;d++){ int i=a->list_pos+d; if(i>=0&&i<a->nlist) card_get(a,a->list[i]); }

        double t=now_sec();
        for(int i=0;i<20;i++) ui_render(a);
        double base=(now_sec()-t)/20.0;

        t=now_sec();
        for(int i=0;i<bench;i++){
            ui_move(a,(i&1)?1:-1);
            ui_render(a);
        }
        double anim=(now_sec()-t)/bench;

        int nd=0; t=now_sec();
        for(int i=0;i<12&&a->nlist>0;i++){
            int gi=a->list[(i*13+5)%a->nlist];
            for(int k=0;k<MAX_CARDS;k++) if(a->cards[k].used&&a->cards[k].game==gi){
                if(a->cards[k].card)free(a->cards[k].card);
                a->cards[k].used=0; a->cards[k].card=NULL; break;
            }
            card_get(a,gi); nd++;
        }
        int waited=0;
        for(;nd>0;){   /* empty library: nothing to decode, a->list is empty */
            card_get(a,a->list[0]);
            int done=1;
            for(int i=0;i<nd;i++){
                int gi=a->list[(i*13+5)%a->nlist]; int f=0;
                for(int k=0;k<MAX_CARDS;k++) if(a->cards[k].used&&a->cards[k].game==gi){f=1;break;}
                if(!f){done=0;break;}
            }
            if(done)break;
            usleep(2000); if(++waited>1500)break;
        }
        double cov=(now_sec()-t)/(nd?nd:1);

        fprintf(stderr,"bench: static %.2f ms | anim %.2f ms (%.1f fps) | cover decode %.2f ms\n",
                base*1000,anim*1000,1.0/(anim>0?anim:1),cov*1000);
        free(buf); a->canvas.p=NULL;
        return 0;
    }
    if(wifitest){
        /* Exercise the network backend against fake wpa_cli tools
         * (tools/wifi_selftest.sh). No display access. */
        fprintf(stderr,"wifitest: backend=%d assets=%s config=%s\n",wifi_backend(),a->assets,a->config);
        wifi_start(a);
        for(int i=0;i<25;i++){ if(system("wpa_cli -p /tmp/tsuchi-wifi -i wlan0 ping 2>/dev/null | grep -q PONG"))break; usleep(200000); }
        char ssid[20][64]; int sig[20],sec[20];
        int n=wifi_scan(a,ssid,sig,sec,20);
        fprintf(stderr,"wifitest: scan n=%d\n",n);
        for(int i=0;i<n&&i<8;i++) fprintf(stderr,"  [%d] '%s' sig=%d sec=%d\n",i,ssid[i],sig[i],sec[i]);
        int rc=wifi_connect_psk(a,"My Net's WiFi","p@ss'\"word");
        fprintf(stderr,"wifitest: connect_psk rc=%d\n",rc);
        wifi_read_ssid(a);
        fprintf(stderr,"wifitest: ssid='%s'\n",a->wifi_ssid);
        rc=wifi_connect_saved(a,"ExampleNet");
        fprintf(stderr,"wifitest: connect_saved rc=%d\n",rc);
        return 0;
    }
    if(keytest){
        a->screen=SCR_SEARCH; a->search_focus=0; a->search_key=0; a->search_len=0; a->search_query[0]=0;
        fprintf(stderr,"keytest: screen=%d focus=%d sel=%d\n",a->screen,a->search_focus,a->search_key);
        for(int i=0;i<3;i++){ ui_key(a,K_RIGHT,1); ui_key(a,K_RIGHT,0); }
        fprintf(stderr,"  after 3x RIGHT sel=%d\n",a->search_key);
        ui_key(a,K_DOWN,1); ui_key(a,K_DOWN,0);
        fprintf(stderr,"  after DOWN sel=%d\n",a->search_key);
        ui_key(a,K_LEFT,1); ui_key(a,K_LEFT,0);
        fprintf(stderr,"  after LEFT sel=%d\n",a->search_key);
        return 0;
    }
    if(screen){
        if(!strcmp(screen,"settings")){ a->screen=SCR_SETTINGS; ui_settings_jump(a,arg_pos>0?arg_pos:0); }
        else if(!strcmp(screen,"keymap")){ a->screen=SCR_KEYMAP; a->key_sel=1; }
        else if(!strcmp(screen,"hotkeys")){ a->screen=SCR_HOTKEYS; a->hk_sel=2; }
        else if(!strcmp(screen,"time")){ a->screen=SCR_TIME; a->time_sel=1; a->time_v[0]=2026; a->time_v[1]=11; a->time_v[2]=22; a->time_v[3]=9; a->time_v[4]=30; }
        else if(!strcmp(screen,"power")){ a->screen=SCR_POWER; a->sub_back=SCR_APPS; a->power_sel=0; }
        else if(!strcmp(screen,"powermenu")){ a->screen=SCR_APPS; ui_power_menu(a); }
        else if(!strcmp(screen,"systems")){ a->screen=SCR_SYSTEMS; a->grid_sel=a->sys_index; a->grid_page=a->grid_sel/30; }
        else if(!strcmp(screen,"confirm")){ a->screen=SCR_CONFIRM; a->confirm_action=2; a->confirm_sel=1; a->confirm_back=SCR_APPS; }
        else if(!strcmp(screen,"apps")){ a->screen=SCR_APPS; if(arg_pos>0)a->apps_sel=arg_pos; }
        else if(!strcmp(screen,"home")){ a->screen=SCR_HOME; }
        else if(!strcmp(screen,"system")){ a->screen=SCR_SYSTEM; a->system_sel=0; }
        else if(!strcmp(screen,"net")){ a->screen=SCR_NET; }
        else if(!strcmp(screen,"ssh")){ a->screen=SCR_SSH; a->ssh_sel=0; ui_ssh_refresh(a); }
        else if(!strcmp(screen,"info")){ a->screen=SCR_INFO; }
        else if(!strcmp(screen,"gameopts")){ ui_game_options(a); }
        else if(!strcmp(screen,"collpick")){ ui_game_options(a); ui_collection_pick(a); }
        else if(!strcmp(screen,"collection")){ if(a->ncoll>0){ a->coll_mode=0; a->recent_mode=0; build_list(a); a->list_pos=0; } a->screen=SCR_HOME; }
        else if(!strcmp(screen,"ai")){ a->ai_page=arg_pos>0?arg_pos:0; a->screen=SCR_AI; }
        else if(!strcmp(screen,"setup")){ a->setup_sel=0; a->screen=SCR_SETUP; }
        else if(!strcmp(screen,"switcher")){ ui_switcher(a); }
        else if(!strcmp(screen,"gameinfo")){ ui_game_options(a); ui_game_info(a); }
        else if(!strcmp(screen,"themes")){ ui_themes(a); }
        else if(!strcmp(screen,"scrape")){ ui_scrape(a); }
        else if(!strcmp(screen,"quickmenu")){ ui_quickmenu(a); }
        else if(!strcmp(screen,"saveshare")){ ui_saveshare(a); }
        else if(!strcmp(screen,"store")){ a->screen=SCR_STORE; }
        else if(!strcmp(screen,"installed")){ ui_open_screen(a,SCR_INSTALLED); }
        else if(!strcmp(screen,"wifipass")){ a->screen=SCR_WIFIPASS; snprintf(a->wifi_target,sizeof(a->wifi_target),"%s","HomeWiFi"); }
        else if(!strcmp(screen,"search")){ a->screen=SCR_SEARCH; a->search_focus=0; }
        else if(!strcmp(screen,"books")){ ui_open_screen(a,SCR_BOOKS); }
        else if(!strcmp(screen,"reader")){ a->screen=SCR_READER; }
        else {
            int sc=screen_from_name(screen);
            if(sc>=0) ui_open_screen(a,sc);
        }
    }
    if(!screen){
        /* Fresh card (no settings.bin yet) and the checklist was never
         * finished: land on the first-run page instead of the app grid. */
        char sp[600],mp[600];
        snprintf(sp,sizeof(sp),"%s/settings.bin",a->config);
        snprintf(mp,sizeof(mp),"%s/.setup-done",a->config);
        FILE*sf=fopen(sp,"rb"); int fresh=!sf; if(sf)fclose(sf);
        if(fresh&&access(mp,F_OK)!=0){ a->screen=SCR_SETUP; a->setup_sel=0; }
    }
    if(query) ui_search_set(a,query);
    if(shot && a->screen==SCR_HOME && a->nlist>0){
        /* Covers decode on a worker thread now; wait briefly so screenshots
         * show artwork instead of the sleeve placeholder. */
        for(int i=0;i<250;i++){
            int ready=1;
            for(int d=-2;d<=2;d++){
                int j=a->list_pos+d;
                if(j<0||j>=a->nlist) continue;
                card_get(a,a->list[j]);
                if(!card_settled(a,a->list[j])) ready=0;
            }
            if(ready) break;
            usleep(2000);
        }
    }
    if(search_debug){
        fprintf(stderr,"search query='%s' n=%d\n",a->search_query,a->nresults);
        for(int i=0;i<12&&i<a->nresults;i++){ int gi=a->search_results[i]; fprintf(stderr,"  %d %s | py=%s | ini=%s\n",gi,a->games[gi].title,a->spy?a->spy[gi]:"",a->sini?a->sini[gi]:""); }
        return 0;
    }
    if(shot){
        if(shot_stride<SCREEN_W)shot_stride=SCREEN_W;
        size_t blen=(size_t)shot_stride*SCREEN_H*sizeof(px_t); px_t *buf=NULL; int ifd=-1; void *ionp=NULL;
        if(shot_ion){ if(ion_shot_alloc(blen,&ifd,&ionp))return 1; buf=ionp; }
        else { buf=malloc(blen); if(!buf)return 1; }
        memset(buf,0,blen);
        a->canvas.p=buf; a->canvas.w=SCREEN_W; a->canvas.h=SCREEN_H; a->canvas.stride=shot_stride;
        a->fade_screen=a->screen; a->screen_fade=0;
        ui_render(a); save_bmp(&a->canvas,shot); fprintf(stderr,"shot saved: %s (stride %d ion %d)\n",shot,shot_stride,shot_ion);
        if(shot_ion){ munmap(ionp,blen); close(ifd); } else free(buf);
        return 0;
    }
    if(disp_init(a)){ fprintf(stderr,"disp init failed\n"); return 2; }
    hw_apply_all(a);
    input_init(a);
    intro_play(a);
    /* One chance per boot. The claim file is on tmpfs, so leaving a game and
     * coming back to the launcher does not start it again. Setup stays first
     * on a fresh card. An explicit --screen also skips this. */
    if(!screen && a->screen!=SCR_SETUP && boot_last_on(sysconf_get(SC_BOOT_LAST))
       && boot_last_claim("/tmp/tsuchi.boot-last")){
        char rom[600], hist[600], hid[600];
        int hn=snprintf(hist,sizeof(hist),"%s/history.txt",a->config);
        int dn=snprintf(hid,sizeof(hid),"%s/hidden.txt",a->config);
        if(hn>0&&hn<(int)sizeof(hist)&&dn>0&&dn<(int)sizeof(hid)
           && boot_last_pick(hist,hid,rom,sizeof(rom))==0){
            a->confirm_skip=1;
            ui_launch_path(a,rom);
        }
    }
    sfx_init(a);
    /* Wi-Fi comes up on its own thread: BaseOS creates wlan0 a few seconds
     * after handoff, and the UI must not wait for it. */
    wifi_start(a);
    pthread_t hb; if(pthread_create(&hb,NULL,heartbeat_thread,a)==0) pthread_detach(hb);
    disp_canvas(a); ui_render(a); disp_present(a); a->dirty=0;
    if(!disp_check_layer(a)){ fprintf(stderr,"no enabled display layer after first present\n"); disp_shutdown(a); return 3; }
    tsuchi_beat(a);
    double start=now_sec();
    while(a->running){
        tsuchi_beat(a);
        int timeout=ui_animating(a)?16:200;
        input_poll(a,timeout);
        ui_tick(a);
        if(a->dirty){
            if(a->disp_ok)disp_canvas(a);
            ui_render(a);
            if(a->disp_ok)disp_present(a);
            a->dirty=0;
        }
        if(seconds>0 && now_sec()-start>seconds) break;
    }
    sfx_shutdown(a);
    disp_shutdown(a);
    settings_save(a); fav_save(a);
    return 0;
}

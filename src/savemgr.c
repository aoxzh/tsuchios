/* Delete or copy RetroArch save states for one game.
 * Slot 0 is <stem>.state, slot 10 is <stem>.state.auto, slot N is <stem>.stateN.
 * A thumbnail is the same path plus ".png". SRAM (.srm) is never touched.
 * Paths containing ".." are rejected. */
#include "tsuchi.h"
#include "util.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int stem_ok(const char *stem){
    if(!stem||!stem[0]||strlen(stem)>120) return 0;
    if(strchr(stem,'/')||strchr(stem,'\\')||strstr(stem,"..")) return 0;
    return 1;
}
static int dir_ok(const char *dir){
    if(!dir||!dir[0]||strstr(dir,"..")) return 0;
    return 1;
}
static int slot_ok(int slot){
    return slot==0||slot==10||(slot>=1&&slot<=99);
}
int save_slot_path(const char *dir, const char *stem, int slot, char *out, int cap){
    if(!out||cap<8||!dir_ok(dir)||!stem_ok(stem)||!slot_ok(slot)) return -1;
    int n;
    if(slot==10) n=snprintf(out,(size_t)cap,"%s/%s.state.auto",dir,stem);
    else if(slot==0) n=snprintf(out,(size_t)cap,"%s/%s.state",dir,stem);
    else n=snprintf(out,(size_t)cap,"%s/%s.state%d",dir,stem,slot);
    if(n<=0||n>=cap) return -1;
    return 0;
}
static int copy_file(const char *src, const char *dst){
    FILE *in=fopen(src,"rb");
    if(!in) return -1;
    char tmp[720];
    if(snprintf(tmp,sizeof(tmp),"%s.tmp",dst)>=(int)sizeof(tmp)){ fclose(in); return -1; }
    FILE *out=fopen(tmp,"wb");
    if(!out){ fclose(in); return -1; }
    char buf[8192];
    size_t n;
    int bad=0;
    while((n=fread(buf,1,sizeof(buf),in))>0){
        if(fwrite(buf,1,n,out)!=n){ bad=1; break; }
    }
    if(ferror(in)) bad=1;
    fclose(in);
    if(fclose(out)!=0) bad=1;
    if(bad){ unlink(tmp); return -1; }
    if(rename(tmp,dst)!=0){ unlink(tmp); return -1; }
    return 0;
}
int save_slot_delete(const char *dir, const char *rom, int slot){
    char stem[160], path[700], png[708];
    if(!rom||strstr(rom,"..")) return -1;
    path_stem(rom,stem,sizeof(stem));
    if(save_slot_path(dir,stem,slot,path,(int)sizeof(path))!=0) return -1;
    struct stat st;
    if(stat(path,&st)||!S_ISREG(st.st_mode)) return -1;
    if(unlink(path)!=0) return -1;
    if(snprintf(png,sizeof(png),"%s.png",path)<(int)sizeof(png)) unlink(png);
    return 0;
}
int save_slot_copy(const char *dir, const char *rom, int from, int to){
    char stem[160], src[700], dst[700], sp[708], dp[708];
    if(!rom||from==to||strstr(rom,"..")) return -1;
    path_stem(rom,stem,sizeof(stem));
    if(save_slot_path(dir,stem,from,src,(int)sizeof(src))!=0) return -1;
    if(save_slot_path(dir,stem,to,dst,(int)sizeof(dst))!=0) return -1;
    struct stat st;
    if(stat(src,&st)||!S_ISREG(st.st_mode)) return -1;
    if(copy_file(src,dst)!=0) return -1;
    snprintf(sp,sizeof(sp),"%s.png",src);
    snprintf(dp,sizeof(dp),"%s.png",dst);
    if(stat(sp,&st)==0&&S_ISREG(st.st_mode)) copy_file(sp,dp);
    else unlink(dp);
    return 0;
}

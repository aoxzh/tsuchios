/* PortMaster userspace presence. This only stats files. It does not unpack,
 * launch, or download anything. A missing file means the image is incomplete;
 * all three present still does not prove a 64-bit Mali window on the panel. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char *NEED[]={
    "usr/bin/bash",
    "usr/bin/python3",
    "usr/lib/libSDL2-2.0.so.0",
    NULL
};

int pm_need_count(void){
    int n=0; while(NEED[n]) n++; return n;
}
const char *pm_need_path(int i){
    return i>=0&&NEED[i]?NEED[i]:"";
}
int pm_need_ok(const char *root,int i){
    const char *rel=pm_need_path(i);
    if(!root||!rel[0]) return 0;
    char path[512];
    if(snprintf(path,sizeof(path),"%s/%s",root,rel)>=(int)sizeof(path)) return 0;
    return access(path,F_OK)==0;
}
int pm_ready(const char *root){
    int n=pm_need_count();
    for(int i=0;i<n;i++) if(!pm_need_ok(root,i)) return 0;
    return 1;
}

/* save_bmp must write a valid header without misaligned int stores. */
#include "tsuchi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* gfx.c's other drawing paths. save_bmp does not call these. */
int font_apply(App *a, const char *path){ (void)a; (void)path; return 0; }
void sfx_reload(App *a){ (void)a; }
int sysconf_get(int key){ (void)key; return 0; }
const char *disp_name(const char *clean, const char *raw, int show_file){
    (void)raw; (void)show_file; return clean?clean:"";
}

static unsigned le32(const unsigned char *p){
    return (unsigned)p[0] | ((unsigned)p[1]<<8) | ((unsigned)p[2]<<16) | ((unsigned)p[3]<<24);
}
static unsigned le16(const unsigned char *p){
    return (unsigned)p[0] | ((unsigned)p[1]<<8);
}

int main(int argc, char **argv){
    if(argc<2) return 2;
    px_t pix[6];
    for(int i=0;i<6;i++) pix[i]=0xff112233u;
    Canvas c; c.p=pix; c.w=3; c.h=2; c.stride=3;
    char path[512];
    snprintf(path,sizeof(path),"%s/shot.bmp",argv[1]);
    save_bmp(&c,path);
    FILE *f=fopen(path,"rb");
    if(!f){ fprintf(stderr,"no bmp\n"); return 1; }
    unsigned char hdr[54];
    if(fread(hdr,1,54,f)!=54){ fclose(f); return 1; }
    fclose(f);
    int row=(3*3+3)&~3;
    if(hdr[0]!='B'||hdr[1]!='M'){ fprintf(stderr,"magic\n"); return 1; }
    if(le32(hdr+2)!=(unsigned)(54+row*2)){ fprintf(stderr,"size %u\n",le32(hdr+2)); return 1; }
    if(le32(hdr+10)!=54||le32(hdr+14)!=40){ fprintf(stderr,"dib\n"); return 1; }
    if(le32(hdr+18)!=3||le32(hdr+22)!=2){ fprintf(stderr,"geom\n"); return 1; }
    if(le16(hdr+26)!=1||le16(hdr+28)!=24){ fprintf(stderr,"bpp\n"); return 1; }
    if(le32(hdr+34)!=(unsigned)(row*2)){ fprintf(stderr,"image\n"); return 1; }
    printf("bmp ok\n");
    return 0;
}

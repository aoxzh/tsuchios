#define _GNU_SOURCE
#include "tsuchi.h"
#include "paths.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <linux/fb.h>

static void logf_(App*a,const char*fmt,...){
    char path[512]; snprintf(path,sizeof(path),"%s/display.log",a->config);
    FILE*f=fopen(path,"a"); if(!f)return; va_list ap; va_start(ap,fmt); vfprintf(f,fmt,ap); va_end(ap); fputc('\n',f); fclose(f);
}
static int set_fb_mode(int fd,struct fb_var_screeninfo*orig,int w,int h,int bpp,int fields){
    struct fb_var_screeninfo v=*orig;
    v.xres=w; v.yres=h; v.xres_virtual=w; v.yres_virtual=h;
    v.xoffset=0; v.yoffset=0; v.bits_per_pixel=bpp; v.activate=FB_ACTIVATE_NOW;
    if(fields){ v.red.offset=16; v.red.length=8; v.green.offset=8; v.green.length=8; v.blue.offset=0; v.blue.length=8; v.transp.offset=24; v.transp.length=8; }
    if(ioctl(fd,FBIOPUT_VSCREENINFO,&v))return -1;
    struct fb_var_screeninfo got; memset(&got,0,sizeof(got));
    if(ioctl(fd,FBIOGET_VSCREENINFO,&got))return -1;
    if((int)got.xres!=w||(int)got.yres!=h||got.bits_per_pixel!=(unsigned)bpp)return -1;
    return 0;
}
int disp_init(App*a){
    if(a->fb_map){ munmap(a->fb_map,a->fb_size); a->fb_map=NULL; }
    if(a->fb_fd>=0){ close(a->fb_fd); a->fb_fd=-1; }
    if(a->disp_fd>=0){ close(a->disp_fd); a->disp_fd=-1; }
    a->disp_ok=0;
    logf_(a,"=== tsuchi fb0 init ===");
    int fd=open("/dev/fb0",O_RDWR);
    if(fd<0){ logf_(a,"open /dev/fb0 failed: %s",strerror(errno)); return -1; }
    a->fb_fd=fd;
    struct fb_var_screeninfo orig; struct fb_fix_screeninfo fix;
    if(ioctl(fd,FBIOGET_VSCREENINFO,&orig)||ioctl(fd,FBIOGET_FSCREENINFO,&fix)){
        logf_(a,"get fb info failed"); close(fd); a->fb_fd=-1; return -1;
    }
    logf_(a,"orig %ux%u virt %ux%u bpp %u stride %u smem %u",orig.xres,orig.yres,orig.xres_virtual,orig.yres_virtual,orig.bits_per_pixel,fix.line_length,fix.smem_len);
    /* tsuchi-hdmi writes the external mode here ("1280 720"); the UI stays
     * 720x720 and is centred in it. */
    int want_w=720, want_h=720;
    { FILE*m=fopen(TS_DISPLAY,"r"); int w=0,h=0;
      if(m){ if(fscanf(m,"%d %d",&w,&h)==2&&w>=720&&h>=720&&w<=1920&&h<=1080){ want_w=w; want_h=h; } fclose(m); } }
    int set_ok=(set_fb_mode(fd,&orig,want_w,want_h,32,1)==0||set_fb_mode(fd,&orig,want_w,want_h,32,0)==0);
    if(!set_ok){
        /* 640x480 / 720x480 / 480x640 panels reject 720x720. Keep the native
         * mode and letterbox the 720x720 logical canvas in disp_present(). */
        logf_(a,"%dx%dx32 rejected; using native panel mode",want_w,want_h);
    }
    if(ioctl(fd,FBIOGET_VSCREENINFO,&orig)||ioctl(fd,FBIOGET_FSCREENINFO,&fix)){ logf_(a,"get fb after set failed"); close(fd); a->fb_fd=-1; return -1; }
    logf_(a,"active %ux%u virt %ux%u bpp %u stride %u smem %u",orig.xres,orig.yres,orig.xres_virtual,orig.yres_virtual,orig.bits_per_pixel,fix.line_length,fix.smem_len);
    void *map=mmap(NULL,fix.smem_len,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    if(map==MAP_FAILED){ logf_(a,"mmap failed: %s",strerror(errno)); close(fd); a->fb_fd=-1; return -1; }
    a->fb_map=(px_t*)map; a->fb_size=fix.smem_len;
    a->fb_w=(int)orig.xres; a->fb_h=(int)orig.yres;
    a->fb_pitch=(int)(fix.line_length/4);
    a->fb_scaled=(a->fb_w<SCREEN_W||a->fb_h<SCREEN_H);
    a->fb_ox=(a->fb_w-SCREEN_W)/2; a->fb_oy=(a->fb_h-SCREEN_H)/2;
    if(a->fb_ox<0)a->fb_ox=0; if(a->fb_oy<0)a->fb_oy=0;
    a->backbuf=malloc((size_t)SCREEN_W*SCREEN_H*sizeof(px_t));
    if(!a->backbuf){ logf_(a,"backbuf alloc failed"); munmap(map,fix.smem_len); a->fb_map=NULL; close(fd); a->fb_fd=-1; return -1; }
    a->prevbuf=malloc((size_t)SCREEN_W*SCREEN_H*sizeof(px_t));
    if(!a->prevbuf) logf_(a,"prevbuf alloc failed, page fades disabled");
    a->canvas.p=a->backbuf; a->canvas.w=SCREEN_W; a->canvas.h=SCREEN_H; a->canvas.stride=SCREEN_W;
    memset(a->backbuf,0,(size_t)SCREEN_W*SCREEN_H*sizeof(px_t));
    memset(map,0,fix.smem_len);
    a->disp_fd=open("/dev/disp",O_RDWR);
    if(a->disp_fd>=0){
        unsigned long args[4]={0,(unsigned long)a->set.brightness,0,0};
        ioctl(a->disp_fd,0x102,args);
    }
    a->disp_ok=1; a->next_frame=0; a->last_beat=0;
    logf_(a,"fb0 ready: %dx%d stride %d native %dx%d scaled=%d",a->canvas.w,a->canvas.h,a->canvas.stride,a->fb_w,a->fb_h,a->fb_scaled);
    return 0;
}
Canvas *disp_canvas(App*a){ return &a->canvas; }
void disp_present(App*a){
    if(!a->disp_ok||!a->fb_map||!a->backbuf)return;
    size_t n=(size_t)SCREEN_W*SCREEN_H;
    int blend=0;
    if(a->fade_active&&a->prevbuf){
        double t=(now_sec()-a->screen_fade)/0.16;
        if(t<0) t=0; if(t>1) t=1;
        double e=1.0-(1.0-t)*(1.0-t)*(1.0-t);
        blend=(int)(e*255.0+0.5);
    }
    if(!a->fb_scaled){
        int direct=a->fb_pitch==SCREEN_W&&a->fb_ox==0&&a->fb_oy==0;
        if(blend<=0||blend>=255){
            if(direct) memcpy(a->fb_map,a->backbuf,n*sizeof(px_t));
            else for(int y=0;y<SCREEN_H;y++)
                memcpy(a->fb_map+(size_t)(y+a->fb_oy)*a->fb_pitch+a->fb_ox,a->backbuf+(size_t)y*SCREEN_W,SCREEN_W*sizeof(px_t));
        } else {
            int ia=blend, ib=255-blend;
            for(int y=0;y<SCREEN_H;y++){
                px_t *out=a->fb_map+(size_t)(y+a->fb_oy)*a->fb_pitch+a->fb_ox;
                const px_t *cur=a->backbuf+(size_t)y*SCREEN_W,*prev=a->prevbuf+(size_t)y*SCREEN_W;
                for(int x=0;x<SCREEN_W;x++){
                    px_t o=prev[x], c=cur[x];
                    unsigned r=(((o>>16)&255)*ib+((c>>16)&255)*ia)/255;
                    unsigned g=(((o>>8)&255)*ib+((c>>8)&255)*ia)/255;
                    unsigned b=((o&255)*ib+(c&255)*ia)/255;
                    out[x]=0xff000000u|(r<<16)|(g<<8)|b;
                }
            }
        }
    } else {
        /* Native panel smaller than 720x720: nearest-neighbour scale the
         * logical canvas to a centred square, leaving black side/top bars. */
        int dw,dh,ox,oy;
        disp_scale_geometry(a->fb_w,a->fb_h,&dw,&dh,&ox,&oy);
        int fade=(blend>0&&blend<255);
        memset(a->fb_map,0,a->fb_size);
        for(int dy=0;dy<dh;dy++){
            int sy=dy*SCREEN_H/dh;
            px_t *out=a->fb_map+(size_t)(oy+dy)*a->fb_pitch+ox;
            const px_t *cur=a->backbuf+(size_t)sy*SCREEN_W;
            const px_t *prev=fade?a->prevbuf+(size_t)sy*SCREEN_W:NULL;
            for(int dx=0;dx<dw;dx++){
                int sx=dx*SCREEN_W/dw;
                px_t c=cur[sx];
                if(fade){
                    px_t o=prev[sx];
                    unsigned r=(((o>>16)&255)*(255-blend)+((c>>16)&255)*blend)/255;
                    unsigned g=(((o>>8)&255)*(255-blend)+((c>>8)&255)*blend)/255;
                    unsigned b=((o&255)*(255-blend)+(c&255)*blend)/255;
                    c=0xff000000u|(r<<16)|(g<<8)|b;
                }
                out[dx]=c;
            }
        }
    }
    msync(a->fb_map,a->fb_size,MS_ASYNC);
    uint64_t now=now_ms();
    if(a->next_frame==0 || now>a->next_frame+50) a->next_frame=now;
    a->next_frame+=16;
    if(a->next_frame>now+1){
        uint64_t wait=a->next_frame-now;
        struct timespec ts; ts.tv_sec=wait/1000; ts.tv_nsec=(wait%1000)*1000000;
        nanosleep(&ts,NULL);
    }
}
int disp_check_layer(App*a){
    if(!a->disp_ok)return 0;
    int fd=open("/sys/class/graphics/fb0/bits_per_pixel",O_RDONLY);
    if(fd<0)return 1;
    char b[32]={0}; int n=read(fd,b,sizeof(b)-1); close(fd); if(n<=0)return 1;
    int bpp=atoi(b); logf_(a,"fb0 bpp check: %d",bpp);
    return bpp==32;
}
void disp_shutdown(App*a){
    if(!a->disp_ok)return;
    logf_(a,"fb0 shutdown");
    free(a->backbuf); a->backbuf=NULL; a->canvas.p=NULL;
    free(a->prevbuf); a->prevbuf=NULL;
    if(a->fb_map){ munmap(a->fb_map,a->fb_size); a->fb_map=NULL; }
    if(a->fb_fd>=0){ close(a->fb_fd); a->fb_fd=-1; }
    if(a->disp_fd>=0){ close(a->disp_fd); a->disp_fd=-1; }
    a->disp_ok=0; remove(TS_ALIVE);
}
void disp_brightness(App*a,int value){
    if(value<0)value=0; if(value>255)value=255; a->set.brightness=value;
    if(a->disp_fd>=0){ unsigned long args[4]={0,(unsigned long)value,0,0}; ioctl(a->disp_fd,0x102,args); }
}
void disp_throttle(App*a){ (void)a; }
void tsuchi_beat(App*a){
    uint64_t now=now_ms(); if(now-a->last_beat<900)return; a->last_beat=now;
    FILE*f=fopen(TS_ALIVE,"w"); if(f){ fprintf(f,"%llu\n",(unsigned long long)now); fclose(f); }
}

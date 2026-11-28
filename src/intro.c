/* Opening animation: the first time the launcher starts after a boot it
 * picks up the bootloader's static logo (same pixels: ../os/src/bootmark.h),
 * plays a short light sweep and ripple over the mark, then dissolves into
 * the home screen. About 1.5 s; any key skips straight to the dissolve.
 *
 * The wordmark uses the same Lexend file as the boot logo (<assets>/boot.ttf)
 * so nothing shifts at the hand-off; without it the UI font is used. */
#define _GNU_SOURCE
#include "tsuchi.h"
#include "paths.h"
#include "../os/src/bootmark.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <sys/stat.h>

typedef struct { uint8_t *a; int w, h, x, y; } GlyphBmp;   /* x,y: offset from pen/baseline */

static double ease_out(double t){ t=t<0?0:t>1?1:t; return 1-(1-t)*(1-t)*(1-t); }
static double ease_io(double t){ t=t<0?0:t>1?1:t; return t<0.5?4*t*t*t:1-pow(-2*t+2,3)/2; }
static double seg(double t,double a,double b){ return t<=a?0:t>=b?1:(t-a)/(b-a); }

static int load_word(App *a, const char *word, int px, GlyphBmp *out, int *adv, int max){
    static unsigned char *data; static stbtt_fontinfo font; static int ok=-1;
    if(ok<0){
        char path[512]; snprintf(path,sizeof(path),"%s/boot.ttf",a->assets);
        FILE *f=fopen(path,"rb"); ok=0;
        if(f){ fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET);
               data=malloc((size_t)n); if(data&&fread(data,1,(size_t)n,f)==(size_t)n&&stbtt_InitFont(&font,data,0)) ok=1;
               fclose(f); }
    }
    stbtt_fontinfo *fi=ok?&font:&a->font;
    /* Lexend's em is set by FT_Set_Pixel_Sizes(0,px) on the boot side, which
     * is the em height: ScaleForMappingEmToPixels matches it. */
    float sc=stbtt_ScaleForMappingEmToPixels(fi,(float)px);
    int n=0;
    for(const char *s=word; *s&&n<max; s++,n++){
        int aw,lsb; stbtt_GetCodepointHMetrics(fi,*s,&aw,&lsb);
        int x0,y0,x1,y1; stbtt_GetCodepointBitmapBox(fi,*s,sc,sc,&x0,&y0,&x1,&y1);
        out[n].w=x1-x0; out[n].h=y1-y0; out[n].x=x0; out[n].y=y0;
        out[n].a=out[n].w>0&&out[n].h>0?calloc((size_t)out[n].w*out[n].h,1):NULL;
        if(out[n].a) stbtt_MakeCodepointBitmap(fi,out[n].a,out[n].w,out[n].h,out[n].w,sc,sc,*s);
        adv[n]=(int)lroundf(aw*sc);
    }
    return n;
}

static void blend_glyph(Canvas *c, GlyphBmp *g, int x, int y, uint32_t col, double alpha){
    if(!g->a||alpha<=0) return;
    for(int j=0;j<g->h;j++){ int yy=y+g->y+j; if(yy<0||yy>=c->h) continue;
        for(int i=0;i<g->w;i++){ int xx=x+g->x+i; if(xx<0||xx>=c->w) continue;
            int k=g->a[j*g->w+i]; if(!k) continue;
            double t=k/255.0*alpha;
            px_t *p=&c->p[yy*c->stride+xx];
            *p=0xff000000u|bm_mix(*p&0xffffff,col,t);
        } }
}

/* Has the intro already run since this boot? /tmp is a tmpfs. */
static int intro_due(void){ return access(TS_INTRO_DONE,F_OK)!=0; }

void intro_play(App *a){
    if(!a->disp_ok||!sysconf_get(SC_INTRO)||!intro_due()||a->set.reduce_motion) return;
    FILE *mf=fopen(TS_INTRO_DONE,"w"); if(mf) fclose(mf);
    int W=SCREEN_W, H=SCREEN_H; size_t n=(size_t)W*H;
    px_t *ground=malloc(n*sizeof(px_t)), *home=malloc(n*sizeof(px_t));
    if(!ground||!home){ free(ground); free(home); return; }
    for(int y=0;y<H;y++) for(int x=0;x<W;x++) ground[y*W+x]=0xff000000u|bootmark_ground(x,y,W,H);

    /* The home screen we dissolve into, rendered once. */
    Canvas *c=disp_canvas(a);
    ui_render(a); memcpy(home,c->p,n*sizeof(px_t));

    BootMarkLayout L=bootmark_layout(W,H);
    GlyphBmp ga[8],gb[4]; int aa[8],ab[4];
    int na=load_word(a,"Tsuchi",L.word_size,ga,aa,8), nb=load_word(a,"OS",L.word_size,gb,ab,4);
    int track=(int)(L.word_size*0.02), gap=(int)(L.word_size*0.06);
    int wa=0,wb=0; for(int i=0;i<na;i++) wa+=aa[i]+(i<na-1?track:0); for(int i=0;i<nb;i++) wb+=ab[i]+(i<nb-1?track:0);
    int wx=(W-(wa+gap+wb))/2;

    const double T_SHOW=1.05, T_EXIT=0.5;     /* seconds */
    double t0=now_sec(), exit_at=t0+T_SHOW;
    for(;;){
        double now=now_sec(), t=now-t0;
        /* any key: jump to the dissolve */
        if(now<exit_at){
            a->input_swallow=1; input_poll(a,0);
            if(a->input_swallow==2) exit_at=now;
            a->input_swallow=0;
        }
        double e=now<exit_at?0:ease_io((now-exit_at)/T_EXIT);
        if(now>=exit_at+T_EXIT) break;

        BootMarkAnim A=bootmark_static();
        double sw=seg(t,0.05,0.75);
        A.sheen=sw>0&&sw<1?ease_io(sw):-1;
        double rp=seg(t,0.20,1.05);
        A.ring=rp>0&&rp<1?ease_out(rp):-1;
        A.glow=sin(M_PI*seg(t,0.0,1.0))*0.9;
        A.scale=1.0-0.10*e; A.lift=44*e; A.fade=1.0;

        memcpy(c->p,ground,n*sizeof(px_t));
        int x0,y0,x1,y1; bootmark_bounds(&L,&A,W,H,&x0,&y0,&x1,&y1);
        for(int y=y0;y<y1;y++){ px_t *row=c->p+y*c->stride;
            for(int x=x0;x<x1;x++) row[x]=0xff000000u|bootmark_pixel(x,y,&L,&A,row[x]&0xffffff); }

        /* Wordmark: letters rise into place one after another as the mark
         * exits, so the text leaves after the tile. */
        int pen=wx, base=L.word_baseline;
        for(int i=0;i<na+nb;i++){
            int isb=i>=na; GlyphBmp *g=isb?&gb[i-na]:&ga[i];
            double li=seg(e,0.05*i,0.55+0.05*i);
            double al=1-ease_io(li); int dy=(int)(-26*ease_io(li));
            blend_glyph(c,g,pen,base+dy,isb?BOOTMARK_ACCENT:BOOTMARK_INK,al);
            pen+=(isb?ab[i-na]:aa[i])+(i==na-1?gap:(i<na+nb-1?track:0));
        }

        /* Dissolve into home */
        if(e>0){
            int ia=(int)(e*255+0.5), ib=255-ia;
            for(size_t i=0;i<n;i++){
                px_t o=c->p[i], h=home[i];
                unsigned r=(((o>>16)&255)*ib+((h>>16)&255)*ia)/255;
                unsigned g=(((o>>8)&255)*ib+((h>>8)&255)*ia)/255;
                unsigned b=((o&255)*ib+(h&255)*ia)/255;
                c->p[i]=0xff000000u|(r<<16)|(g<<8)|b;
            }
        }
        disp_present(a);
    }
    for(int i=0;i<na;i++) free(ga[i].a);
    for(int i=0;i<nb;i++) free(gb[i].a);
    free(ground); free(home);
    a->held_key=0; memset(a->pressed,0,sizeof(a->pressed));
    a->dirty=1;
}

/* Offline check: write frames of the intro to BMPs (tools/render). */
void intro_frames(App *a, const char *prefix){
    int W=SCREEN_W,H=SCREEN_H; size_t n=(size_t)W*H;
    px_t *buf=malloc(n*sizeof(px_t)); if(!buf) return;
    Canvas cv={buf,W,H,W}; a->canvas=cv;
    BootMarkLayout L=bootmark_layout(W,H);
    GlyphBmp ga[8],gb[4]; int aa[8],ab[4];
    int na=load_word(a,"Tsuchi",L.word_size,ga,aa,8), nb=load_word(a,"OS",L.word_size,gb,ab,4);
    int track=(int)(L.word_size*0.02), gap=(int)(L.word_size*0.06);
    int wa=0,wb=0; for(int i=0;i<na;i++) wa+=aa[i]+(i<na-1?track:0); for(int i=0;i<nb;i++) wb+=ab[i]+(i<nb-1?track:0);
    int wx=(W-(wa+gap+wb))/2;
    /* TSUCHI_INTRO_FPS=30 dumps every frame (for a preview GIF); default:
     * seven key frames */
    const double ts[]={0.0,0.3,0.55,0.8,1.05,1.3,1.55};
    int fps=getenv("TSUCHI_INTRO_FPS")?atoi(getenv("TSUCHI_INTRO_FPS")):0;
    int nf=fps>0?(int)(1.6*fps)+1:7;
    for(int f=0;f<nf;f++){
        double t=fps>0?(double)f/fps:ts[f], e=t<1.05?0:ease_io((t-1.05)/0.5);
        BootMarkAnim A=bootmark_static();
        double sw=seg(t,0.05,0.75); A.sheen=sw>0&&sw<1?ease_io(sw):-1;
        double rp=seg(t,0.20,1.05); A.ring=rp>0&&rp<1?ease_out(rp):-1;
        A.glow=sin(M_PI*seg(t,0.0,1.0))*0.9; A.scale=1.0-0.10*e; A.lift=44*e;
        for(int y=0;y<H;y++) for(int x=0;x<W;x++){
            uint32_t g=bootmark_ground(x,y,W,H);
            buf[y*W+x]=0xff000000u|bootmark_pixel(x,y,&L,&A,g);
        }
        int pen=wx;
        for(int i=0;i<na+nb;i++){
            int isb=i>=na; GlyphBmp *g=isb?&gb[i-na]:&ga[i];
            double li=seg(e,0.05*i,0.55+0.05*i);
            blend_glyph(&a->canvas,g,pen,L.word_baseline+(int)(-26*ease_io(li)),isb?BOOTMARK_ACCENT:BOOTMARK_INK,1-ease_io(li));
            pen+=(isb?ab[i-na]:aa[i])+(i==na-1?gap:(i<na+nb-1?track:0));
        }
        char path[600]; snprintf(path,sizeof(path),"%s%d.bmp",prefix,f);
        save_bmp(&a->canvas,path);
    }
    free(buf);
}

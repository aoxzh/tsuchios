#define _GNU_SOURCE
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <math.h>
#include <time.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/mman.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "stb_image.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

uint64_t now_ms(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint64_t)t.tv_sec*1000 + t.tv_nsec/1000000; }
double now_sec(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec + t.tv_nsec/1e9; }

px_t rgb(int r,int g,int b){ if(r<0)r=0; if(r>255)r=255; if(g<0)g=0; if(g>255)g=255; if(b<0)b=0; if(b>255)b=255; return 0xFF000000u|((uint32_t)r<<16)|((uint32_t)g<<8)|(uint32_t)b; }
static int R(px_t c){return (c>>16)&255;} static int G(px_t c){return (c>>8)&255;} static int B(px_t c){return c&255;}
px_t mix(px_t a,px_t b,int t){ if(t<=0)return a; if(t>=255)return b; int r=(R(a)*(255-t)+R(b)*t)/255,g=(G(a)*(255-t)+G(b)*t)/255,bl=(B(a)*(255-t)+B(b)*t)/255; return 0xFF000000u|((uint32_t)r<<16)|((uint32_t)g<<8)|(uint32_t)bl; }
px_t shade(px_t c,int pct){ int r=R(c)*pct/100,g=G(c)*pct/100,b=B(c)*pct/100; if(r>255)r=255; if(g>255)g=255; if(b>255)b=255; if(r<0)r=0; if(g<0)g=0; if(b<0)b=0; return 0xFF000000u|((uint32_t)r<<16)|((uint32_t)g<<8)|(uint32_t)b; }

static inline px_t blend(px_t d,px_t s,int a){ if(a<=0)return d; if(a>=255)return s; int r=(R(d)*(255-a)+R(s)*a)/255,g=(G(d)*(255-a)+G(s)*a)/255,b=(B(d)*(255-a)+B(s)*a)/255; return 0xFF000000u|((uint32_t)r<<16)|((uint32_t)g<<8)|(uint32_t)b; }

void canvas_clear(Canvas*c,px_t color){ for(int y=0;y<c->h;y++){ px_t*p=c->p+(size_t)y*c->stride; for(int x=0;x<c->w;x++)p[x]=color; } }
void fill_rect(Canvas*c,int x,int y,int w,int h,px_t color){
    if(x<0){w+=x;x=0;} if(y<0){h+=y;y=0;} if(x+w>c->w)w=c->w-x; if(y+h>c->h)h=c->h-y; if(w<=0||h<=0)return;
    for(int yy=0;yy<h;yy++){ px_t*p=c->p+(size_t)(y+yy)*c->stride+x; for(int xx=0;xx<w;xx++)p[xx]=color; }
}
void fill_rect_alpha(Canvas*c,int x,int y,int w,int h,px_t color,int alpha){
    if(alpha<=0)return; if(x<0){w+=x;x=0;} if(y<0){h+=y;y=0;} if(x+w>c->w)w=c->w-x; if(y+h>c->h)h=c->h-y; if(w<=0||h<=0)return;
    for(int yy=0;yy<h;yy++){ px_t*p=c->p+(size_t)(y+yy)*c->stride+x; for(int xx=0;xx<w;xx++)p[xx]=blend(p[xx],color,alpha); }
}
/* returns left inset for a rounded rect row (float, pixel-center sampled) */
static float round_inset_f(int yy,int h,int r){
    if(r<=0)return 0.0f;
    if(yy>=r && yy<h-r)return 0.0f;
    float dy = (yy<r) ? ((float)r-(float)yy-0.5f)
                      : ((float)yy+0.5f-(float)(h-r));
    if(dy<0.0f)dy=0.0f; if(dy>(float)r)dy=(float)r;
    float v=(float)r*(float)r-dy*dy; if(v<0.0f)v=0.0f;
    return (float)r-sqrtf(v);
}
/* anti-aliased horizontal span; xl/xr are the exact edges of the shape */
static void aa_span(px_t*row,int width,float xl,float xr,px_t color,int alpha){
    if(xr<=xl||alpha<=0)return;
    if(xl<0.0f)xl=0.0f; if(xr>(float)width)xr=(float)width;
    if(xr<=xl)return;
    int fl=(int)ceilf(xl);
    int lr=(int)floorf(xr)-1;
    if(fl<=lr){ int a=alpha; for(int x=fl;x<=lr;x++)row[x]=blend(row[x],color,a); }
    int pl=(int)floorf(xl);
    float cl=(float)(pl+1)-xl;
    if(cl>0.001f&&cl<0.999f&&pl>=0&&pl<width){ int a=(int)(alpha*cl+0.5f); if(a>0)row[pl]=blend(row[pl],color,a); }
    int pr=(int)floorf(xr);
    float cr=xr-(float)pr;
    if(cr>0.001f&&cr<0.999f&&pr>=0&&pr<width){ int a=(int)(alpha*cr+0.5f); if(a>0)row[pr]=blend(row[pr],color,a); }
}
void fill_round(Canvas*c,int x,int y,int w,int h,int r,px_t color){
    if(r>w/2)r=w/2; if(r>h/2)r=h/2;
    for(int yy=0;yy<h;yy++){
        float in=round_inset_f(yy,h,r);
        int yy2=y+yy; if(yy2<0||yy2>=c->h)continue;
        aa_span(c->p+(size_t)yy2*c->stride,c->w,(float)x+in,(float)x+w-in,color,255);
    }
}
void fill_round_alpha(Canvas*c,int x,int y,int w,int h,int r,px_t color,int alpha){
    if(alpha<=0)return; if(r>w/2)r=w/2; if(r>h/2)r=h/2;
    for(int yy=0;yy<h;yy++){
        float in=round_inset_f(yy,h,r);
        int yy2=y+yy; if(yy2<0||yy2>=c->h)continue;
        aa_span(c->p+(size_t)yy2*c->stride,c->w,(float)x+in,(float)x+w-in,color,alpha);
    }
}
/* one anti-aliased point (subpixel) */
static void plot_aa(Canvas*c,float x,float y,px_t color,int alpha){
    int ix=(int)floorf(x),iy=(int)floorf(y);
    float fx=x-(float)ix,fy=y-(float)iy;
    int w00=(int)(alpha*(1.0f-fx)*(1.0f-fy)+0.5f);
    int w10=(int)(alpha*fx*(1.0f-fy)+0.5f);
    int w01=(int)(alpha*(1.0f-fx)*fy+0.5f);
    int w11=(int)(alpha*fx*fy+0.5f);
    if(w00&&ix>=0&&ix<c->w&&iy>=0&&iy<c->h)c->p[(size_t)iy*c->stride+ix]=blend(c->p[(size_t)iy*c->stride+ix],color,w00);
    if(w10&&ix+1>=0&&ix+1<c->w&&iy>=0&&iy<c->h)c->p[(size_t)iy*c->stride+ix+1]=blend(c->p[(size_t)iy*c->stride+ix+1],color,w10);
    if(w01&&ix>=0&&ix<c->w&&iy+1>=0&&iy+1<c->h)c->p[(size_t)(iy+1)*c->stride+ix]=blend(c->p[(size_t)(iy+1)*c->stride+ix],color,w01);
    if(w11&&ix+1>=0&&ix+1<c->w&&iy+1>=0&&iy+1<c->h)c->p[(size_t)(iy+1)*c->stride+ix+1]=blend(c->p[(size_t)(iy+1)*c->stride+ix+1],color,w11);
}
void stroke_round(Canvas*c,int x,int y,int w,int h,int r,px_t color,int alpha){
    if(w<=1||h<=1||alpha<=0)return;
    if(r>w/2)r=w/2; if(r>h/2)r=h/2;
    int x1=x+w-1,y1=y+h-1;
    /* top / bottom straight edges */
    for(int xx=x+r;xx<=x1-r;xx++){ plot_aa(c,(float)xx,(float)y,color,alpha); plot_aa(c,(float)xx,(float)y1,color,alpha); }
    /* left / right straight edges */
    for(int yy=y+r;yy<=y1-r;yy++){ plot_aa(c,(float)x,(float)yy,color,alpha); plot_aa(c,(float)x1,(float)yy,color,alpha); }
    /* four quarter-circle corners */
    int steps=r*2+4;
    for(int i=0;i<=steps;i++){
        float a;
        a=3.14159265f+((float)i/steps)*1.5707963f; /* top-left */
        plot_aa(c,(float)x+r+cosf(a)*(float)r,(float)y+r+sinf(a)*(float)r,color,alpha);
        a=4.71238898f+((float)i/steps)*1.5707963f; /* top-right */
        plot_aa(c,(float)x1-r+cosf(a)*(float)r,(float)y+r+sinf(a)*(float)r,color,alpha);
        a=0.0f+((float)i/steps)*1.5707963f; /* bottom-right */
        plot_aa(c,(float)x1-r+cosf(a)*(float)r,(float)y1-r+sinf(a)*(float)r,color,alpha);
        a=1.5707963f+((float)i/steps)*1.5707963f; /* bottom-left */
        plot_aa(c,(float)x+r+cosf(a)*(float)r,(float)y1-r+sinf(a)*(float)r,color,alpha);
    }
}
void vgrad(Canvas*c,int x,int y,int w,int h,px_t top,px_t bottom){
    if(x<0){w+=x;x=0;} if(y<0){h+=y;y=0;} if(x+w>c->w)w=c->w-x; if(y+h>c->h)h=c->h-y; if(w<=0||h<=0)return;
    for(int yy=0;yy<h;yy++){ px_t col=mix(top,bottom,yy*255/(h>1?h-1:1)); px_t*p=c->p+(size_t)(y+yy)*c->stride+x; for(int xx=0;xx<w;xx++)p[xx]=col; }
}
void vgrad_round(Canvas*c,int x,int y,int w,int h,int r,px_t top,px_t bottom){
    if(r>w/2)r=w/2; if(r>h/2)r=h/2;
    for(int yy=0;yy<h;yy++){
        float in=round_inset_f(yy,h,r); int yy2=y+yy; if(yy2<0||yy2>=c->h)continue;
        px_t col=mix(top,bottom,yy*255/(h>1?h-1:1));
        aa_span(c->p+(size_t)yy2*c->stride,c->w,(float)x+in,(float)x+w-in,col,255);
    }
}
void blit_565(Canvas*c,int x,int y,int w,int h,const px_t*src,int sw,int sh){
    if(x<0||y<0||w<=0||h<=0)return;
    int cw=w; if(x+cw>c->w)cw=c->w-x; int ch=h; if(y+ch>c->h)ch=c->h-y; if(cw<=0||ch<=0)return;
    for(int yy=0;yy<ch;yy++) memcpy(c->p+(size_t)(y+yy)*c->stride+x, src+(size_t)yy*sw, (size_t)cw*sizeof(px_t));
}
void blit_565_clip(Canvas*c,int x,int y,int w,int h,const px_t*src,int sw,int sh,int r){
    if(r>w/2)r=w/2; if(r>h/2)r=h/2;
    for(int yy=0;yy<h;yy++){
        float inf=round_inset_f(yy,h,r);
        float xl=(float)x+inf, xr=(float)x+w-inf;
        int yy2=y+yy; if(yy2<0||yy2>=c->h)continue;
        int fl=(int)ceilf(xl), lr=(int)floorf(xr)-1;
        if(fl<0)fl=0; if(lr>=c->w)lr=c->w-1;
        int sx=fl-x; if(sx<0)sx=0;
        int n=lr-fl+1;
        if(n>0&&sx+n<=sw) memcpy(c->p+(size_t)yy2*c->stride+fl,src+(size_t)yy*sw+sx,(size_t)n*sizeof(px_t));
        int pl=(int)floorf(xl), pr=(int)floorf(xr);
        float cl=(float)(pl+1)-xl, cr=xr-(float)pr;
        if(cl>0.001f&&cl<0.999f&&pl>=0&&pl<c->w&&pl-x>=0&&pl-x<sw){
            int a=(int)(cl*255.0f+0.5f);
            c->p[(size_t)yy2*c->stride+pl]=blend(c->p[(size_t)yy2*c->stride+pl],src[(size_t)yy*sw+pl-x],a);
        }
        if(cr>0.001f&&cr<0.999f&&pr>=0&&pr<c->w&&pr-x>=0&&pr-x<sw){
            int a=(int)(cr*255.0f+0.5f);
            c->p[(size_t)yy2*c->stride+pr]=blend(c->p[(size_t)yy2*c->stride+pr],src[(size_t)yy*sw+pr-x],a);
        }
    }
}

/* ---------------- font ---------------- */
static int utf8_next(const unsigned char **sp){
    const unsigned char *s=*sp; int c=*s++;
    if(c<0x80){*sp=s;return c;}
    if((c&0xE0)==0xC0){ if(!*s){*sp=s;return '?';} c=((c&0x1F)<<6)|(*s++&0x3F); *sp=s; return c; }
    if((c&0xF0)==0xE0){ if(!s[0]||!s[1]){*sp=s;return '?';} c=((c&0x0F)<<12)|((s[0]&0x3F)<<6)|(s[1]&0x3F); s+=2; *sp=s; return c; }
    if((c&0xF8)==0xF0){ if(!s[0]||!s[1]||!s[2]){*sp=s;return '?';} c=((c&0x07)<<18)|((s[0]&0x3F)<<12)|((s[1]&0x3F)<<6)|(s[2]&0x3F); s+=3; *sp=s; return c; }
    *sp=s; return '?';
}
static uint32_t gkey(int size,int cp){ return ((uint32_t)size<<21) | (uint32_t)(cp & 0x1FFFFF); }
/* Accessibility: one global scale for every text size. Layout coordinates are
 * unchanged, so 15% is deliberately modest; fit_text/ellipsis still measure
 * with the scaled width. */
static int text_pct=100;
static int tsize(int size){ int s=(size*text_pct+50)/100; return s<6?6:s; }
void text_scale_set(App*a,int pct){
    if(pct<100)pct=100; if(pct>140)pct=140;
    fprintf(stderr,"text scale: %d%%\n",pct);
    if(pct==text_pct) return;
    text_pct=pct;
    if(a&&a->atlas) memset(a->atlas,0,(size_t)ATLAS_W*ATLAS_H);
    if(a){ memset(a->glyphs,0,sizeof(a->glyphs)); a->atlas_x=a->atlas_y=a->atlas_row=0; }
}
Glyph *font_glyph(App*a,int size,int cp){
    size=tsize(size);
    uint32_t key=gkey(size,cp)?gkey(size,cp):1;
    uint32_t start=key%MAX_GLYPHS;
    for(uint32_t i=0;i<MAX_GLYPHS;i++){
        uint32_t idx=(start+i)%MAX_GLYPHS; Glyph*g=&a->glyphs[idx];
        if(!g->used){ break; }
        if(g->key==key) return g;
    }
    /* rasterize */
    float scale=stbtt_ScaleForPixelHeight(&a->font,size);
    int adv=0,lsb=0; stbtt_GetCodepointHMetrics(&a->font,cp,&adv,&lsb);
    int w=0,h=0,xo=0,yo=0; unsigned char *bmp=stbtt_GetCodepointBitmap(&a->font,0,scale,cp,&w,&h,&xo,&yo);
    if(w>ATLAS_W-2||h>ATLAS_H-2){ if(bmp)stbtt_FreeBitmap(bmp,NULL); return NULL; }
    if(a->atlas_x+w+1>ATLAS_W){ a->atlas_x=0; a->atlas_y+=a->atlas_row+1; a->atlas_row=0; }
    if(a->atlas_y+h+1>ATLAS_H){ memset(a->atlas,0,(size_t)ATLAS_W*ATLAS_H); memset(a->glyphs,0,sizeof(a->glyphs)); a->atlas_x=a->atlas_y=a->atlas_row=0; }
    int ax=a->atlas_x, ay=a->atlas_y;
    if(w>0&&h>0) for(int yy=0;yy<h;yy++) memcpy(a->atlas+(size_t)(ay+yy)*ATLAS_W+ax, bmp+(size_t)yy*w, w);
    a->atlas_x += w+1; if(h>a->atlas_row)a->atlas_row=h;
    if(bmp)stbtt_FreeBitmap(bmp,NULL);
    /* find a free slot (linear probe) */
    uint32_t idx=start; for(uint32_t i=0;i<MAX_GLYPHS;i++){ idx=(start+i)%MAX_GLYPHS; if(!a->glyphs[idx].used)break; }
    Glyph*g=&a->glyphs[idx];
    g->used=1; g->key=key; g->size=size; g->cp=cp; g->x=ax; g->y=ay; g->w=w; g->h=h; g->xoff=xo; g->yoff=yo;
    g->adv=(int)(adv*scale+0.5f);
    return g;
}
/* ---------------- translation table ----------------
 * <assets>/lang/en.txt: "<source>\t<translation>" per line. Open addressing
 * on an FNV hash; looked up for every string drawn, so it has to be cheap. */
static char *lang_buf; static const char **lang_k, **lang_v; static int lang_n, *lang_tab, lang_tn;
static unsigned lang_hash(const char*s){ unsigned h=2166136261u; while(*s){ h^=(unsigned char)*s++; h*=16777619u; } return h; }
const char *tr(const char*s){
    if(!lang_tn||!s||!*s) return s;
    unsigned k=lang_hash(s)&(unsigned)(lang_tn-1);
    while(lang_tab[k]>=0){ if(!strcmp(lang_k[lang_tab[k]],s)) return lang_v[lang_tab[k]]; k=(k+1)&(unsigned)(lang_tn-1); }
    return s;
}
static void lang_free(void){
    free(lang_buf); free(lang_k); free(lang_v); free(lang_tab);
    lang_buf=NULL; lang_k=lang_v=NULL; lang_tab=NULL; lang_n=lang_tn=0;
}
void lang_apply(App*a){
    lang_free();
    if(a->set.lang!=1) return;
    char path[512]; snprintf(path,sizeof(path),"%s/lang/en.txt",a->assets);
    FILE*f=fopen(path,"rb"); if(!f){ fprintf(stderr,"lang: %s missing, staying in Chinese\n",path); return; }
    fseek(f,0,SEEK_END); long sz=ftell(f); fseek(f,0,SEEK_SET);
    if(sz<=0||sz>(1<<20)){ fclose(f); return; }
    lang_buf=malloc((size_t)sz+1); if(!lang_buf){ fclose(f); return; }
    if(fread(lang_buf,1,(size_t)sz,f)!=(size_t)sz){ fclose(f); lang_free(); return; }
    fclose(f); lang_buf[sz]=0;
    int lines=1; for(long i=0;i<sz;i++) if(lang_buf[i]=='\n') lines++;
    lang_k=malloc(sizeof(char*)*(size_t)lines); lang_v=malloc(sizeof(char*)*(size_t)lines);
    if(!lang_k||!lang_v){ lang_free(); return; }
    for(char*p=lang_buf;p&&*p;){
        char*nl=strchr(p,'\n'); if(nl) *nl=0;
        size_t L=strlen(p); if(L&&p[L-1]=='\r') p[--L]=0;
        char*tab=strchr(p,'\t');
        if(*p!='#'&&tab&&tab!=p&&tab[1]){ *tab=0; lang_k[lang_n]=p; lang_v[lang_n]=tab+1; lang_n++; }
        p=nl?nl+1:NULL;
    }
    lang_tn=1; while(lang_tn<2*lang_n+2) lang_tn<<=1;
    lang_tab=malloc(sizeof(int)*(size_t)lang_tn); if(!lang_tab){ lang_free(); return; }
    for(int i=0;i<lang_tn;i++) lang_tab[i]=-1;
    for(int i=0;i<lang_n;i++){
        unsigned k=lang_hash(lang_k[i])&(unsigned)(lang_tn-1);
        while(lang_tab[k]>=0) k=(k+1)&(unsigned)(lang_tn-1);
        lang_tab[k]=i;
    }
    fprintf(stderr,"lang: %d English strings\n",lang_n);
}
int text_width(App*a,int size,const char*s){
    if(!s)return 0; s=tr(s); int w=0; const unsigned char*p=(const unsigned char*)s;
    while(*p){ int cp=utf8_next(&p); Glyph*g=font_glyph(a,size,cp); if(g)w+=g->adv; }
    return w;
}
static int font_ascent(App*a,int size){ size=tsize(size); int asc,desc,gap; stbtt_GetFontVMetrics(&a->font,&asc,&desc,&gap); return (int)(asc*stbtt_ScaleForPixelHeight(&a->font,size)+0.5f); }
void draw_text(App*a,int x,int y,int size,px_t color,const char*s){
    if(!s)return; s=tr(s); Canvas*c=&a->canvas; int base=y+font_ascent(a,size); const unsigned char*p=(const unsigned char*)s;
    while(*p){ int cp=utf8_next(&p); Glyph*g=font_glyph(a,size,cp); if(!g)continue;
        if(g->w>0&&g->h>0){ for(int yy=0;yy<g->h;yy++){ int dy=base+g->yoff+yy; if(dy<0||dy>=c->h)continue; px_t*row=c->p+(size_t)dy*c->stride; const uint8_t*src=a->atlas+(size_t)(g->y+yy)*ATLAS_W+g->x; for(int xx=0;xx<g->w;xx++){ int dx=x+g->xoff+xx; if(dx<0||dx>=c->w)continue; int al=src[xx]; if(al)row[dx]=blend(row[dx],color,al); } } }
        x+=g->adv;
    }
}
void draw_text_center(App*a,int cx,int y,int size,px_t color,const char*s){ int w=text_width(a,size,s); draw_text(a,cx-w/2,y,size,color,s); }
/* Height of a digit above the baseline: what the eye reads as the text's
 * size in a status bar ("18:52", "28%"), unlike the font's ascent. */
int text_cap(App*a,int size){
    size=tsize(size);
    int x0,y0,x1,y1;
    if(!stbtt_GetCodepointBox(&a->font,'0',&x0,&y0,&x1,&y1)) return (int)(size*0.7f+0.5f);
    return (int)(y1*stbtt_ScaleForPixelHeight(&a->font,size)+0.5f);
}
/* Text on a given baseline, so different sizes can share one line. */
void draw_text_base(App*a,int x,int base,int size,px_t color,const char*s){ draw_text(a,x,base-font_ascent(a,size),size,color,s); }
void draw_text_right(App*a,int rx,int y,int size,px_t color,const char*s){ int w=text_width(a,size,s); draw_text(a,rx-w,y,size,color,s); }
void draw_text_shadow(App*a,int x,int y,int size,px_t color,const char*s){ draw_text(a,x+1,y+2,size,rgb(0,0,0),s); draw_text(a,x,y,size,color,s); }
static void truncate_utf8(const char*s,int maxchars,char*out,int outsz){
    const unsigned char*p=(const unsigned char*)s; int n=0; int o=0;
    while(*p&&n<maxchars&&o<outsz-1){ int cp=utf8_next(&p); (void)cp; int len=(int)((const unsigned char*)p-(const unsigned char*)s); if(o+len>=outsz)break; memcpy(out+o,s,len); o+=len; s=(const char*)p; n++; }
    out[o]=0;
}
int draw_text_ellipsis(App*a,int cx,int y,int size,px_t color,const char*s,int maxw){
    if(!s)return 0; int w=text_width(a,size,s); if(w<=maxw){ draw_text(a,cx-w/2,y,size,color,s); return w; }
    char buf[512]; int n=(int)strlen(s); int best=0;
    for(int i=n-1;i>0;i--){ truncate_utf8(s,i,buf,sizeof(buf)); strncat(buf,"…",sizeof(buf)-strlen(buf)-1); int ww=text_width(a,size,buf); if(ww<=maxw){ best=ww; draw_text(a,cx-ww/2,y,size,color,buf); break; } }
    if(!best){ draw_text(a,cx-text_width(a,size,"…")/2,y,size,color,"…"); }
    return best;
}

/* ---------------- icons ----------------
 * Packs live in <assets>/icons/packs/<id>/; pack 0 ("classic") is the flat
 * <assets>/icons/ directory the launcher always had. Lookup order: the chosen
 * pack, the classic set, the Material pack (it covers every console, which
 * the classic set does not), then default.png. */
static const char *PACK_DIR[ICON_PACKS]={NULL,"material","phosphor","lucide"};
static const char *PACK_TITLE[ICON_PACKS]={"经典","Material","Phosphor","Lucide"};
static const char *icon_pack_id(int pack){ return pack==0?"classic":(pack>0&&pack<ICON_PACKS)?PACK_DIR[pack]:""; }
const char *icon_pack_title(int pack){ return (pack>=0&&pack<ICON_PACKS)?PACK_TITLE[pack]:"?"; }
void icons_reset(App*a){
    for(int i=0;i<a->nicons;i++){ if(a->icons[i].rgba) stbi_image_free(a->icons[i].rgba); }
    memset(a->icons,0,sizeof(a->icons)); a->nicons=0;
}
static unsigned char *icon_load(App*a,const char*name,int*w,int*h){
    char path[512]; int comp=0; unsigned char*px=NULL;
    int pk=a->set.icon_pack;
    if(pk>0&&pk<ICON_PACKS){
        snprintf(path,sizeof(path),"%s/icons/packs/%s/%s",a->assets,PACK_DIR[pk],name);
        if((px=stbi_load(path,w,h,&comp,4))) return px;
    }
    snprintf(path,sizeof(path),"%s/icons/%s",a->assets,name);
    if((px=stbi_load(path,w,h,&comp,4))) return px;
    if(!strcmp(name,"sm_recent.png")){
        snprintf(path,sizeof(path),"%s/icons/ap_clock.png",a->assets);
        if((px=stbi_load(path,w,h,&comp,4))) return px;
    }
    snprintf(path,sizeof(path),"%s/icons/packs/material/%s",a->assets,name);
    if((px=stbi_load(path,w,h,&comp,4))) return px;
    snprintf(path,sizeof(path),"%s/icons/default.png",a->assets);
    return stbi_load(path,w,h,&comp,4);
}
Icon *icon_get(App*a,const char*name){
    if(!name||!*name)return NULL;
    for(int i=0;i<a->nicons;i++) if(!strcmp(a->icons[i].name,name)) return a->icons[i].rgba?&a->icons[i]:NULL;
    if(a->nicons>=MAX_ICONS)return NULL;
    int w=0,h=0; unsigned char*px=icon_load(a,name,&w,&h);
    Icon*ic=&a->icons[a->nicons++]; memset(ic,0,sizeof(*ic));
    snprintf(ic->name,sizeof(ic->name),"%s",name);
    if(!px)return NULL;
    ic->w=w; ic->h=h; ic->rgba=px;
    int wb=0; int corners[4]={0,w-1,(h-1)*w,(h-1)*w+w-1};
    for(int k=0;k<4;k++){ unsigned char*q=px+(size_t)corners[k]*4; if(q[3]>200&&q[0]>230&&q[1]>230&&q[2]>230)wb++; }
    ic->invert=(wb>=3);
    /* Mono: every visible pixel is (near) white - a glyph meant to be tinted. */
    int mono=1, seen=0;
    for(size_t k=0;k<(size_t)w*h&&mono;k++){ unsigned char*q=px+k*4; if(q[3]<40)continue; seen++;
        if(q[0]<215||q[1]<215||q[2]<215) mono=0; }
    ic->mono=mono&&seen>0&&!ic->invert;
    fprintf(stderr,"icon %s %dx%d invert=%d\n",name,w,h,ic->invert);
    return ic;
}
void draw_icon(Canvas*c,Icon*ic,int x,int y,int size,px_t tint,int alpha){
    if(!ic||!ic->rgba||ic->w<1||ic->h<1)return;
    int dw=size,dh=size;
    float sc=(float)size/(float)ic->w; if(ic->h*sc>size)sc=(float)size/(float)ic->h;
    dw=(int)(ic->w*sc+0.5f); dh=(int)(ic->h*sc+0.5f); if(dw<1)dw=1; if(dh<1)dh=1;
    int ox=x+(size-dw)/2, oy=y+(size-dh)/2;
    for(int dy=0;dy<dh;dy++){
        int cy=oy+dy; if(cy<0||cy>=c->h)continue;
        float sy=(dh>1)?(float)dy*(ic->h-1)/(dh-1):0;
        int y0=(int)sy, y1=y0+1<ic->h?y0+1:y0; float fy=sy-y0;
        px_t*row=c->p+(size_t)cy*c->stride;
        for(int dx=0;dx<dw;dx++){
            int cx=ox+dx; if(cx<0||cx>=c->w)continue;
            float sx=(dw>1)?(float)dx*(ic->w-1)/(dw-1):0;
            int x0=(int)sx, x1=x0+1<ic->w?x0+1:x0; float fx=sx-x0;
            uint8_t*p00=ic->rgba+((size_t)y0*ic->w+x0)*4, *p10=ic->rgba+((size_t)y0*ic->w+x1)*4;
            uint8_t*p01=ic->rgba+((size_t)y1*ic->w+x0)*4, *p11=ic->rgba+((size_t)y1*ic->w+x1)*4;
            float a00=p00[3],a10=p10[3],a01=p01[3],a11=p11[3];
            float aa=(a00*(1-fx)+a10*fx)*(1-fy)+(a01*(1-fx)+a11*fx)*fy;
            px_t col;
            if(ic->invert){
                float lum=(p00[0]+p10[0]+p01[0]+p11[0])/1020.0f;
                aa*=(1.0f-lum); col=rgb(255,255,255);
            } else if(ic->mono){
                col=tint;
            } else {
                int rr=(int)((p00[0]*(1-fx)+p10[0]*fx)*(1-fy)+(p01[0]*(1-fx)+p11[0]*fx)*fy);
                int gg=(int)((p00[1]*(1-fx)+p10[1]*fx)*(1-fy)+(p01[1]*(1-fx)+p11[1]*fx)*fy);
                int bb=(int)((p00[2]*(1-fx)+p10[2]*fx)*(1-fy)+(p01[2]*(1-fx)+p11[2]*fx)*fy);
                col=rgb(rr,gg,bb);
            }
            int al=(int)(aa*alpha/255.0f); if(al>0)row[cx]=blend(row[cx],col,al);
        }
    }
}

/* ---------------- background / glow ---------------- */
/* ---------------- themes ---------------- */
static const Theme BUILTIN[2]={
    { "石墨","Graphite", 0,0,0,0, 0,0,0, 0,0, 0,0 },
    { "深蓝","Navy",     0,0,0,0, 0,0,0, 0,0, 0,0 },
};
static void builtin_colors(Theme*t,int i){
    if(i==0){
        t->text=rgb(244,244,245); t->dim=rgb(150,151,160); t->accent=rgb(226,87,76); t->accent2=rgb(255,150,140);
        t->bg_top=rgb(37,38,43); t->bg_bot=rgb(23,24,27); t->glow=rgb(110,110,120);
        t->tile_top=rgb(44,45,52); t->tile_bot=rgb(28,29,35); t->card_top=rgb(56,58,68); t->card_bot=rgb(30,31,38);
    } else {
        t->text=rgb(238,245,253); t->dim=rgb(168,190,214); t->accent=rgb(90,169,234); t->accent2=rgb(150,210,255);
        t->bg_top=rgb(22,48,79); t->bg_bot=rgb(11,21,36); t->glow=rgb(80,130,190);
        t->tile_top=rgb(30,42,58); t->tile_bot=rgb(17,25,38); t->card_top=rgb(34,50,70); t->card_bot=rgb(16,24,36);
    }
}
static int parse_hex(const char*v,px_t*out){
    while(*v==' '||*v=='\t') v++;
    if(*v=='#') v++;
    unsigned r,g,b; if(sscanf(v,"%2x%2x%2x",&r,&g,&b)!=3) return -1;
    *out=rgb((int)r,(int)g,(int)b); return 0;
}
static int cmp_str(const void*x,const void*y){ return strcmp(*(char*const*)x,*(char*const*)y); }
static void theme_parse(App*a,const char*path,const char*dir,const char*fallback){
    if(a->nthemes>=MAX_THEMES)return;
    FILE*f=fopen(path,"r"); if(!f)return;
    /* unspecified keys inherit from 石墨, so a theme can be a few lines */
    Theme t=a->themes[0]; t.name[0]=t.name_en[0]=0; t.bg_image[0]=0; t.font[0]=0; t.sound[0]=0; t.source[0]=0; t.icon_pack=-1; int bad=0;
    char line[160];
    while(fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        char*eq=strchr(line,'='); if(line[0]=='#'||!eq) continue;
        *eq=0; const char*k2=line; const char*v=eq+1;
        px_t*slot=
            !strcmp(k2,"text")?&t.text: !strcmp(k2,"dim")?&t.dim:
            !strcmp(k2,"accent")?&t.accent: !strcmp(k2,"accent2")?&t.accent2:
            !strcmp(k2,"bg_top")?&t.bg_top: !strcmp(k2,"bg_bottom")?&t.bg_bot:
            !strcmp(k2,"glow")?&t.glow: !strcmp(k2,"tile_top")?&t.tile_top:
            !strcmp(k2,"tile_bottom")?&t.tile_bot: !strcmp(k2,"card_top")?&t.card_top:
            !strcmp(k2,"card_bottom")?&t.card_bot: NULL;
        if(slot){ if(parse_hex(v,slot)) bad=1; }
        else if(!strcmp(k2,"name")) snprintf(t.name,sizeof(t.name),"%s",v);
        else if(!strcmp(k2,"name_en")) snprintf(t.name_en,sizeof(t.name_en),"%s",v);
        else if(!strcmp(k2,"background")&&*v) snprintf(t.bg_image,sizeof(t.bg_image),"%s/%s",dir,v);
        else if(!strcmp(k2,"font")&&*v){
            if(v[0]=='/') snprintf(t.font,sizeof(t.font),"%s",v);
            else snprintf(t.font,sizeof(t.font),"%s/%s",dir,v);
        }
        else if(!strcmp(k2,"sound")&&*v) snprintf(t.sound,sizeof(t.sound),"%s",v);
        else if(!strcmp(k2,"icons")){
            for(int ip=0;ip<ICON_PACKS;ip++) if(!strcasecmp(v,icon_pack_id(ip))) t.icon_pack=ip;
        }
    }
    fclose(f);
    if(!t.name[0]) snprintf(t.name,sizeof(t.name),"%s",fallback);
    if(!t.name_en[0]) snprintf(t.name_en,sizeof(t.name_en),"%s",t.name);
    snprintf(t.source,sizeof(t.source),"%s",path);
    if(bad) fprintf(stderr,"theme %s: bad colour value, check the file\n",path);
    a->themes[a->nthemes++]=t;
}
void themes_load(App*a){
    a->nthemes=0;
    for(int i=0;i<2;i++){
        a->themes[i]=BUILTIN[i]; builtin_colors(&a->themes[i],i);
        a->themes[i].bg_image[0]=0; a->themes[i].font[0]=0; a->themes[i].sound[0]=0; a->themes[i].icon_pack=-1;
        snprintf(a->themes[i].source,sizeof(a->themes[i].source),"builtin:%d",i);
        a->nthemes++;
    }
    char dir[400]; snprintf(dir,sizeof(dir),"%s/themes",a->assets);
    DIR*d=opendir(dir); if(!d) return;
    char*names[48]; int nn=0; struct dirent*e;
    char*folders[48]; int nf=0;
    while((e=readdir(d))&&nn<48){
        if(e->d_name[0]=='.')continue;
        size_t L=strlen(e->d_name);
        if(L>4&&!strcmp(e->d_name+L-4,".txt")&&strcasecmp(e->d_name,"README.txt")&&strcasecmp(e->d_name,"store.txt")) names[nn++]=strdup(e->d_name);
        else{
            char p[700]; snprintf(p,sizeof(p),"%s/%s/theme.txt",dir,e->d_name);
            if(access(p,R_OK)==0 && nf<48) folders[nf++]=strdup(e->d_name);
        }
    }
    closedir(d);
    qsort(names,(size_t)nn,sizeof(char*),cmp_str);
    for(int k=0;k<nn;k++){
        char path[700],stem[80]; snprintf(path,sizeof(path),"%s/%s",dir,names[k]);
        snprintf(stem,sizeof(stem),"%s",names[k]); char*dot=strrchr(stem,'.'); if(dot&&dot!=stem)*dot=0;
        theme_parse(a,path,dir,stem);
        free(names[k]);
    }
    qsort(folders,(size_t)nf,sizeof(char*),cmp_str);
    for(int k=0;k<nf;k++){
        char path[700],sub[500]; snprintf(path,sizeof(path),"%s/%s/theme.txt",dir,folders[k]);
        snprintf(sub,sizeof(sub),"%s/%s",dir,folders[k]);
        theme_parse(a,path,sub,folders[k]);
        free(folders[k]);
    }
    fprintf(stderr,"themes: %d\n",a->nthemes);
}
void theme_select(App*a,int idx){
    if(a->nthemes<=0) themes_load(a);
    if(idx<0||idx>=a->nthemes) idx=0;
    a->set.theme=idx;
    int ip=a->themes[idx].icon_pack;
    if(ip>=0&&ip<ICON_PACKS&&ip!=a->set.icon_pack){ a->set.icon_pack=ip; icons_reset(a); }
    if(a->fontdata) font_apply(a, a->themes[idx].font[0]?a->themes[idx].font:NULL);
    sfx_reload(a);
    build_bg(a);
}
const Theme *theme(App*a){
    if(a->set.high_contrast){
        static Theme hc; static int ready, base=-1;
        if(!ready){
            memset(&hc,0,sizeof(hc));
            snprintf(hc.name,sizeof(hc.name),"%s","高对比");
            snprintf(hc.name_en,sizeof(hc.name_en),"%s","High contrast");
            hc.text=rgb(255,255,255); hc.dim=rgb(205,205,205);
            hc.accent=rgb(255,214,0); hc.accent2=rgb(255,140,0);
            hc.bg_top=hc.bg_bot=rgb(0,0,0); hc.glow=rgb(0,0,0);
            hc.tile_top=rgb(24,24,24); hc.tile_bot=rgb(0,0,0);
            hc.card_top=rgb(28,28,28); hc.card_bot=rgb(0,0,0);
            hc.icon_pack=-1; ready=1;
        }
        /* High contrast changes colours only: keep the selected theme's font
         * and sound pack usable (they are not visible in the palette). */
        if(base!=a->set.theme&&a->nthemes>0){
            int bi=a->set.theme; if(bi<0||bi>=a->nthemes)bi=0;
            snprintf(hc.font,sizeof(hc.font),"%s",a->themes[bi].font);
            snprintf(hc.sound,sizeof(hc.sound),"%s",a->themes[bi].sound);
            base=a->set.theme;
        }
        return &hc;
    }
    if(a->nthemes<=0) themes_load(a);
    int i=a->set.theme; if(i<0||i>=a->nthemes) i=0;
    return &a->themes[i];
}

void build_bg(App*a){
    if(a->bg){ free(a->bg); a->bg=NULL; }
    a->bg=malloc((size_t)SCREEN_W*SCREEN_H*sizeof(px_t)); if(!a->bg)return;
    const Theme*T=theme(a);
    px_t top=T->bg_top, bot=T->bg_bot, accent=T->accent;
    /* A theme picture replaces gradient + paper texture: scaled to cover the
     * square screen, then pulled toward bg_bottom so text stays readable. */
    int pw=0,ph=0,pc=0; unsigned char*pic=T->bg_image[0]?stbi_load(T->bg_image,&pw,&ph,&pc,3):NULL;
    if(T->bg_image[0]&&!pic) fprintf(stderr,"theme background %s: cannot load\n",T->bg_image);
    /* paper texture */
    int tw=0,th=0,comp=0; unsigned char*tex=NULL; char tp[512]; snprintf(tp,sizeof(tp),"%s/tex/back5.png",a->assets); if(!pic) tex=stbi_load(tp,&tw,&th,&comp,3);
    float ps=pic?fmaxf((float)SCREEN_W/pw,(float)SCREEN_H/ph):1.0f;
    int pox=pic?(int)((pw*ps-SCREEN_W)/2):0, poy=pic?(int)((ph*ps-SCREEN_H)/2):0;
    for(int y=0;y<SCREEN_H;y++){
        int t=y*255/(SCREEN_H-1);
        px_t base=mix(top,bot,t);
        for(int x=0;x<SCREEN_W;x++){
            px_t c=base;
            if(pic){
                int sx=(int)((x+pox)/ps), sy=(int)((y+poy)/ps);
                if(sx>=pw)sx=pw-1; if(sy>=ph)sy=ph-1;
                const unsigned char*q=pic+((size_t)sy*pw+sx)*3;
                c=mix(rgb(q[0],q[1],q[2]),bot,110);
            }
            /* radial highlight top center */
            float dx=(x-360)/520.0f, dy=(y-40)/400.0f; float d=dx*dx+dy*dy;
            if(d<1) c=mix(c, T->glow, (int)((1-d)*28));
            /* texture overlay */
            if(tex&&tw>0&&th>0&&!a->set.high_contrast){ int tx=x%tw, ty=y%th; int v=tex[((size_t)ty*tw+tx)*3]; int delta=(v-128)*18/255; c=mix(c, delta>0?rgb(255,255,255):rgb(0,0,0), abs(delta)); }
            /* vignette */
            float vx=(x-360)/360.0f, vy=(y-360)/360.0f; float vd=sqrtf(vx*vx+vy*vy);
            if(!a->set.high_contrast&&vd>0.65f){ int k=(int)((vd-0.65f)*70); if(k>70)k=70; c=shade(c,100-k); }
            a->bg[(size_t)y*SCREEN_W+x]=c;
        }
    }
    if(tex)stbi_image_free(tex);
    if(pic)stbi_image_free(pic);

    /* Ambient glow, baked once. It used to be blended into every frame
     * (512x512 alpha per frame) which was a large part of the frame cost. */
    for(int y=0;y<SCREEN_H;y++){
        float dy=(y-336)/258.0f;
        px_t *row=a->bg+(size_t)y*SCREEN_W;
        if(a->set.high_contrast) continue;
        for(int x=0;x<SCREEN_W;x++){
            float dx=(x-360)/258.0f;
            float d=dx*dx+dy*dy;
            if(d>=1.0f) continue;
            float v=1.0f-d; int al=(int)(v*v*40.0f);
            if(al>0) row[x]=mix(row[x],accent,al);
        }
    }

    /* Card shadow mask: distance to the rounded card rect, blurred. */
    if(!a->shadow) a->shadow=malloc(SHADOW_W*SHADOW_H);
    if(a->shadow){
        const float hw=CARD_W/2.0f, hh=CARD_H/2.0f, rr=16.0f;
        for(int y=0;y<SHADOW_H;y++){
            float py=(y-SHADOW_DY)-hh+4.0f;
            float qy=fabsf(py)-(hh-rr); if(qy<0)qy=0;
            for(int x=0;x<SHADOW_W;x++){
                float px=(x-SHADOW_DX)-hw;
                float qx=fabsf(px)-(hw-rr); if(qx<0)qx=0;
                float d=sqrtf(qx*qx+qy*qy)-rr;
                int al=0;
                if(d>0){ float k=d/15.0f; al=(int)(expf(-k*k*1.5f)*135.0f); }
                a->shadow[(size_t)y*SHADOW_W+x]=(uint8_t)(al>255?255:al);
            }
        }
    }
    if(!a->glow){ a->glow=malloc(512*512); if(a->glow) memset(a->glow,0,512*512); }
}
void draw_card_shadow(App*a,int x,int y,int alpha){
    if(!a->shadow)return;
    Canvas*c=&a->canvas; int sx=x+SHADOW_DX, sy=y+SHADOW_DY;
    for(int yy=0;yy<SHADOW_H;yy++){
        int dy=sy+yy; if(dy<0||dy>=c->h)continue;
        const uint8_t*mrow=a->shadow+(size_t)yy*SHADOW_W;
        px_t*row=c->p+(size_t)dy*c->stride;
        for(int xx=0;xx<SHADOW_W;xx++){
            int m=mrow[xx]; if(!m)continue;
            int dx=sx+xx; if(dx<0||dx>=c->w)continue;
            int al=m*alpha/255; if(al>0) row[dx]=mix(row[dx],0,al);
        }
    }
}
void draw_glow(App*a,int cx,int cy,int radius,px_t color,int alpha){
    if(!a->glow)return;
    Canvas*c=&a->canvas; int sx=cx-256, sy=cy-256;
    for(int y=0;y<512;y++){ int dy=sy+y; if(dy<0||dy>=c->h)continue; px_t*row=c->p+(size_t)dy*c->stride;
        for(int x=0;x<512;x++){ int dx=sx+x; if(dx<0||dx>=c->w)continue; int m=a->glow[(size_t)y*512+x]; if(!m)continue; int al=m*alpha/255; if(al>0)row[dx]=blend(row[dx],color,al); } }
    (void)radius;
}

/* ---------------- cards ---------------- */
/* ---------------- no-cover sleeve ---------------- */
static int sleeve_fit(App*a,int size,const char*s,int maxw){
    char buf[192]; int best=0;
    for(int i=1;i<(int)sizeof(buf)-1&&s[i-1];i++){
        unsigned char nb=(unsigned char)s[i];
        if(nb && (nb&0xC0)==0x80) continue;
        memcpy(buf,s,i); buf[i]=0;
        if(text_width(a,size,buf)>maxw) break;
        best=i;
    }
    if(!best){ unsigned char c=(unsigned char)s[0]; int l=1; if((c&0xF0)==0xE0)l=3; else if((c&0xF8)==0xF0)l=4; else if((c&0xE0)==0xC0)l=2; best=l; }
    return best;
}
static int sleeve_wrap(App*a,int size,const char*s,int maxw,char out[][192],int maxlines){
    int n=0; const char*p=s;
    while(*p&&n<maxlines){
        int k=sleeve_fit(a,size,p,maxw);
        int m=k; while(m>0&&p[m-1]==' ')m--;
        memcpy(out[n],p,m); out[n][m]=0; n++;
        p+=k; while(*p==' ')p++;
    }
    return n;
}
/* Quiet typographic card for ROMs without artwork. */
void draw_placeholder_card(App*a,Canvas*c,int x,int y,Game*g){
    const Theme*T=theme(a);
    px_t top=T->card_top, bot=T->card_bot, accent=T->accent;
    vgrad_round(c,x,y,CARD_W,CARD_H,16,top,bot);
    System*s=(g->sys>=0&&g->sys<(uint32_t)a->nsys)?&a->systems[g->sys]:NULL;
    Icon*ic=s?icon_get(a,s->icon):NULL;
    if(ic) draw_icon(c,ic,x+CARD_W-150,y+26,138,rgb(255,255,255),34);
    fill_round(c,x+28,y+34,32,3,1,accent);
    const char*tt=disp_name(g->title_clean, g->title, sysconf_get(SC_SHOW_FILE));
    char lines[3][192];
    int nl=sleeve_wrap(a,24,tt,CARD_W-56,lines,3);
    int ty=y+CARD_H-80-nl*32;
    for(int i=0;i<nl;i++){ draw_text(a,x+28,ty,24,rgb(240,241,244),lines[i]); ty+=32; }
    fill_rect_alpha(c,x+28,y+CARD_H-56,CARD_W-56,1,rgb(255,255,255),34);
    draw_text(a,x+28,y+CARD_H-40,14,rgb(150,152,162),s?s->id:"");
}

/* Cover path: no shared state, safe to run on the decode thread.
 *
 * The cover keeps its own aspect ratio inside COVER_W x COVER_H; nothing is
 * stretched or blurred to fill the box (the old portrait card padded every
 * landscape cover with a blown-up, pixelated copy of itself). Scaling:
 *   - up, small source (pixel art, screenshots): nearest neighbour at the
 *     largest integer factor that fits, so pixels stay square and sharp;
 *   - up otherwise: bilinear, at most 1.6x, so a poor scan is not magnified
 *     into mush - a smaller sharp cover beats a big blurry one;
 *   - down: box filter (area average), so large scans do not alias. */
static px_t *build_card_cover(App*a,Game*g,int*ow,int*oh){
    unsigned char *px=NULL; int w=0,h=0,comp=0;
    if(g->cover_size>0 && a->pack)
        px=stbi_load_from_memory(a->pack+g->cover_off,(int)g->cover_size,&w,&h,&comp,3);
    if(!px && g->img[0]) px=stbi_load(g->img,&w,&h,&comp,3);
    if(!px) return NULL;
    if(w<8||h<8){ stbi_image_free(px); return NULL; }
    float sc=(float)COVER_W/w; if(h*sc>COVER_H) sc=(float)COVER_H/h;
    int tw,th; int mode;                       /* 0 box, 1 nearest, 2 bilinear */
    if(sc<1.0f){ mode=0; }
    else if(w<=256&&h<=256&&(int)sc>=2){ mode=1; sc=(float)(int)sc; }
    else { mode=2; if(sc>1.6f) sc=1.6f; }
    tw=(int)(w*sc+0.5f); th=(int)(h*sc+0.5f);
    if(tw<1)tw=1; if(th<1)th=1; if(tw>COVER_W)tw=COVER_W; if(th>COVER_H)th=COVER_H;
    px_t*out=malloc((size_t)tw*th*sizeof(px_t)); if(!out){ stbi_image_free(px); return NULL; }
    for(int y=0;y<th;y++){
        for(int x=0;x<tw;x++){
            int r=0,gg=0,b=0;
            if(mode==1){
                const unsigned char*q=px+((size_t)(y*h/th)*w+(size_t)(x*w/tw))*3; r=q[0]; gg=q[1]; b=q[2];
            } else if(mode==0){
                int x0=x*w/tw, x1=(x+1)*w/tw, y0=y*h/th, y1=(y+1)*h/th;
                if(x1<=x0)x1=x0+1; if(y1<=y0)y1=y0+1;
                int n=0;
                for(int yy=y0;yy<y1;yy++){ const unsigned char*q=px+((size_t)yy*w+x0)*3;
                    for(int xx=x0;xx<x1;xx++,q+=3){ r+=q[0]; gg+=q[1]; b+=q[2]; n++; } }
                r/=n; gg/=n; b/=n;
            } else {
                float fx=(tw>1)?(float)x*(w-1)/(tw-1):0, fy=(th>1)?(float)y*(h-1)/(th-1):0;
                int x0=(int)fx, y0=(int)fy, x1=x0+1<w?x0+1:x0, y1=y0+1<h?y0+1:y0; float rx=fx-x0, ry=fy-y0;
                const unsigned char*p00=px+((size_t)y0*w+x0)*3,*p10=px+((size_t)y0*w+x1)*3,*p01=px+((size_t)y1*w+x0)*3,*p11=px+((size_t)y1*w+x1)*3;
                r=(int)((p00[0]*(1-rx)+p10[0]*rx)*(1-ry)+(p01[0]*(1-rx)+p11[0]*rx)*ry);
                gg=(int)((p00[1]*(1-rx)+p10[1]*rx)*(1-ry)+(p01[1]*(1-rx)+p11[1]*rx)*ry);
                b=(int)((p00[2]*(1-rx)+p10[2]*rx)*(1-ry)+(p01[2]*(1-rx)+p11[2]*rx)*ry);
            }
            out[(size_t)y*tw+x]=rgb(r,gg,b);
        }
    }
    stbi_image_free(px);
    *ow=tw; *oh=th;
    return out;
}
int game_has_cover(App*a,const Game*g){ return (g->cover_size>0 && a->pack) || g->img[0]; }
/* ---------------- async cover decode ---------------- */
static pthread_mutex_t card_mtx=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t card_cv=PTHREAD_COND_INITIALIZER;
static int card_req[16], card_nreq, card_quit, card_thread_started;
static pthread_t card_thread;
static int card_pending[24], card_npend;
static struct { int game; px_t *card; int w, h; } card_ready[24];
static int card_nready;

static int pending_has_locked(int game){ for(int i=0;i<card_npend;i++) if(card_pending[i]==game)return 1; return 0; }
static void pending_del_locked(int game){
    for(int i=0;i<card_npend;i++) if(card_pending[i]==game){ memmove(card_pending+i,card_pending+i+1,(size_t)(card_npend-i-1)*sizeof(int)); card_npend--; return; }
}
static void *card_worker(void*arg){
    App*a=(App*)arg;
    for(;;){
        pthread_mutex_lock(&card_mtx);
        while(!card_quit&&card_nreq==0) pthread_cond_wait(&card_cv,&card_mtx);
        if(card_quit){ pthread_mutex_unlock(&card_mtx); break; }
        /* Pop the newest queued request so fast scrolling decodes the
         * currently highlighted game first instead of stale ones. */
        int game=card_req[--card_nreq];
        pthread_mutex_unlock(&card_mtx);
        int cw=0,ch=0;
        px_t*card=build_card_cover(a,&a->games[game],&cw,&ch);
        pthread_mutex_lock(&card_mtx);
        if(card_nready<24){
            card_ready[card_nready].game=game; card_ready[card_nready].card=card;
            card_ready[card_nready].w=cw; card_ready[card_nready].h=ch; card_nready++; card=NULL;
        } else {
            pending_del_locked(game);
        }
        pthread_mutex_unlock(&card_mtx);
        if(card) free(card);
    }
    return NULL;
}
static void card_enqueue(App*a,int game){
    pthread_mutex_lock(&card_mtx);
    if(pending_has_locked(game)){ pthread_mutex_unlock(&card_mtx); return; }
    if(!card_thread_started){
        if(pthread_create(&card_thread,NULL,card_worker,a)!=0){ pthread_mutex_unlock(&card_mtx); return; }
        card_thread_started=1;
    }
    if(card_nreq>=16){
        /* Drop the oldest unstarted request so pending never leaks or stalls. */
        int dropped=card_req[0];
        memmove(card_req,card_req+1,(size_t)(card_nreq-1)*sizeof(int));
        card_nreq--;
        pending_del_locked(dropped);
    }
    if(card_npend<24){
        card_pending[card_npend++]=game;
        card_req[card_nreq++]=game;
        pthread_cond_signal(&card_cv);
    }
    pthread_mutex_unlock(&card_mtx);
}
static Card *card_slot(App*a,int game,px_t*card,int w,int h){
    int slot=-1; uint64_t oldest=~0ULL;
    for(int i=0;i<MAX_CARDS;i++){ if(!a->cards[i].used){slot=i;break;} if(a->cards[i].last<oldest){oldest=a->cards[i].last;slot=i;} }
    if(slot<0)return NULL;
    Card*cd=&a->cards[slot]; if(cd->card)free(cd->card); memset(cd,0,sizeof(*cd));
    cd->used=1; cd->game=game; cd->card=card; cd->w=w; cd->h=h; cd->last=now_ms();
    return cd;
}
static void card_install_ready(App*a){
    for(;;){
        pthread_mutex_lock(&card_mtx);
        if(card_nready==0){ pthread_mutex_unlock(&card_mtx); return; }
        int game=card_ready[0].game; px_t*card=card_ready[0].card; int w=card_ready[0].w, h=card_ready[0].h;
        memmove(card_ready,card_ready+1,(size_t)(card_nready-1)*sizeof(card_ready[0])); card_nready--;
        pending_del_locked(game);
        pthread_mutex_unlock(&card_mtx);
        /* A cover that failed to decode is cached as "none" (card NULL) so
         * it is not requested again every frame. */
        card_slot(a,game,card,w,h);
        a->dirty=1;
    }
}
Card *card_get(App*a,int game){
    if(game<0||game>=a->ngames)return NULL;
    card_install_ready(a);
    for(int i=0;i<MAX_CARDS;i++) if(a->cards[i].used && a->cards[i].game==game){
        a->cards[i].last=now_ms();
        return a->cards[i].card?&a->cards[i]:NULL;
    }
    /* Never block the frame on a JPEG: decode in the worker. */
    if(game_has_cover(a,&a->games[game])) card_enqueue(a,game);
    return NULL;
}
/* 1 when the cover is decoded or known missing, 0 while still loading. */
int card_settled(App*a,int game){
    for(int i=0;i<MAX_CARDS;i++) if(a->cards[i].used && a->cards[i].game==game) return 1;
    return !game_has_cover(a,&a->games[game]);
}
void cards_prefetch(App*a){ (void)a; }

static void bmp_le16(unsigned char *p, unsigned v){
    p[0]=(unsigned char)(v&255u); p[1]=(unsigned char)((v>>8)&255u);
}
static void bmp_le32(unsigned char *p, unsigned v){
    p[0]=(unsigned char)(v&255u); p[1]=(unsigned char)((v>>8)&255u);
    p[2]=(unsigned char)((v>>16)&255u); p[3]=(unsigned char)((v>>24)&255u);
}
void save_bmp(Canvas*c,const char*path){
    FILE*f=fopen(path,"wb"); if(!f)return; int row=(c->w*3+3)&~3; unsigned char hdr[54]={0}; int fs=54+row*c->h;
    /* hdr is not int-aligned at every field. Write the BMP header as bytes. */
    hdr[0]='B'; hdr[1]='M';
    bmp_le32(hdr+2,(unsigned)fs); bmp_le32(hdr+10,54); bmp_le32(hdr+14,40);
    bmp_le32(hdr+18,(unsigned)c->w); bmp_le32(hdr+22,(unsigned)c->h);
    bmp_le16(hdr+26,1); bmp_le16(hdr+28,24); bmp_le32(hdr+34,(unsigned)(row*c->h));
    fwrite(hdr,1,54,f); unsigned char*line=calloc(1,row);
    for(int y=c->h-1;y>=0;y--){ px_t*p=c->p+(size_t)y*c->stride; for(int x=0;x<c->w;x++){ px_t v=p[x]; line[x*3]=(v&255); line[x*3+1]=((v>>8)&255); line[x*3+2]=((v>>16)&255); } fwrite(line,1,row,f); }
    free(line); fclose(f);
}

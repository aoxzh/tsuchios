/* Shared drawing vocabulary: palette, selected row, scrollbar, status bar,
 * page header and text fitting. No screen state is owned here. */
#include "tsuchi.h"
#include "ui_internal.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

Pal ui_pal(App*a){
    const Theme*t=theme(a); Pal p={ t->text, t->dim, t->accent, t->accent2 };
    return p;
}

void ui_dim(App*a,int alpha){
    Canvas*c=&a->canvas; for(int y=0;y<c->h;y++){ px_t*row=c->p+(size_t)y*c->stride; for(int x=0;x<c->w;x++) row[x]=mix(row[x],0,alpha); }
}

void ui_sel_row(App*a,int x,int y,int w,int h){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    fill_round_alpha(c,x,y,w,h,12,p.accent,20);
    stroke_round(c,x,y,w,h,12,p.accent,64);
    fill_round(c,x,y,3,h,2,p.accent);
}

void ui_scrollbar(App*a,int y,int h,int shown,int total,int sel){
    if(total<=shown||shown<1) return;
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    int th=h*shown/total; if(th<24)th=24;
    if(sel<0)sel=0; if(sel>=total)sel=total-1;
    int ty=y+(h-th)*sel/(total>1?total-1:1);
    fill_round_alpha(c,700,y,4,h,2,p.text,16);
    fill_round(c,700,ty,4,th,2,p.accent);
}

const char *ui_disp_title(Game*g){
    return disp_name(g->title_clean, g->title, sysconf_get(SC_SHOW_FILE));
}

void ui_header(App*a,Pal p){
    Canvas*c=&a->canvas; time_t t=time(NULL); struct tm tm; localtime_r(&t,&tm);
    /* One layout rule instead of hand-placed pixels: every element is centred
     * on the line SB_CY, text by its digit height, icons by their box; the
     * time and the date share a baseline; the right cluster is laid out from
     * the right edge with fixed gaps. The battery is drawn, not a bitmap, with
     * the same 2 px rounded stroke as the line icons (the old PNG was a 1 px
     * hairline and sat on its own baseline). */
    enum { SB_CY=33, SB_L=28, SB_R=692, SB_GAP=10, SB_TXT=14 };
    char buf[64]="";
    clock_format(tm.tm_hour,tm.tm_min,sysconf_get(SC_HOUR12),buf,sizeof(buf));
    int base=SB_CY+text_cap(a,22)/2;
    draw_text_base(a,SB_L,base,22,p.text,buf);
    int x=SB_L+text_width(a,22,buf)+12;
    static const char*wd[]={"周日","周一","周二","周三","周四","周五","周六"};
    snprintf(buf,sizeof(buf),tr("%d月%d日 %s"),tm.tm_mon+1,tm.tm_mday,tr(wd[tm.tm_wday]));
    draw_text_base(a,x,base,SB_TXT,p.dim,buf);

    int r=SB_R;
    if(sysconf_get(SC_BATTERY_PCT)){
        snprintf(buf,sizeof(buf),"%d%%",a->battery);
        int w=text_width(a,SB_TXT,buf);
        draw_text_base(a,r-w,SB_CY+text_cap(a,SB_TXT)/2,SB_TXT,p.dim,buf);
        r-=w+6;
    }
    {   /* battery: 25x13 body, 2 px stroke, 2x5 tip, level inset 2 px */
        const int bw=25,bh=13; int bx=r-bw-3, by=SB_CY-bh/2;
        stroke_round(c,bx,by,bw,bh,4,p.text,235);
        stroke_round(c,bx+1,by+1,bw-2,bh-2,3,p.text,235);
        fill_round(c,bx+bw+1,SB_CY-2,2,5,1,p.text);
        int lv=a->battery<0?0:a->battery>100?100:a->battery;
        int fw=(bw-8)*lv/100; if(lv>0&&fw<2)fw=2;
        px_t bc=battery_low_at(a->battery,sysconf_get(SC_LOW_BAT))?rgb(235,80,70):p.text;
        if(fw>0) fill_round(c,bx+4,by+4,fw,bh-8,1,bc);
        r=bx-SB_GAP;
    }
    Icon*wf=icon_get(a,a->wifi?"status_wifi.png":"status_wifi_off.png");
    if(wf){ draw_icon(c,wf,r-18,SB_CY-9,18,p.text,255); r-=18+SB_GAP; }
    if(a->bt_state){ Icon*bt=icon_get(a,"status_bt.png"); if(bt){ draw_icon(c,bt,r-16,SB_CY-8,16,p.text,255); r-=16+SB_GAP; } }
}

void ui_page_header(App*a,Pal p,const char*title,const char*sub){
    ui_header(a,p);
    draw_text(a,40,56,32,p.text,title);
    fill_round(&a->canvas,40,102,56,3,1,p.accent);
    if(sub&&sub[0]){
        char fit[192];
        const char*s=ui_fit_text(a,14,sub,640,fit,sizeof(fit));
        draw_text(a,40,112,14,p.dim,s);
    }
}

const char *ui_fit_text(App*a,int size,const char*s,int maxw,char*out,int n){
    if(text_width(a,size,s)<=maxw) return s;
    int ell=text_width(a,size,"\xE2\x80\xA6"); int best=0;
    for(int i=1;s[i-1]&&i<n-4;i++){
        if(((unsigned char)s[i]&0xC0)==0x80) continue;
        memcpy(out,s,i); out[i]=0;
        if(text_width(a,size,out)+ell>maxw) break;
        best=i;
    }
    memcpy(out,s,best); memcpy(out+best,"\xE2\x80\xA6",4);
    return out;
}

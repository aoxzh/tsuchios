/* Book shelf and plain-text reader. The shelf lists .txt files from the
 * usual Books directories; the reader paginates at 18 lines per page using
 * the launcher's font metrics. */
#include "tsuchi.h"
#include "ui_internal.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <dirent.h>

static int u8len(unsigned char c){ if((c&0xF8)==0xF0)return 4; if((c&0xF0)==0xE0)return 3; if((c&0xE0)==0xC0)return 2; return 1; }
void ui_books_scan(App*a){
    a->nbooks=0; a->book_sel=0;
    const char *dirs[]={"/mnt/sdcard/Books","/mnt/sdcard/books","/mnt/sdcard/tsuchi/books"};
    for(int d=0;d<3;d++){
        DIR*dir=opendir(dirs[d]); if(!dir)continue;
        struct dirent*e;
        while((e=readdir(dir)) && a->nbooks<16){
            if(e->d_name[0]=='.')continue;
            const char*ext=strrchr(e->d_name,'.'); if(!ext||strcasecmp(ext,".txt"))continue;
            char path[256]; snprintf(path,sizeof(path),"%s/%s",dirs[d],e->d_name);
            struct stat st; if(stat(path,&st)||!S_ISREG(st.st_mode))continue;
            int dup=0; for(int i=0;i<a->nbooks;i++) if(!strcasecmp(a->books[i],path)){dup=1;break;}
            if(!dup)snprintf(a->books[a->nbooks++],sizeof(a->books[0]),"%s",path);
        }
        closedir(dir);
    }
}
static int book_next_line(App*a,int pos,char*out,int cap){
    if(pos>=a->book_len)return pos;
    char line[256]; int ll=0,p=pos;
    while(p<a->book_len){
        if(a->book_text[p]=='\n'){p++;break;}
        if(a->book_text[p]=='\r'){p++;continue;}
        int cl=u8len((unsigned char)a->book_text[p]); if(p+cl>a->book_len)cl=1;
        if(ll+cl>=250)break;
        char tmp[256]; memcpy(tmp,line,ll); memcpy(tmp+ll,a->book_text+p,cl); tmp[ll+cl]=0;
        if(ll>0&&text_width(a,18,tmp)>640)break;
        memcpy(line+ll,a->book_text+p,cl); ll+=cl; p+=cl;
    }
    if(out&&cap>0){ int k=ll<cap-1?ll:cap-1; memcpy(out,line,k); out[k]=0; }
    return p;
}
void ui_book_open(App*a){
    if(a->book_sel<0||a->book_sel>=a->nbooks)return;
    FILE*f=fopen(a->books[a->book_sel],"rb"); if(!f)return;
    fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET);
    if(n<0)n=0; if(n>2*1024*1024)n=2*1024*1024;
    char*t=malloc((size_t)n+1); if(!t){fclose(f);return;}
    size_t got=fread(t,1,(size_t)n,f); fclose(f); t[got]=0;
    free(a->book_text); a->book_text=t; a->book_len=(int)got;
    snprintf(a->book_title,sizeof(a->book_title),"%s",path_basename(a->books[a->book_sel]));
    a->book_page=0; a->book_pages=0; int pos=0;
    while(pos<a->book_len&&a->book_pages<128){
        a->book_offsets[a->book_pages++]=pos;
        for(int line=0;line<18&&pos<a->book_len;line++) pos=book_next_line(a,pos,NULL,0);
    }
    if(a->book_pages==0)a->book_pages=1;
    a->screen=SCR_READER; a->dirty=1;
}
void ui_draw_books(App*a){
    Pal p=ui_pal(a);
    ui_page_header(a,p,"阅读",NULL);
    if(a->nbooks==0){
        draw_text_center(a,360,300,22,p.text,"未找到 .txt 书籍");
        draw_text_center(a,360,340,16,p.dim,"把文本放到 /mnt/sdcard/Books");
        draw_text_center(a,360,370,16,p.dim,"支持 UTF-8 中文");
    } else {
        int start=0; if(a->book_sel>7)start=a->book_sel-7; if(start>a->nbooks-8)start=a->nbooks-8; if(start<0)start=0;
        for(int j=0;j<8;j++){
            int i=start+j; if(i>=a->nbooks)break;
            int y=130+j*60; int sel=(i==a->book_sel);
            if(sel) ui_sel_row(a,28,y,664,50);
            draw_text(a,52,y+9,20,sel?p.text:p.dim,path_basename(a->books[i]));
        }
        ui_scrollbar(a,130,480,8,a->nbooks,a->book_sel);
    }
    static const char *hk[]={"A","B"};
    static const char *hl[]={"打开","返回"};
    ui_footer_hints(a,p,664,hk,hl,2);
}
void ui_draw_reader(App*a){
    Pal p=ui_pal(a); Canvas*c=&a->canvas;
    ui_header(a,p);
    draw_text_ellipsis(a,360,52,28,p.text,a->book_title[0]?a->book_title:"阅读",580);
    fill_round(c,40,96,56,3,1,p.accent);
    int pages=a->book_pages>0?a->book_pages:1;
    char pg[64]; snprintf(pg,sizeof(pg),"%d / %d",a->book_page+1,pages);
    draw_text_right(a,680,56,15,p.dim,pg);
    int pos=(a->book_page<a->book_pages)?a->book_offsets[a->book_page]:0;
    for(int i=0;i<18&&pos<a->book_len;i++){
        char line[256]; pos=book_next_line(a,pos,line,sizeof(line));
        draw_text(a,40,120+i*30,18,p.text,line);
    }
    static const char *hk[]={"↑↓","A","B"};
    static const char *hl[]={"翻页","翻页","返回"};
    ui_footer_hints(a,p,676,hk,hl,3);
}

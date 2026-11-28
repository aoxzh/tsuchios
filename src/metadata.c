/* Offline metadata for the game info page: no network, no database.
 *
 * Sources, in order:
 *   1. gamelist.xml in the ROM's folder (EmulationStation/Knulli/Batocera
 *      format), matched by <path> (relative "./name" or basename).
 *   2. <rom>.txt / <stem>.txt next to the ROM, for a plain description.
 *   3. a local screenshot: media/screenshots, media/images, Imgs,
 *      /mnt/sdcard/Screenshots, /mnt/sdcard/screenshots, ...
 * The image/video fields come back as absolute paths that exist.
 *
 * Kept free of UI/display dependencies so tools/tests/test-metadata.sh can
 * compile it on the host. */
#define _GNU_SOURCE
#include "tsuchi.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

static void unescape(char *s){
    char *r=s,*w=s;
    while(*r){
        if(!strncmp(r,"&amp;",5)){ *w++='&'; r+=5; }
        else if(!strncmp(r,"&lt;",4)){ *w++='<'; r+=4; }
        else if(!strncmp(r,"&gt;",4)){ *w++='>'; r+=4; }
        else if(!strncmp(r,"&quot;",6)){ *w++='"'; r+=6; }
        else if(!strncmp(r,"&#39;",5)||!strncmp(r,"&apos;",6)){ *w++='\''; r+= (r[3]=='9'?5:6); }
        else *w++=*r++;
    }
    *w=0;
}
/* <tag>text</tag> inside one <game> block. */
static int tag_value(const char *block,const char *tag,char *out,int n){
    char open[64],close[64];
    snprintf(open,sizeof(open),"<%s>",tag);
    snprintf(close,sizeof(close),"</%s>",tag);
    const char *a=strstr(block,open); if(!a) return 0;
    a+=strlen(open);
    const char *b=strstr(a,close); if(!b) return 0;
    size_t len=(size_t)(b-a); if(len>(size_t)n-1)len=(size_t)n-1;
    memcpy(out,a,len); out[len]=0; str_trim(out); unescape(out);
    return out[0]?1:0;
}
static int path_matches(const char *v,const char *rom){
    char tmp[600]; snprintf(tmp,sizeof(tmp),"%s",v); str_trim(tmp);
    if(tmp[0]=='.'&&tmp[1]=='/') memmove(tmp,tmp+2,strlen(tmp+2)+1);
    if(tmp[0]=='/') return !strcmp(tmp,rom);
    return !strcasecmp(path_basename(tmp),path_basename(rom));
}

int meta_load(const char *rom, GameMeta *m){
    memset(m,0,sizeof(*m));
    if(!rom||!*rom) return 0;
    char dir[600],stem[300];
    path_dirname(rom,dir,sizeof(dir));
    path_stem(rom,stem,sizeof(stem));

    /* 1. gamelist.xml */
    char gl[700]; snprintf(gl,sizeof(gl),"%s/gamelist.xml",dir);
    char *xml=NULL; size_t xlen=0;
    if(read_text_file(gl,&xml,&xlen)==0){
        const char *p=xml;
        while((p=strstr(p,"<game"))!=NULL){
            const char *end=strstr(p,"</game>");
            if(!end) break;
            size_t blen=(size_t)(end-p)+7;
            char *block=malloc(blen+1);
            if(block){
                memcpy(block,p,blen); block[blen]=0;
                char path[600]="";
                if(tag_value(block,"path",path,sizeof(path))&&path_matches(path,rom)){
                    tag_value(block,"name",m->name,sizeof(m->name));
                    tag_value(block,"desc",m->desc,sizeof(m->desc));
                    tag_value(block,"genre",m->genre,sizeof(m->genre));
                    tag_value(block,"developer",m->developer,sizeof(m->developer));
                    tag_value(block,"publisher",m->publisher,sizeof(m->publisher));
                    tag_value(block,"releasedate",m->release,sizeof(m->release));
                    tag_value(block,"rating",m->rating,sizeof(m->rating));
                    tag_value(block,"players",m->players,sizeof(m->players));
                    tag_value(block,"image",m->image,sizeof(m->image));
                    if(!m->image[0]) tag_value(block,"thumbnail",m->image,sizeof(m->image));
                    tag_value(block,"video",m->video,sizeof(m->video));
                }
                free(block);
            }
            p=end+7;
        }
        free(xml);
    }

    /* 2. plain description sidecar */
    if(!m->desc[0]){
        const char *cand[]={NULL,NULL,NULL};
        char a[700],b[700],c[700];
        snprintf(a,sizeof(a),"%s/%s.txt",dir,stem);
        snprintf(b,sizeof(b),"%s/%s.txt",dir,path_basename(rom));
        snprintf(c,sizeof(c),"%s/%s.desc",dir,stem);
        cand[0]=a; cand[1]=b; cand[2]=c;
        for(int i=0;i<3&&!m->desc[0];i++){
            char *txt=NULL; size_t len=0;
            if(read_text_file(cand[i],&txt,&len)==0){
                size_t n=len<sizeof(m->desc)-1?len:sizeof(m->desc)-1;
                memcpy(m->desc,txt,n); m->desc[n]=0; str_trim(m->desc);
                free(txt);
            }
        }
    }
    m->has_desc=m->desc[0]!=0;

    /* 3. resolve the image: gamelist path first, then local screenshots */
    char img[700]="";
    if(m->image[0]){
        if(m->image[0]=='/') snprintf(img,sizeof(img),"%s",m->image);
        else {
            const char *rel=m->image;
            if(rel[0]=='.'&&rel[1]=='/') rel+=2;
            snprintf(img,sizeof(img),"%s/%s",dir,rel);
        }
        if(!file_readable(img)) img[0]=0;
    }
    if(!img[0]){
        static const char *subs[]={"media/screenshots","media/images","Screenshots","screenshots","Imgs","",NULL};
        static const char *exts[]={"png","jpg","jpeg",NULL};
        char cand[700];
        for(int s=0;subs[s]&&!img[0];s++){
            for(int e=0;exts[e]&&!img[0];e++){
                if(subs[s][0]) snprintf(cand,sizeof(cand),"%s/%s/%s.%s",dir,subs[s],stem,exts[e]);
                else snprintf(cand,sizeof(cand),"%s/%s.%s",dir,stem,exts[e]);
                if(file_readable(cand)) snprintf(img,sizeof(img),"%s",cand);
            }
        }
    }
    if(!img[0]){
        static const char *gd[]={"/mnt/sdcard/Screenshots","/mnt/sdcard/screenshots",
                                 "/mnt/sdcard/tsuchi/shots",NULL};
        static const char *exts[]={"png","jpg","jpeg",NULL};
        char cand[700];
        for(int d=0;gd[d]&&!img[0];d++) for(int e=0;exts[e]&&!img[0];e++){
            snprintf(cand,sizeof(cand),"%s/%s.%s",gd[d],stem,exts[e]);
            if(file_readable(cand)) snprintf(img,sizeof(img),"%s",cand);
        }
    }
    if(img[0]){ snprintf(m->image,sizeof(m->image),"%s",img); m->has_image=1; }
    else m->image[0]=0;

    /* 4. video: a streaming URL from the scraper, or a local file that exists */
    if(m->video[0]){
        if(!strncmp(m->video,"http://",7)||!strncmp(m->video,"https://",8)){
            m->has_video=1;            /* handed to the external player as-is */
        } else {
            char v[700];
            if(m->video[0]=='/') snprintf(v,sizeof(v),"%s",m->video);
            else {
                const char *rel=m->video;
                if(rel[0]=='.'&&rel[1]=='/') rel+=2;
                snprintf(v,sizeof(v),"%s/%s",dir,rel);
            }
            if(file_readable(v)){ snprintf(m->video,sizeof(m->video),"%s",v); m->has_video=1; }
            else m->video[0]=0;
        }
    }
    /* 4b. local preview clips: media/videos/<stem>.(mp4|webm|mkv|m4v) */
    if(!m->has_video){
        static const char *subs[]={"media/videos","media/video","videos","media","",NULL};
        static const char *exts[]={"mp4","webm","mkv","m4v",NULL};
        char cand[700];
        for(int s=0;subs[s]&&!m->has_video;s++) for(int e=0;exts[e]&&!m->has_video;e++){
            if(subs[s][0]) snprintf(cand,sizeof(cand),"%s/%s/%s.%s",dir,subs[s],stem,exts[e]);
            else snprintf(cand,sizeof(cand),"%s/%s.%s",dir,stem,exts[e]);
            if(file_readable(cand)){ snprintf(m->video,sizeof(m->video),"%s",cand); m->has_video=1; }
        }
    }
    return m->has_desc||m->has_image||m->has_video||m->name[0]||m->genre[0]||m->developer[0];
}

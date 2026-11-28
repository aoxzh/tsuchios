/* Optional online metadata scraper.
 *
 * The user configures <config>/scraper.conf (over SSH, or from the Settings
 * scraper page):
 *
 *   url=https://api.screenscraper.fr/api2/jeuInfos.php?...&romnom=%NAME%&crc=%CRC%&systemeid=%SYSTEMEID%
 *   header=                      # optional extra curl -H value
 *   system.FC=3                  # ScreenScraper systemeid mapping
 *   system.SFC=4
 *
 * The endpoint must answer JSON. Both a flat object (name/description/image/...)
 * and the ScreenScraper shape (response.jeu.noms[].text, synopsis, medias...) are
 * accepted. The answer is cached into <romdir>/gamelist.xml and a screenshot in
 * <romdir>/media/screenshots/; metadata.c then reads it offline.
 *
 * curl/wget are external, like the rest of the OS; TSUCHI_CURL overrides the
 * command for the host test. No network code is linked in. */
#define _GNU_SOURCE
#include "tsuchi.h"
#include "paths.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/stat.h>
#include <stdint.h>
#include <stdarg.h>

typedef struct {
    char url[1200], header[400];
    char syskey[16][24], sysval[16][16];
    int nsys;
} ScrapeConf;

static int conf_read(const char*config_dir,ScrapeConf*c){
    memset(c,0,sizeof(*c));
    char p[700]; snprintf(p,sizeof(p),"%s/scraper.conf",config_dir);
    FILE*f=fopen(p,"r"); if(!f)return -1;
    char line[1400];
    while(fgets(line,sizeof(line),f)){
        str_trim(line); if(!line[0]||line[0]=='#')continue;
        char*eq=strchr(line,'='); if(!eq)continue;
        *eq=0; char*k=line,*v=eq+1; str_trim(k); str_trim(v);
        if(!strcmp(k,"url"))snprintf(c->url,sizeof(c->url),"%s",v);
        else if(!strcmp(k,"header"))snprintf(c->header,sizeof(c->header),"%s",v);
        else if(!strncmp(k,"system.",7)&&c->nsys<16){
            snprintf(c->syskey[c->nsys],sizeof(c->syskey[0]),"%s",k+7);
            snprintf(c->sysval[c->nsys],sizeof(c->sysval[0]),"%s",v);
            c->nsys++;
        }
    }
    fclose(f);
    return c->url[0]?0:-1;
}
static const char*sys_id_for(ScrapeConf*c,const char*id){
    for(int i=0;i<c->nsys;i++) if(!strcasecmp(c->syskey[i],id))return c->sysval[i];
    return "";
}
static uint32_t crc_table[256]; static int crc_ready;
static void crc_init(void){
    for(uint32_t i=0;i<256;i++){
        uint32_t c=i;
        for(int k=0;k<8;k++)c=(c&1)?0xEDB88320u^(c>>1):c>>1;
        crc_table[i]=c;
    }
    crc_ready=1;
}
static uint32_t crc32_file(const char*path){
    const char*b=strrchr(path,'.'); if(b&&(!strcasecmp(b,".zip")||!strcasecmp(b,".7z")||!strcasecmp(b,".rar")))return 0;
    FILE*f=fopen(path,"rb"); if(!f)return 0;
    fseek(f,0,SEEK_END); long sz=ftell(f); fseek(f,0,SEEK_SET);
    if(sz<=0||sz>32*1024*1024){fclose(f);return 0;}
    if(!crc_ready)crc_init();
    uint32_t c=0xFFFFFFFFu; unsigned char buf[65536]; size_t n;
    while((n=fread(buf,1,sizeof(buf),f))>0)for(size_t i=0;i<n;i++)c=crc_table[(c^buf[i])&255]^(c>>8);
    fclose(f); return c^0xFFFFFFFFu;
}

/* ------------------------------- JSON ---------------------------------- */
static const char*jfind(const char*j,const char*key){
    char pat[80]; snprintf(pat,sizeof(pat),"%s%s%s","\"",key,"\"");
    const char*p=j;
    while((p=strstr(p,pat))!=NULL){
        const char*q=p+strlen(pat);
        while(*q==' '||*q=='\t'||*q=='\r'||*q=='\n')q++;
        if(*q==':'){q++;while(*q==' '||*q=='\t'||*q=='\r'||*q=='\n')q++;return q;}
        p=q;
    }
    return NULL;
}
static int hex4(const char*p){int v=0;for(int i=0;i<4;i++){int c=p[i];v<<=4;if(c>='0'&&c<='9')v+=c-'0';else if(c>='a'&&c<='f')v+=c-'a'+10;else if(c>='A'&&c<='F')v+=c-'A'+10;else return -1;}return v;}
static int jstr_at(const char*p,char*out,int n){
    int o=0; if(!p||*p!='"')return 0; p++;
    while(*p&&*p!='"'&&o<n-1){
        if(*p=='\\'&&p[1]){
            p++;
            if(*p=='n')out[o++]='\n';
            else if(*p=='r')out[o++]='\r';
            else if(*p=='t')out[o++]='\t';
            else if(*p=='u'){
                int cp=hex4(p+1); if(cp<0){p++;continue;}
                p+=4;
                if(cp<0x80)out[o++]=(char)cp;
                else if(cp<0x800){out[o++]=(char)(0xC0|(cp>>6));out[o++]=(char)(0x80|(cp&63));}
                else{out[o++]=(char)(0xE0|(cp>>12));out[o++]=(char)(0x80|((cp>>6)&63));out[o++]=(char)(0x80|(cp&63));}
            } else out[o++]=*p;
            p++;
        } else out[o++]=*p++;
    }
    out[o]=0; return o>0;
}
static int jkey(const char*j,const char*key,char*out,int n){ return jstr_at(jfind(j,key),out,n); }
static int jtext_after(const char*j,const char*key,char*out,int n){
    const char*p=jfind(j,key); if(!p)return 0;
    const char*t=strstr(p,"\"text\""); if(!t)return 0;
    return jstr_at(jfind(t,"text"),out,n);
}
static int jmedia(const char*j,const char*type,char*out,int n){
    const char*base=jfind(j,"medias"); if(!base)return 0;
    const char*p=base;
    while((p=strstr(p,"\"type\""))!=NULL){
        char val[32];
        if(jkey(p,"type",val,sizeof(val))&&!strcasecmp(val,type)){
            const char*u=strstr(p,"\"url\"");
            if(u)return jkey(u,"url",out,n);
        }
        p+=6;
    }
    return 0;
}
static void normalize_rating(const char*raw,char*out,int n){
    if(!raw||!*raw){out[0]=0;return;}
    double r=atof(raw);
    if(r>1.0&&r<=5.0)r/=5.0;
    else if(r>5.0&&r<=20.0)r/=20.0;
    snprintf(out,n,"%.3f",r);
}
int scrape_parse(const char*json,ScrapeResult*m){
    memset(m,0,sizeof(*m));
    if(!json)return 0;
    if(!jkey(json,"name",m->name,sizeof(m->name)))jtext_after(json,"noms",m->name,sizeof(m->name));
    if(!jkey(json,"description",m->desc,sizeof(m->desc))&&!jkey(json,"desc",m->desc,sizeof(m->desc)))
        jtext_after(json,"synopsis",m->desc,sizeof(m->desc));
    if(!jkey(json,"genre",m->genre,sizeof(m->genre)))jtext_after(json,"genres",m->genre,sizeof(m->genre));
    if(!jkey(json,"developer",m->developer,sizeof(m->developer)))jtext_after(json,"developpeur",m->developer,sizeof(m->developer));
    if(!jkey(json,"publisher",m->publisher,sizeof(m->publisher)))jtext_after(json,"editeur",m->publisher,sizeof(m->publisher));
    if(!jkey(json,"release",m->release,sizeof(m->release))&&!jkey(json,"releasedate",m->release,sizeof(m->release)))
        jtext_after(json,"dates",m->release,sizeof(m->release));
    char raw[32]="";
    if(jkey(json,"rating",raw,sizeof(raw))||jkey(json,"note",raw,sizeof(raw))||jtext_after(json,"note",raw,sizeof(raw)))
        normalize_rating(raw,m->rating,sizeof(m->rating));
    if(!jkey(json,"players",m->players,sizeof(m->players)))jtext_after(json,"joueurs",m->players,sizeof(m->players));
    if(!jkey(json,"image",m->image,sizeof(m->image))&&!jkey(json,"image_url",m->image,sizeof(m->image))&&
       !jkey(json,"thumbnail",m->image,sizeof(m->image))){
        if(!jmedia(json,"ss",m->image,sizeof(m->image))&&!jmedia(json,"box-2D",m->image,sizeof(m->image))){
            const char*med=jfind(json,"medias"); if(med)jkey(med,"url",m->image,sizeof(m->image));
        }
    }
    if(!jkey(json,"video",m->video,sizeof(m->video))&&!jkey(json,"video_url",m->video,sizeof(m->video)))
        jmedia(json,"video",m->video,sizeof(m->video));
    return m->name[0]||m->desc[0]||m->image[0];
}

/* ----------------------------- cache ----------------------------------- */
static void xmlesc(const char*s,char*out,int n){
    int o=0;
    for(const char*p=s;*p&&o<n-8;p++){
        if(*p=='&'){memcpy(out+o,"&amp;",5);o+=5;}
        else if(*p=='<'){memcpy(out+o,"&lt;",4);o+=4;}
        else if(*p=='>'){memcpy(out+o,"&gt;",4);o+=4;}
        else if(*p=='"'){memcpy(out+o,"&quot;",6);o+=6;}
        else out[o++]=*p;
    }
    out[o]=0;
}
static void badd(char*b,int n,int*o,const char*fmt,...){
    if(*o>=n-1)return;
    va_list ap; va_start(ap,fmt);
    int r=vsnprintf(b+*o,(size_t)(n-*o),fmt,ap);
    va_end(ap);
    if(r>0)*o+=r;
    if(*o>n-1)*o=n-1;
}
static int gamelist_add(const char*rom,const ScrapeResult*m,const char*image_rel){
    char dir[600]; path_dirname(rom,dir,sizeof(dir));
    const char*base=path_basename(rom);
    char gl[700],tmp[720]; snprintf(gl,sizeof(gl),"%s/gamelist.xml",dir); snprintf(tmp,sizeof(tmp),"%s.tmp",gl);
    char pathval[320]; snprintf(pathval,sizeof(pathval),"./%s",base);
    char pathxml[900]; xmlesc(pathval,pathxml,sizeof(pathxml));
    char *old=NULL; size_t olen=0; int has=0;
    if(read_text_file(gl,&old,&olen)==0){
        char pat[360],pat2[900]; snprintf(pat,sizeof(pat),"<path>%s</path>",pathval);
        snprintf(pat2,sizeof(pat2),"<path>%s</path>",pathxml);
        has=strstr(old,pat)!=NULL||strstr(old,pat2)!=NULL;
    }
    if(has){ free(old); return 0; }
    char nm[300],de[2400],ge[200],dv[200],pb[200],re[100],ra[32],pl[64],im[700],vd[1100];
    xmlesc(m->name,nm,sizeof(nm)); xmlesc(m->desc,de,sizeof(de));
    xmlesc(m->genre,ge,sizeof(ge)); xmlesc(m->developer,dv,sizeof(dv));
    xmlesc(m->publisher,pb,sizeof(pb)); xmlesc(m->release,re,sizeof(re));
    xmlesc(m->rating,ra,sizeof(ra)); xmlesc(m->players,pl,sizeof(pl));
    xmlesc(image_rel?image_rel:"",im,sizeof(im));
    if(!strncmp(m->video,"http://",7)||!strncmp(m->video,"https://",8)) xmlesc(m->video,vd,sizeof(vd));
    else vd[0]=0;   /* only stream URLs; local clips are found by metadata.c */
    char block[4096]; int o=0;
    badd(block,sizeof(block),&o,"<game>\n<path>%s</path>\n",pathxml);
    if(nm[0])badd(block,sizeof(block),&o,"<name>%s</name>\n",nm);
    if(de[0])badd(block,sizeof(block),&o,"<desc>%s</desc>\n",de);
    if(ge[0])badd(block,sizeof(block),&o,"<genre>%s</genre>\n",ge);
    if(dv[0])badd(block,sizeof(block),&o,"<developer>%s</developer>\n",dv);
    if(pb[0])badd(block,sizeof(block),&o,"<publisher>%s</publisher>\n",pb);
    if(re[0])badd(block,sizeof(block),&o,"<releasedate>%s</releasedate>\n",re);
    if(ra[0])badd(block,sizeof(block),&o,"<rating>%s</rating>\n",ra);
    if(pl[0])badd(block,sizeof(block),&o,"<players>%s</players>\n",pl);
    if(im[0])badd(block,sizeof(block),&o,"<image>%s</image>\n",im);
    if(vd[0])badd(block,sizeof(block),&o,"<video>%s</video>\n",vd);
    badd(block,sizeof(block),&o,"</game>\n");
    FILE*f=fopen(tmp,"wb"); if(!f){free(old);return -1;}
    if(old&&olen){
        char*close=strstr(old,"</gameList>");
        if(close){
            fwrite(old,1,(size_t)(close-old),f); fwrite(block,1,(size_t)o,f); fputs(close,f);
        } else { fwrite(old,1,olen,f); fwrite(block,1,(size_t)o,f); fputs("</gameList>\n",f); }
    } else {
        fputs("<?xml version=\"1.0\"?>\n<gameList>\n",f); fwrite(block,1,(size_t)o,f); fputs("</gameList>\n",f);
    }
    fclose(f); free(old);
    return rename(tmp,gl);
}
int scrape_status(const char*config_dir,char*service,int n){
    ScrapeConf c; if(conf_read(config_dir,&c)!=0){snprintf(service,n,"%s","未配置");return 0;}
    snprintf(service,n,"%s",strstr(c.url,"screenscraper.fr")?"ScreenScraper":"自定义");
    return 1;
}
int scrape_game(const char*rom,const char*sys_id,const char*config_dir,char*msg,int n){
    ScrapeConf c;
    if(conf_read(config_dir,&c)!=0){snprintf(msg,n,"%s","未配置 scraper.conf");return 1;}
    char stem[300]; path_stem(rom,stem,sizeof(stem));
    char en[900],url[1800]; url_encode(stem,en,sizeof(en));
    char crcs[16]=""; uint32_t crc=crc32_file(rom); if(crc)snprintf(crcs,sizeof(crcs),"%08x",crc);
    /* %TOKEN% substitution */
    const char*tpl=c.url; int o=0;
    while(*tpl&&o<(int)sizeof(url)-1){
        if(!strncmp(tpl,"%NAME%",6)){o+=snprintf(url+o,sizeof(url)-o,"%s",en);tpl+=6;}
        else if(!strncmp(tpl,"%CRC%",5)){o+=snprintf(url+o,sizeof(url)-o,"%s",crcs);tpl+=5;}
        else if(!strncmp(tpl,"%SYSTEM%",8)){o+=snprintf(url+o,sizeof(url)-o,"%s",sys_id?sys_id:"");tpl+=8;}
        else if(!strncmp(tpl,"%SYSTEMEID%",11)){o+=snprintf(url+o,sizeof(url)-o,"%s",sys_id_for(&c,sys_id?sys_id:""));tpl+=11;}
        else url[o++]=*tpl++;
    }
    url[o]=0;
    const char*curl=getenv("TSUCHI_CURL"); if(!curl||!*curl)curl="curl";
    char qurl[1900],qout[300],qhead[500],cmd[3600];
    shell_quote(url,qurl,sizeof(qurl)); shell_quote(TS_SCRAPE_JSON,qout,sizeof(qout));
    qhead[0]=0;
    if(c.header[0]){ char h[420]; shell_quote(c.header,h,sizeof(h)); snprintf(qhead,sizeof(qhead),"-H %s",h); }
    snprintf(cmd,sizeof(cmd),"%s -fsSL --max-time 25 %s -o %s %s 2>/dev/null",curl,qhead,qout,qurl);
    unlink(TS_SCRAPE_JSON);
    if(system(cmd)!=0){snprintf(msg,n,"%s","下载元数据失败");return 2;}
    char*json=NULL; size_t jl=0;
    if(read_text_file(TS_SCRAPE_JSON,&json,&jl)!=0){snprintf(msg,n,"%s","下载元数据失败");return 2;}
    ScrapeResult m; int ok=scrape_parse(json,&m); free(json);
    if(!ok){snprintf(msg,n,"%s","没有找到匹配的元数据");return 3;}

    char image_rel[700]="";
    if(m.image[0]){
        const char*ext="png"; const char*dot=strrchr(m.image,'.');
        if(dot&&(!strcasecmp(dot,".jpg")||!strcasecmp(dot,".jpeg")||!strcasecmp(dot,".png")))ext=dot+1;
        char dir[600]; path_dirname(rom,dir,sizeof(dir));
        char mdir[700]; snprintf(mdir,sizeof(mdir),"%s/media/screenshots",dir);
        snprintf(cmd,sizeof(cmd),"mkdir -p '%s'",mdir); if(system(cmd)){}
        char dest[900]; snprintf(dest,sizeof(dest),"%s/%s.%s",mdir,stem,ext);
        char qimg[1900],qdest[1000]; shell_quote(m.image,qimg,sizeof(qimg)); shell_quote(dest,qdest,sizeof(qdest));
        snprintf(cmd,sizeof(cmd),"%s -fsSL --max-time 30 -o %s %s 2>/dev/null",curl,qdest,qimg);
        if(system(cmd)==0&&access(dest,R_OK)==0){
            snprintf(image_rel,sizeof(image_rel),"./media/screenshots/%s.%s",stem,ext);
        } else unlink(dest);
    }
    if(gamelist_add(rom,&m,image_rel)!=0){snprintf(msg,n,"%s","写入 gamelist.xml 失败");return 4;}
    snprintf(msg,n,"%s: %s",(char*)"刮削",m.name[0]?m.name:stem);
    unlink(TS_SCRAPE_JSON);
    return 0;
}

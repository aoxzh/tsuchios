/* LAN save sharing: a tiny HTTP server for save states/battery saves and a
 * client that pushes files to another handheld's server.
 *
 *   GET  /                 HTML list of shareable files
 *   GET  /f/<name>         download one file
 *   POST /upload?name=X    store the request body as X (unique name)
 *
 * No authentication: the server only runs while the user enables it from the
 * Save sharing page, only serves allowed save extensions from the chosen
 * folder, and caps uploads at 64 MB. Intended for a trusted home LAN.
 *
 * Used by `tsuchi --saveserve` (a detached process) and `--savesend`, and by
 * the launcher page. Kept free of UI/display dependencies so
 * tools/tests/test-saveshare.sh can run a real server + client on the host.
 */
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
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netdb.h>
#include <poll.h>

#define SS_MAX_UPLOAD (64L*1024*1024)
#define SS_HEADER_MAX 16384

static const char *battery_exts[]={
    "srm","sav","dsv","eep","fla","sra","mpk","nv","rtc","ss",NULL
};

static int is_state_name(const char *name){
    const char *s=strstr(name,".state");
    if(!s) return 0;
    const char *p=s+6;
    if(p[0]=='.'&&!strcasecmp(p,".auto")) return 1;
    if(!*p) return 1;
    for(;*p;p++) if(!isdigit((unsigned char)*p)) return 0;
    return 1;
}
int saveshare_name_ok(const char *name){
    if(!name||!*name) return 0;
    size_t n=strlen(name);
    if(n>200||name[0]=='.'||strstr(name,"..")) return 0;
    if(strchr(name,'/')||strchr(name,'\\')||strchr(name,'\n')||strchr(name,'\r')) return 0;
    if(is_state_name(name)) return 1;
    const char *dot=strrchr(name,'.');
    if(!dot||dot==name) return 0;
    for(int i=0;battery_exts[i];i++) if(!strcasecmp(dot+1,battery_exts[i])) return 1;
    return 0;
}

/* "<dir>/<stem>.<save suffix>" files for one game, in name order. */
int saveshare_game_files(const char *dir,const char *stem,char out[][900],int max){
    DIR *d=opendir(dir); if(!d) return 0;
    int n=0; size_t sl=strlen(stem);
    struct dirent *e;
    while((e=readdir(d))&&n<max){
        const char *nm=e->d_name;
        if(strncmp(nm,stem,sl)||nm[sl]!='.') continue;
        if(!saveshare_name_ok(nm)) continue;
        snprintf(out[n],900,"%s/%s",dir,nm);
        n++;
    }
    closedir(d);
    return n;
}
int saveshare_incoming_count(const char *incoming){
    DIR *d=opendir(incoming); if(!d) return 0;
    int n=0; struct dirent *e;
    while((e=readdir(d))) if(saveshare_name_ok(e->d_name)) n++;
    closedir(d);
    return n;
}
static void unique_path(const char *dir,const char *name,char *out,int n){
    snprintf(out,(size_t)n,"%s/%s",dir,name);
    if(!file_is_regular(out)) return;
    const char *dot=strrchr(name,'.'); size_t base=dot?(size_t)(dot-name):strlen(name);
    const char *ext=dot?dot:"";
    for(int i=1;i<1000;i++){
        snprintf(out,(size_t)n,"%s/%.*s (%d)%s",dir,(int)base,name,i,ext);
        if(!file_is_regular(out)) return;
    }
}

int saveshare_import(const char *dir,const char *incoming,char *msg,int n){
    DIR *d=opendir(incoming); if(!d){ if(msg&&n>0) snprintf(msg,(size_t)n,"%s","没有接收目录"); return -1; }
    int moved=0; struct dirent *e;
    while((e=readdir(d))){
        if(!saveshare_name_ok(e->d_name)) continue;
        char src[900],dst[900];
        snprintf(src,sizeof(src),"%s/%s",incoming,e->d_name);
        unique_path(dir,e->d_name,dst,sizeof(dst));
        if(rename(src,dst)==0){ moved++; continue; }
        /* different filesystem: copy then unlink */
        FILE *in=fopen(src,"rb"); if(!in) continue;
        FILE *out=fopen(dst,"wb"); if(!out){ fclose(in); continue; }
        char b[65536]; size_t got; int ok=1;
        while((got=fread(b,1,sizeof(b),in))>0) if(fwrite(b,1,got,out)!=got){ ok=0; break; }
        fclose(out); fclose(in);
        if(ok){ unlink(src); moved++; } else remove(dst);
    }
    closedir(d);
    if(msg&&n>0) snprintf(msg,(size_t)n,"%s %d","已导入",moved);
    return moved;
}

/* ------------------------------- client -------------------------------- */
static int connect_to(const char *host,int port,char *msg,int n){
    char ps[16]; snprintf(ps,sizeof(ps),"%d",port);
    struct addrinfo hints,*res=NULL;
    memset(&hints,0,sizeof(hints)); hints.ai_family=AF_UNSPEC; hints.ai_socktype=SOCK_STREAM;
    int g=getaddrinfo(host,ps,&hints,&res);
    if(g!=0){ if(msg&&n>0) snprintf(msg,(size_t)n,"%s: %s","解析主机失败",gai_strerror(g)); return -1; }
    int fd=-1;
    for(struct addrinfo *p=res;p;p=p->ai_next){
        fd=socket(p->ai_family,p->ai_socktype|SOCK_CLOEXEC,p->ai_protocol);
        if(fd<0) continue;
        struct timeval tv={8,0};
        setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));
        setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv));
        if(connect(fd,p->ai_addr,p->ai_addrlen)==0) break;
        close(fd); fd=-1;
    }
    freeaddrinfo(res);
    if(fd<0&&msg&&n>0) snprintf(msg,(size_t)n,"%s","连接对方失败");
    return fd;
}
static int send_all(int fd,const char *p,size_t n){
    while(n>0){ ssize_t w=send(fd,p,n,MSG_NOSIGNAL); if(w<=0) return -1; p+=w; n-=(size_t)w; }
    return 0;
}
static int read_status(int fd){
    char b[256]; ssize_t got=recv(fd,b,sizeof(b)-1,0);
    if(got<=0) return -1;
    b[got]=0;
    int code=0;
    if(sscanf(b,"HTTP/%*d.%*d %d",&code)!=1) return -1;
    return code;
}
int saveshare_send_file(const char *host,int port,const char *path,char *msg,int n){
    const char *base=path_basename(path);
    if(!saveshare_name_ok(base)){ if(msg&&n>0) snprintf(msg,(size_t)n,"%s","不是存档文件"); return -1; }
    struct stat st;
    if(stat(path,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<0||st.st_size>SS_MAX_UPLOAD){
        if(msg&&n>0) snprintf(msg,(size_t)n,"%s","存档文件不可读或过大");
        return -1;
    }
    FILE *f=fopen(path,"rb");
    if(!f){ if(msg&&n>0) snprintf(msg,(size_t)n,"%s","打不开存档"); return -1; }
    int fd=connect_to(host,port,msg,n);
    if(fd<0){ fclose(f); return -1; }
    char en[600]; url_encode(base,en,sizeof(en));
    char head[800];
    int hl=snprintf(head,sizeof(head),
        "POST /upload?name=%s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n"
        "Content-Type: application/octet-stream\r\nContent-Length: %ld\r\n\r\n",
        en,host,(long)st.st_size);
    if(send_all(fd,head,(size_t)hl)!=0){ close(fd); fclose(f); snprintf(msg,(size_t)n,"%s","发送失败"); return -1; }
    char b[65536]; size_t got; int rc=0;
    while((got=fread(b,1,sizeof(b),f))>0)
        if(send_all(fd,b,got)!=0){ rc=-1; break; }
    fclose(f);
    int code=rc==0?read_status(fd):-1;
    close(fd);
    if(rc!=0||code!=200){ if(msg&&n>0) snprintf(msg,(size_t)n,"%s (%d)","对方拒绝或网络中断",code); return -1; }
    if(msg&&n>0) snprintf(msg,(size_t)n,"%s: %s","已发送",base);
    return 0;
}
int saveshare_send_game(const char *host,int port,const char *dir,const char *stem,char *msg,int n){
    char files[40][900];
    int cnt=saveshare_game_files(dir,stem,files,40);
    if(cnt<=0){ if(msg&&n>0) snprintf(msg,(size_t)n,"%s","这个游戏还没有存档"); return -1; }
    int ok=0; char one[240];
    for(int i=0;i<cnt;i++) if(saveshare_send_file(host,port,files[i],one,sizeof(one))==0) ok++;
    if(msg&&n>0) snprintf(msg,(size_t)n,"%s %d/%d","已发送",ok,cnt);
    return ok>0?0:-1;
}

/* ------------------------------- server -------------------------------- */
static int htmlesc(const char *s,char *out,int n){
    int o=0;
    for(const char*p=s;*p&&o<n-8;p++){
        if(*p=='&'){ memcpy(out+o,"&amp;",5); o+=5; }
        else if(*p=='<'){ memcpy(out+o,"&lt;",4); o+=4; }
        else if(*p=='>'){ memcpy(out+o,"&gt;",4); o+=4; }
        else if(*p=='"'){ memcpy(out+o,"&quot;",6); o+=6; }
        else out[o++]=*p;
    }
    out[o]=0; return o;
}
static int urldec(const char *s,char *out,int n){
    int o=0;
    for(;*s&&o<n-1;s++){
        if(*s=='%'&&isxdigit((unsigned char)s[1])&&isxdigit((unsigned char)s[2])){
            char h[3]={s[1],s[2],0}; out[o++]=(char)strtol(h,NULL,16); s+=2;
        } else if(*s=='+') out[o++]=' ';
        else out[o++]=*s;
    }
    out[o]=0; return o;
}
static void respond(int fd,int code,const char *ctype,const char *body,long len){
    char h[400];
    const char *why=code==200?"OK":code==404?"Not Found":code==400?"Bad Request":"Error";
    int n=snprintf(h,sizeof(h),"HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %ld\r\n"
                 "Connection: close\r\nAccess-Control-Allow-Origin: *\r\n\r\n",code,why,ctype,len);
    send_all(fd,h,(size_t)n);
    if(body&&len>0) send_all(fd,body,(size_t)len);
}
static void json_esc(const char *s,char *out,int n){
    int o=0;
    for(const unsigned char*p=(const unsigned char*)s;*p&&o<n-8;p++){
        if(*p=='"'){ memcpy(out+o,"\\\"",2); o+=2; }
        else if(*p=='\\'){ memcpy(out+o,"\\\\",2); o+=2; }
        else if(*p<0x20){ o+=snprintf(out+o,(size_t)(n-o),"\\u%04x",*p); }
        else out[o++]=(char)*p;
    }
    out[o]=0;
}
static void list_json(int fd,const char *dir,const char *incoming){
    char *js=malloc(128*1024);
    if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
    int o=snprintf(js,128*1024,"{\"files\":[");
    int first=1;
    for(int pass=0;pass<2;pass++){
        const char *where=pass?incoming:dir;
        DIR *d=opendir(where); if(!d) continue;
        struct dirent *e;
        while((e=readdir(d))&&o<(int)128*1024-500){
            if(!saveshare_name_ok(e->d_name)) continue;
            char p[900]; snprintf(p,sizeof(p),"%s/%s",where,e->d_name);
            struct stat st; if(stat(p,&st)!=0) continue;
            if(pass==1){
                char dup[900]; snprintf(dup,sizeof(dup),"%s/%s",dir,e->d_name);
                if(file_is_regular(dup)) continue;
            }
            char esc[420]; json_esc(e->d_name,esc,sizeof(esc));
            int w=snprintf(js+o,128*1024-(size_t)o,
                        "%s{\"name\":\"%s\",\"size\":%ld,\"mtime\":%ld,\"incoming\":%s}",
                        first?"":",",esc,(long)st.st_size,(long)st.st_mtime,pass?"true":"false");
            if(w<0||o+w>=128*1024-8) break;
            o+=w;
            first=0;
        }
        closedir(d);
    }
    if(o<128*1024-3){
        int w=snprintf(js+o,128*1024-(size_t)o,"]}");
        if(w>0&&o+w<128*1024) o+=w;
    }
    respond(fd,200,"application/json",js,o);
    free(js);
}
static void list_dir(int fd,const char *dir,const char *incoming){
    char *html=malloc(512*1024); if(!html){ respond(fd,500,"text/plain","oom\n",4); return; }
    int o=snprintf(html,512*1024,
        "<!doctype html><meta charset=utf-8><meta name=viewport content=\"width=device-width\">"
        "<title>TsuchiOS 存档共享 / Save sharing</title>" /* notr */
        "<style>body{background:#15161b;color:#eee;font:16px system-ui,sans-serif;padding:24px;max-width:760px;margin:auto}"
        "a{color:#ffb454}li{margin:8px 0}small{color:#999}"
        "section{background:#202128;border:1px solid #33353f;border-radius:14px;padding:16px 20px;margin:18px 0}"
        "h2{margin:0 0 6px}h3{margin:0 0 10px;font-size:17px}"
        "button{background:#ffb454;color:#1b1b1f;border:0;border-radius:9px;padding:9px 16px;font-size:15px;font-weight:600}"
        "input[type=file]{color:#ddd;margin:6px 0 12px}#msg{color:#8fd694;margin-left:10px}</style>"
        "<h2>TsuchiOS 存档共享 / Save sharing</h2>" /* notr */
        "<section><h3>① 从游戏机下载到电脑 / Download to computer</h3>" /* notr */
        "<p><small>点文件名保存。标「待导入」的是刚收到的，游戏机上选「导入已接收」后进入存档目录。 Click a file to save. “Incoming” files were just received; choose “Import incoming” on the handheld to move them into Saves.</small></p><ul>"); /* notr */
    if(o<0) o=0;
    int any=0;
    for(int pass=0;pass<2;pass++){
        const char *where=pass?incoming:dir;
        DIR *d=opendir(where); if(!d) continue;
        struct dirent *e;
        while((e=readdir(d))&&o<(int)512*1024-2400){
            if(!saveshare_name_ok(e->d_name)) continue;
            char p[900]; snprintf(p,sizeof(p),"%s/%s",where,e->d_name);
            struct stat st; if(stat(p,&st)!=0) continue;
            if(pass==1){
                char dup[900]; snprintf(dup,sizeof(dup),"%s/%s",dir,e->d_name);
                if(file_is_regular(dup)) continue;
            }
            char esc[420]; htmlesc(e->d_name,esc,sizeof(esc));
            char en[500]; url_encode(e->d_name,en,sizeof(en));
            int w=snprintf(html+o,512*1024-(size_t)o,
                        "<li><a href=\"/f/%s\">%s</a> <small>%ld KB%s</small></li>",
                        en,esc,(long)(st.st_size/1024),pass?" · 待导入 / incoming":""); /* notr */
            if(w<0||o+w>=512*1024-2000) break;
            o+=w;
            any=1;
        }
        closedir(d);
    }
    if(!any&&o<512*1024-2000){
        int w=snprintf(html+o,512*1024-(size_t)o,"<li><small>没有可下载的存档 / No saves to download</small></li>"); /* notr */
        if(w>0&&o+w<512*1024) o+=w;
    }
    if(o<512*1024){
        int w=snprintf(html+o,512*1024-(size_t)o,
            "</ul></section>"
            "<section><h3>② 从电脑发送到游戏机 / Send to handheld</h3>" /* notr */
            "<p><small>选择存档文件后点发送；默认直接导入存档目录，也可取消勾选先放进「待导入」。 Choose a save file and send it. It is imported into Saves by default; uncheck to park it in Incoming." /* notr */
            "只接受 .state* / .srm / .sav 等存档，最大 64 MB。 Accepts .state* / .srm / .sav saves up to 64 MB.</small></p>" /* notr */
            "<input id=f type=file accept=\".state,.state1,.state2,.state3,.state4,.state5,.state6,.state7,.state8,.state9,.srm,.sav,.dsv,.eep,.fla,.sra,.mpk,.nv,.rtc\">"
            "<label style=\"display:block;margin:0 0 12px\"><input id=auto type=checkbox checked> "
            "发送后自动导入到存档目录（不勾选则先放进「待导入」） / Import into Saves after sending (uncheck to park in Incoming)</label>" /* notr */
            "<button id=b>发送到游戏机 / Send to handheld</button><span id=msg></span>" /* notr */
            "<script>"
            "const f=document.getElementById('f'),m=document.getElementById('msg'),auto=document.getElementById('auto');"
            "document.getElementById('b').onclick=async()=>{"
            "if(!f.files[0]){m.textContent='先选择文件 / choose a file';return;}" /* notr */
            "const file=f.files[0];m.textContent='发送中… / sending…';" /* notr */
            "const q='/upload?name='+encodeURIComponent(file.name)+(auto.checked?'&import=1':'');"
            "try{const r=await fetch(q,{method:'POST',body:file});"
            "m.textContent=r.ok?'已发送 / sent: '+file.name:'失败 / failed: '+await r.text();" /* notr */
            "if(r.ok)setTimeout(()=>location.reload(),700);}catch(e){m.textContent='失败 / failed: '+e;}};" /* notr */
            "</script></section>"
            "<p><small>TsuchiOS · 只共享存档文件，关闭共享后此页立即失效。 TsuchiOS - save files only. This page stops working when sharing is turned off.</small></p>"); /* notr */
        if(w>0) o=(o+w<512*1024)?(o+w):(512*1024-1);
    }
    respond(fd,200,"text/html; charset=utf-8",html,o);
    free(html);
}
static int store_upload(int fd,const char *dir,const char *incoming,const char *name,
                        const char *pre,long prelen,long total,int do_import){
    if(!saveshare_name_ok(name)||total<0||total>SS_MAX_UPLOAD){
        const char *e="bad name or size\n";
        respond(fd,400,"text/plain",e,(long)strlen(e)); return -1;
    }
    char dst[1000]; unique_path(do_import?dir:incoming,name,dst,sizeof(dst));
    char tmp[1020]; snprintf(tmp,sizeof(tmp),"%s.part",dst);
    FILE *f=fopen(tmp,"wb");
    if(!f){ respond(fd,500,"text/plain","cannot write\n",13); return -1; }
    int ok=1;
    if(prelen>0&&fwrite(pre,1,(size_t)prelen,f)!=(size_t)prelen) ok=0;
    long left=total-prelen;
    char b[65536];
    while(ok&&left>0){
        size_t want=left<(long)sizeof(b)?(size_t)left:sizeof(b);
        ssize_t got=recv(fd,b,want,0);
        if(got<=0){ ok=0; break; }
        if(fwrite(b,1,(size_t)got,f)!=(size_t)got) ok=0;
        left-=got;
    }
    if(fclose(f)!=0) ok=0;
    if(!ok||left!=0){ remove(tmp); respond(fd,400,"text/plain","short upload\n",13); return -1; }
    if(rename(tmp,dst)!=0){ remove(tmp); respond(fd,500,"text/plain","rename failed\n",14); return -1; }
    fprintf(stderr,"saveshare: received %s (%ld bytes)\n",dst,total);
    respond(fd,200,"text/plain","ok\n",3);
    return 0;
}
static void handle_client(int fd,const char *dir,const char *incoming){
    char req[SS_HEADER_MAX+1]; size_t used=0; char *end=NULL;
    while(used<sizeof(req)-1){
        ssize_t got=recv(fd,req+used,sizeof(req)-1-used,0);
        if(got<=0) break;
        used+=(size_t)got; req[used]=0;
        if((end=strstr(req,"\r\n\r\n"))) break;
    }
    if(!end){ respond(fd,400,"text/plain","bad request\n",12); return; }
    *end=0;
    char method[16]={0},target[1024]={0};
    if(sscanf(req,"%15s %1023s",method,target)!=2){ respond(fd,400,"text/plain","bad request\n",12); return; }
    long clen=0;
    for(char *p=req;*p;){
        char *nl=strstr(p,"\r\n");
        size_t len=nl?(size_t)(nl-p):strlen(p);
        /* The last header has no trailing CRLF: *end replaced the first CR. */
        if(len>=15&&!strncasecmp(p,"Content-Length:",15)) clen=strtol(p+15,NULL,10);
        if(!nl) break;
        p=nl+2;
    }
    char *body=end+4;
    long prelen=(long)(used-(size_t)(body-req));
    if(prelen>clen) prelen=clen;

    if(!strcmp(method,"GET")&&(!strcmp(target,"/")||!strcmp(target,"/index.html"))){
        list_dir(fd,dir,incoming); return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/list")){ list_json(fd,dir,incoming); return; }
    if(!strcmp(method,"GET")&&!strncmp(target,"/f/",3)){
        char name[300]; urldec(target+3,name,sizeof(name));
        if(!saveshare_name_ok(name)){ respond(fd,400,"text/plain","bad name\n",9); return; }
        char p[1200]; snprintf(p,sizeof(p),"%s/%s",dir,name);
        struct stat st;
        if(stat(p,&st)!=0||!S_ISREG(st.st_mode)){
            snprintf(p,sizeof(p),"%s/%s",incoming,name);
            if(stat(p,&st)!=0||!S_ISREG(st.st_mode)){ respond(fd,404,"text/plain","not found\n",10); return; }
        }
        FILE *f=fopen(p,"rb");
        if(!f){ respond(fd,404,"text/plain","not found\n",10); return; }
        char h[400]; int hn=snprintf(h,sizeof(h),
            "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %ld\r\n"
            "Content-Disposition: attachment; filename=\"%s\"\r\nConnection: close\r\n\r\n",(long)st.st_size,name);
        send_all(fd,h,(size_t)hn);
        char b[65536]; size_t got;
        while((got=fread(b,1,sizeof(b),f))>0) if(send_all(fd,b,got)!=0) break;
        fclose(f); return;
    }
    if(!strcmp(method,"POST")&&!strncmp(target,"/upload",7)){
        char name[300]="";
        int do_import=0;
        char *q=strchr(target,'?');
        if(q){
            char *np=strstr(q,"name=");
            if(np){ char raw[600]; snprintf(raw,sizeof(raw),"%s",np+5); char *amp=strchr(raw,'&'); if(amp)*amp=0; urldec(raw,name,sizeof(name)); }
            char *ip=strstr(q,"import=1");
            if(ip) do_import=1;
        }
        if(!name[0]){
            for(char *p=req;*p;){
                char *nl=strstr(p,"\r\n");
                size_t len=nl?(size_t)(nl-p):strlen(p);
                if(len>=11&&!strncasecmp(p,"X-Filename:",11)){
                    char *v=p+11; while(*v==' ')v++;
                    size_t vl=nl?(size_t)(nl-v):strlen(v);
                    if(vl>=sizeof(name)) vl=sizeof(name)-1;
                    memcpy(name,v,vl); name[vl]=0; break;
                }
                if(!nl)break;
                p=nl+2;
            }
        }
        store_upload(fd,dir,incoming,name,body,prelen,clen,do_import); return;
    }
    respond(fd,404,"text/plain","not found\n",10);
}

int saveshare_serve(const char *dir,const char *incoming,int port,int seconds){
    signal(SIGPIPE,SIG_IGN);
    struct addrinfo hints,*res=NULL;
    char ps[16]; snprintf(ps,sizeof(ps),"%d",port);
    memset(&hints,0,sizeof(hints));
    hints.ai_family=AF_INET; hints.ai_socktype=SOCK_STREAM; hints.ai_flags=AI_PASSIVE;
    if(getaddrinfo(NULL,ps,&hints,&res)!=0){ fprintf(stderr,"saveshare: getaddrinfo failed\n"); return 1; }
    int s=socket(res->ai_family,res->ai_socktype|SOCK_CLOEXEC,res->ai_protocol);
    if(s<0){ freeaddrinfo(res); return 1; }
    int one=1; setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&one,sizeof(one));
    if(bind(s,res->ai_addr,res->ai_addrlen)!=0){ fprintf(stderr,"saveshare: bind %d: %s\n",port,strerror(errno)); freeaddrinfo(res); close(s); return 1; }
    freeaddrinfo(res);
    if(listen(s,8)!=0){ close(s); return 1; }
    /* the effective port (0 picks one, useful for tests) */
    struct sockaddr_in sin; socklen_t sl=sizeof(sin);
    getsockname(s,(struct sockaddr*)&sin,&sl);
    int eport=ntohs(sin.sin_port);
    FILE *pf=fopen(TS_SAVESHARE_PID,"w"); if(pf){ fprintf(pf,"%d\n",(int)getpid()); fclose(pf); }
    fprintf(stderr,"saveshare: listening on 0.0.0.0:%d dir=%s incoming=%s\n",eport,dir,incoming);
    fflush(stderr);
    time_t start=time(NULL);
    while(1){
        if(seconds>0&&time(NULL)-start>=seconds) break;
        struct pollfd p={s,POLLIN,0};
        int r=poll(&p,1,500);
        if(r<=0) continue;
        int c=accept(s,NULL,NULL);
        if(c<0) continue;
        struct timeval tv={5,0};
        setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));
        setsockopt(c,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv));
        handle_client(c,dir,incoming);
        close(c);
    }
    close(s);
    remove(TS_SAVESHARE_PID);
    return 0;
}

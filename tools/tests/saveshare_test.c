/* Host-side end-to-end check for src/saveshare.c: name filtering, game file
 * listing, a real HTTP server on loopback (list + download + upload), unique
 * names and import. */
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

static int failures;
#define CHECK(c) do { if(!(c)){ fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c); failures++; } } while(0)
static void wr(const char *p,const char *s){ FILE*f=fopen(p,"wb"); if(f){ fputs(s,f); fclose(f); } }
static int rd(const char *p,char *b,int n){ FILE*f=fopen(p,"rb"); if(!f)return -1; size_t g=fread(b,1,(size_t)n-1,f); fclose(f); b[g]=0; return 0; }
static void mk(const char *p){ char c[800]; snprintf(c,sizeof(c),"mkdir -p '%s'",p); if(system(c)){} }

static int http_get(int port,const char *target,char *out,int n){
    int s=socket(AF_INET,SOCK_STREAM,0); if(s<0) return -1;
    struct sockaddr_in a; memset(&a,0,sizeof(a));
    a.sin_family=AF_INET; a.sin_port=htons((uint16_t)port);
    a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(connect(s,(struct sockaddr*)&a,sizeof(a))!=0){ close(s); return -1; }
    char req[1200];
    int rl=snprintf(req,sizeof(req),"GET %s HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n",target);
    if(send(s,req,(size_t)rl,0)!=rl){ close(s); return -1; }
    int o=0; ssize_t got;
    while((got=recv(s,out+o,(size_t)(n-1-o),0))>0&&o<n-1) o+=(int)got;
    close(s); out[o]=0;
    return o;
}
static int body_is(const char *resp,const char *want){
    const char *b=strstr(resp,"\r\n\r\n");
    return b&&!strcmp(b+4,want);
}
static int http_post(int port,const char *target,const char *body,char *out,int n){
    int s=socket(AF_INET,SOCK_STREAM,0); if(s<0) return -1;
    struct sockaddr_in a; memset(&a,0,sizeof(a));
    a.sin_family=AF_INET; a.sin_port=htons((uint16_t)port);
    a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(connect(s,(struct sockaddr*)&a,sizeof(a))!=0){ close(s); return -1; }
    char req[1200];
    int rl=snprintf(req,sizeof(req),"POST %s HTTP/1.1\r\nHost: 127.0.0.1\r\n"
                   "Content-Length: %d\r\nConnection: close\r\n\r\n%s",
                   target,(int)strlen(body),body);
    if(send(s,req,(size_t)rl,0)!=rl){ close(s); return -1; }
    int o=0; ssize_t got;
    while((got=recv(s,out+o,(size_t)(n-1-o),0))>0&&o<n-1) o+=(int)got;
    close(s); out[o]=0;
    return o;
}

int main(int argc,char**argv){
    if(argc<2){ fprintf(stderr,"usage: %s <tmpdir>\n",argv[0]); return 2; }
    const int port=18987;
    char saves[700],inc[700],p[900],out[4096];
    snprintf(saves,sizeof(saves),"%s/saves",argv[1]);
    snprintf(inc,sizeof(inc),"%s/incoming",argv[1]);
    mk(saves); mk(inc);

    CHECK(saveshare_name_ok("001 C 超级马里奥.state2"));
    CHECK(saveshare_name_ok("001 C 超级马里奥.state.auto"));
    CHECK(saveshare_name_ok("game.srm")&&saveshare_name_ok("game.sav"));
    CHECK(!saveshare_name_ok("notes.txt"));
    CHECK(!saveshare_name_ok("../escape.state"));
    CHECK(!saveshare_name_ok("a/b.state"));
    CHECK(!saveshare_name_ok(".hidden.state"));
    CHECK(!saveshare_name_ok("game.state.png"));

    const char *stem="001 C 超级马里奥";
    snprintf(p,sizeof(p),"%s/%s.state2",saves,stem); wr(p,"STATE-DATA");
    snprintf(p,sizeof(p),"%s/%s.srm",saves,stem); wr(p,"BATTERY");
    snprintf(p,sizeof(p),"%s/notes.txt",saves); wr(p,"no");
    char files[40][900];
    int n=saveshare_game_files(saves,stem,files,40);
    CHECK(n==2);
    CHECK(saveshare_incoming_count(inc)==0);

    pid_t srv=fork();
    if(srv==0){ _exit(saveshare_serve(saves,inc,port,6)); }
    usleep(400000);

    CHECK(http_get(port,"/",out,sizeof(out))>0);
    CHECK(strstr(out,"超级马里奥.state2")!=NULL);
    CHECK(strstr(out,"notes.txt")==NULL);
    CHECK(strstr(out,"input id=f")!=NULL);
    CHECK(strstr(out,"fetch(q")!=NULL&&strstr(out,"/upload?name=")!=NULL);
    CHECK(strstr(out,"发送到游戏机")!=NULL);
    CHECK(http_get(port,"/api/list",out,sizeof(out))>0);
    CHECK(strstr(out,"\"files\"")!=NULL&&strstr(out,"state2")!=NULL&&strstr(out,"notes.txt")==NULL);
    CHECK(http_get(port,"/f/001%20C%20%E8%B6%85%E7%BA%A7%E9%A9%AC%E9%87%8C%E5%A5%A5.state2",out,sizeof(out))>0);
    CHECK(body_is(out,"STATE-DATA"));
    CHECK(http_get(port,"/f/notes.txt",out,sizeof(out))>0);
    CHECK(strstr(out,"400 Bad Request")!=NULL);

    char msg[240];
    snprintf(p,sizeof(p),"%s/%s.state2",saves,stem);
    CHECK(saveshare_send_file("127.0.0.1",port,p,msg,sizeof(msg))==0);
    CHECK(saveshare_incoming_count(inc)==1);
    char got[64]=""; snprintf(p,sizeof(p),"%s/%s.state2",inc,stem);
    CHECK(rd(p,got,sizeof(got))==0&&!strcmp(got,"STATE-DATA"));
    snprintf(p,sizeof(p),"%s/notes.txt",saves);
    CHECK(saveshare_send_file("127.0.0.1",port,p,msg,sizeof(msg))!=0);

    /* a second upload with the same name gets a unique name */
    snprintf(p,sizeof(p),"%s/%s.state2",saves,stem);
    CHECK(saveshare_send_file("127.0.0.1",port,p,msg,sizeof(msg))==0);
    CHECK(saveshare_incoming_count(inc)==2);
    CHECK(http_get(port,"/",out,sizeof(out))>0);
    CHECK(strstr(out,"待导入")!=NULL&&strstr(out,"state2")!=NULL);

    /* browser checkbox "auto import": lands in saves/, not incoming/ */
    CHECK(http_post(port,"/upload?name=auto.state3&import=1","AUTO-IMPORT",out,sizeof(out))>0);
    CHECK(strstr(out,"200 OK")!=NULL);
    snprintf(p,sizeof(p),"%s/auto.state3",saves);
    CHECK(rd(p,got,sizeof(got))==0&&!strcmp(got,"AUTO-IMPORT"));

    CHECK(saveshare_import(saves,inc,msg,sizeof(msg))==2);
    CHECK(saveshare_incoming_count(inc)==0);
    snprintf(p,sizeof(p),"%s/%s (1).state2",saves,stem);
    CHECK(rd(p,got,sizeof(got))==0&&!strcmp(got,"STATE-DATA"));

    kill(srv,SIGTERM); waitpid(srv,NULL,0);
    remove("/tmp/tsuchi.saveshare.pid");

    if(failures){ fprintf(stderr,"%d saveshare check(s) failed\n",failures); return 1; }
    printf("saveshare: filter, list, HTTP download/upload, unique names, import OK\n");
    return 0;
}

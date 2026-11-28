/* Host-side check for src/quickmenu.c: UDP command payloads, session parsing,
 * newest-state selection and slot promotion. */
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/stat.h>

static int failures;
#define CHECK(c) do { if(!(c)){ fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c); failures++; } } while(0)
static void wr(const char *p,const char *s){ FILE*f=fopen(p,"wb"); if(f){ fputs(s,f); fclose(f); } }
static int rd(const char *p,char *b,int n){ FILE*f=fopen(p,"rb"); if(!f)return -1; size_t g=fread(b,1,(size_t)n-1,f); fclose(f); b[g]=0; return 0; }

int main(int argc,char**argv){
    if(argc<2){ fprintf(stderr,"usage: %s <tmpdir>\n",argv[0]); return 2; }
    char p[900],buf[256];
    const char *port="55677";
    setenv("TSUCHI_RA_PORT",port,1);
    int s=socket(AF_INET,SOCK_DGRAM,0);
    CHECK(s>=0);
    struct sockaddr_in a; memset(&a,0,sizeof(a));
    a.sin_family=AF_INET; a.sin_port=htons((uint16_t)atoi(port));
    a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    CHECK(bind(s,(struct sockaddr*)&a,sizeof(a))==0);

    static const char *acts[]={"save","load","shot","menu","pause","fast","reset","exit"};
    for(int i=0;i<8;i++){
        CHECK(qm_send(acts[i],NULL,0)==0);
        char got[128]; memset(got,0,sizeof(got));
        ssize_t n=recv(s,got,sizeof(got)-1,0);
        CHECK(n>0);
        char want[64]=""; snprintf(want,sizeof(want),"%s",qm_action_cmd(i));
        CHECK(!strcmp(got,want));
    }
    CHECK(qm_send("bogus",NULL,0)==-1);
    CHECK(qm_command_for("status",NULL)==1);
    close(s);

    /* session file */
    snprintf(p,sizeof(p),"%s/ingame",argv[1]);
    char line[64]; snprintf(line,sizeof(line),"%d\n",(int)getpid()); wr(p,line);
    int pid=0,portf=0;
    CHECK(qm_session(p,&pid,&portf)==1 && pid==(int)getpid() && !portf);
    wr(p,"999999\n");
    CHECK(qm_session(p,NULL,NULL)==0);
    snprintf(line,sizeof(line),"%d port\n",(int)getpid()); wr(p,line);
    CHECK(qm_session(p,&pid,&portf)==1 && portf);

    /* states: .state old, .state.auto stale, .state3 new */
    char saves[700]; snprintf(saves,sizeof(saves),"%s/saves",argv[1]);
    snprintf(p,sizeof(p),"mkdir -p '%s'",saves); if(system(p)){}
    const char *rom="/Roms/FC/001 C 超级马里奥.nes";
    char s0[900],s3[900],auto_[900],s3png[900],autopng[900];
    qm_state_path(saves,rom,0,s0,sizeof(s0));
    qm_state_path(saves,rom,3,s3,sizeof(s3));
    qm_state_path(saves,rom,10,auto_,sizeof(auto_));
    snprintf(s3png,sizeof(s3png),"%s.png",s3);
    snprintf(autopng,sizeof(autopng),"%s.png",auto_);
    CHECK(strstr(s0,"001 C 超级马里奥.state"));
    CHECK(strstr(auto_,".state.auto"));
    wr(s0,"old"); wr(auto_,"stale");
    sleep(1);
    wr(s3,"new"); wr(s3png,"thumb");
    CHECK(qm_newest_slot(saves,rom)==3);
    CHECK(qm_newest_state(saves,rom,buf,sizeof(buf))==3 && strstr(buf,".state3"));
    CHECK(qm_promote_newest(saves,rom,buf,sizeof(buf))==3);
    char val[64]; CHECK(rd(auto_,val,sizeof(val))==0 && !strcmp(val,"new"));
    CHECK(rd(autopng,val,sizeof(val))==0 && !strcmp(val,"thumb"));
    CHECK(qm_save_slot(saves,rom,1,buf,sizeof(buf))==0);
    char s1[900]; qm_state_path(saves,rom,1,s1,sizeof(s1));
    CHECK(rd(s1,val,sizeof(val))==0 && !strcmp(val,"new"));

    if(failures){ fprintf(stderr,"%d quickmenu check(s) failed\n",failures); return 1; }
    printf("quickmenu: UDP commands, session, newest state and slots OK\n");
    return 0;
}

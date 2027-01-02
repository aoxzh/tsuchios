/* LAN status page. No password, like save sharing: trusted network only.
 *
 *   GET  /                      HTML status
 *   GET  /api/status            JSON
 *   POST /api/task/<id>         check, clear-scan, clear-catalog, or space
 *
 * backup, rescan, reboot, and shell are not on this server. The page cannot
 * delete ROMs or saves; the task module is the only write.
 */
#define _GNU_SOURCE
#include "tsuchi.h"
#include "paths.h"

#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const char *WEB_TASKS[]={"check","clear-scan","clear-catalog","space",NULL};

static int send_all(int fd,const char *buf,size_t n){
    size_t off=0;
    while(off<n){
        ssize_t w=send(fd,buf+off,n-off,MSG_NOSIGNAL);
        if(w<0){ if(errno==EINTR) continue; return -1; }
        if(w==0) return -1;
        off+=(size_t)w;
    }
    return 0;
}
static void respond(int fd,int code,const char *ctype,const char *body,long len){
    char h[400];
    const char *why=code==200?"OK":code==403?"Forbidden":code==404?"Not Found":"Error";
    int n=snprintf(h,sizeof(h),
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %ld\r\n"
        "Connection: close\r\nCache-Control: no-store\r\n\r\n",
        code,why,ctype,len);
    if(n>0) send_all(fd,h,(size_t)n);
    if(body&&len>0) send_all(fd,body,(size_t)len);
}
static void json_esc(const char *s,char *out,int n){
    int o=0;
    if(!s) s="";
    for(const unsigned char *p=(const unsigned char *)s;*p&&o<n-8;p++){
        if(*p=='"'||*p=='\\'){ if(o+2<n){ out[o++]='\\'; out[o++]=*p; } }
        else if(*p<0x20){ /* drop */ }
        else out[o++]=*p;
    }
    out[o]=0;
}
static int file_here(const char *dir,const char *name){
    char path[512];
    if(!dir||snprintf(path,sizeof(path),"%s/%s",dir,name)>=(int)sizeof(path)) return 0;
    return access(path,F_OK)==0;
}
static int read_battery(void){
    static const char *cands[]={
        "/sys/class/power_supply/axp2202-battery/capacity",
        "/sys/class/power_supply/battery/capacity",
        NULL
    };
    for(int i=0;cands[i];i++){
        FILE *f=fopen(cands[i],"r");
        if(!f) continue;
        int v=-1; if(fscanf(f,"%d",&v)!=1) v=-1;
        fclose(f);
        if(v>=0&&v<=100) return v;
    }
    return -1;
}
static void read_version(char *out,int n){
    snprintf(out,(size_t)n,"unknown");
    FILE *f=fopen("/etc/os-release","r");
    if(!f) return;
    char line[160];
    while(fgets(line,sizeof(line),f)){
        if(strncmp(line,"PRETTY_NAME=",12)) continue;
        char *s=line+12;
        if(*s=='"') s++;
        s[strcspn(s,"\"\r\n")]=0;
        size_t i=0;
        for(;s[i]&&i+1<(size_t)n;i++) out[i]=s[i];
        out[i]=0;
        break;
    }
    fclose(f);
}
/* Append up to `max` JSON strings from a text file. kind=1 keeps "[name]"
 * headers (without brackets); kind=0 keeps non-empty lines that are not headers. */
static int append_lines(char *js,int cap,int o,const char *path,int kind,int max){
    FILE *f=fopen(path,"r");
    if(!f) return o;
    char line[300]; int n=0, first=1;
    while(n<max&&fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        if(!line[0]) continue;
        int header=line[0]=='[';
        if(kind==1&&!header) continue;
        if(kind==0&&header) continue;
        if(header){
            char *e=strchr(line,']'); if(!e) continue;
            *e=0;
            memmove(line,line+1,strlen(line));
        }
        char esc[400]; json_esc(line,esc,sizeof(esc));
        int w=snprintf(js+o,(size_t)(cap-o),"%s\"%s\"",first?"":",",esc);
        if(w<0||o+w>=cap-2) break;
        o+=w; first=0; n++;
    }
    fclose(f);
    return o;
}

static int sb_cat(char *out,int cap,int o,const char *fmt,...){
    if(o<0||o>=cap) return cap;
    va_list ap; va_start(ap,fmt);
    int w=vsnprintf(out+o,(size_t)(cap-o),fmt,ap);
    va_end(ap);
    if(w<0) return cap;
    return (o+w>=cap)?cap:(o+w);
}

int webdash_status(const char *config,const char *state_path,char *out,int cap){
    if(!out||cap<32) return -1;
    char ver[120]; read_version(ver,sizeof(ver));
    char vesc[160]; json_esc(ver,vesc,sizeof(vesc));
    int bat=read_battery();
    char batbuf[16];
    if(bat<0) snprintf(batbuf,sizeof(batbuf),"null");
    else snprintf(batbuf,sizeof(batbuf),"%d",bat);
    int o=sb_cat(out,cap,0,
        "{\"ok\":true,\"scan_cache\":%s,\"settings\":%s,\"history\":%s,\"battery\":%s,\"version\":\"%s\"",
        file_here(config,"index.cache")?"true":"false",
        (file_here(config,"settings.bin")||file_here(config,"system.conf"))?"true":"false",
        file_here(config,"history.txt")?"true":"false",
        batbuf, vesc);
    if(config) sysconf_load(config);
    int h12=sysconf_get(SC_HOUR12)?1:0;
    char clk[16];
    time_t now=time(NULL); struct tm tm; localtime_r(&now,&tm);
    if(clock_format(tm.tm_hour,tm.tm_min,h12,clk,sizeof(clk))!=0) clk[0]=0;
    o=sb_cat(out,cap,o,",\"hour12\":%s,\"clock\":\"%s\"",h12?"true":"false",clk);
    {
        int low=sysconf_get(SC_LOW_BAT);
        o=sb_cat(out,cap,o,",\"low_bat\":%d,\"battery_low\":%s",
                 low,battery_low_at(bat,low)?"true":"false");
        o=sb_cat(out,cap,o,",\"ui_sound\":%s",
                 ui_sound_on(sysconf_get(SC_UI_SOUND))?"true":"false");
        o=sb_cat(out,cap,o,",\"show_file\":%s",
                 sysconf_get(SC_SHOW_FILE)?"true":"false");
        o=sb_cat(out,cap,o,",\"confirm_launch\":%s",
                 launch_needs_confirm(sysconf_get(SC_CONFIRM_LAUNCH))?"true":"false");
        o=sb_cat(out,cap,o,",\"boot_last\":%s",
                 boot_last_on(sysconf_get(SC_BOOT_LAST))?"true":"false");
    }
    o=sb_cat(out,cap,o,",\"recent\":[");
    char hist[512];
    if(o<cap&&config&&snprintf(hist,sizeof(hist),"%s/history.txt",config)<(int)sizeof(hist))
        o=append_lines(out,cap,o,hist,0,8);
    o=sb_cat(out,cap,o,"],\"played\":[");
    {
        ActivityRow rows[6];
        char ppath[512];
        int pn=0;
        if(config&&snprintf(ppath,sizeof(ppath),"%s/playtime.txt",config)<(int)sizeof(ppath))
            pn=activity_top(ppath,rows,6);
        if(pn<0) pn=0;
        for(int i=0;i<pn&&o<cap-220;i++){
            char esc[200];
            char rom[120];
            size_t L=strlen(rows[i].rom);
            if(L>=sizeof(rom)) L=sizeof(rom)-1;
            memcpy(rom,rows[i].rom,L);
            rom[L]=0;
            json_esc(rom,esc,sizeof(esc));
            int next=sb_cat(out,cap,o,"%s{\"secs\":%u,\"launches\":%u,\"rom\":\"%s\"}",
                            i?",":"",rows[i].secs,rows[i].launches,esc);
            if(next>=cap-2) break;
            o=next;
        }
    }
    o=sb_cat(out,cap,o,"],\"favourites\":[");
    char favp[512];
    if(o<cap&&config&&snprintf(favp,sizeof(favp),"%s/fav.txt",config)<(int)sizeof(favp))
        o=append_lines(out,cap,o,favp,0,8);
    o=sb_cat(out,cap,o,"],\"hidden\":[");
    char hidp[512];
    if(o<cap&&config&&snprintf(hidp,sizeof(hidp),"%s/hidden.txt",config)<(int)sizeof(hidp))
        o=append_lines(out,cap,o,hidp,0,8);
    o=sb_cat(out,cap,o,"],\"collections\":[");
    char coll[512];
    if(o<cap&&config&&snprintf(coll,sizeof(coll),"%s/collections.txt",config)<(int)sizeof(coll))
        o=append_lines(out,cap,o,coll,1,8);
    o=sb_cat(out,cap,o,"],\"launcher\":");
    char raw[1200]="";
    FILE *sf=state_path?fopen(state_path,"r"):NULL;
    if(sf){
        if(!fgets(raw,sizeof(raw),sf)) raw[0]=0;
        raw[strcspn(raw,"\r\n")]=0;
        fclose(sf);
    }
    if(!raw[0]) o=sb_cat(out,cap,o,"null}");
    else {
        char esc[1600]; json_esc(raw,esc,sizeof(esc));
        o=sb_cat(out,cap,o,"\"%s\"}",esc);
    }
    if(o<0||o>=cap){ snprintf(out,(size_t)cap,"{\"ok\":false}"); return -1; }
    return o;
}

static void page(int fd,const char *config,const char *state){
    char st[4096];
    int n=webdash_status(config,state,st,sizeof(st));
    if(n<0){ respond(fd,500,"text/plain","status failed\n",14); return; }
    char *html=malloc(24576);
    if(!html){ respond(fd,500,"text/plain","oom\n",4); return; }
    /* notr: the page is a fixed bilingual document, not a launcher string. */
    int o=snprintf(html,24576,
        "<!doctype html><meta charset=utf-8><meta name=viewport content=\"width=device-width,initial-scale=1\">"
        "<title>TsuchiOS</title>"
        "<style>"
        ":root{--bg:#121318;--card:#1c1e26;--line:#2d303c;--txt:#f0f1f4;--dim:#9aa0ae;--acc:#e06c50;--ok:#4ec880;--info:#5e9cf2}"
        "*{box-sizing:border-box}body{background:var(--bg);color:var(--txt);font:15px/1.5 system-ui,-apple-system,sans-serif;padding:20px;max-width:980px;margin:auto}"
        "a{color:var(--acc);text-decoration:none}a:hover{text-decoration:underline}"
        "header{display:flex;flex-wrap:wrap;gap:12px;align-items:center;justify-content:space-between;margin-bottom:18px;padding-bottom:14px;border-bottom:1px solid var(--line)}"
        ".brand{display:flex;align-items:center;gap:10px}.brand h1{margin:0;font-size:24px;letter-spacing:-.02em}"
        ".pill{display:inline-flex;align-items:center;gap:6px;padding:4px 10px;border-radius:999px;font-size:12px;font-weight:600;background:#262934;color:var(--txt);border:1px solid var(--line)}"
        ".pill.ok{background:rgba(78,200,128,.14);color:var(--ok);border-color:rgba(78,200,128,.35)}"
        ".pill.info{background:rgba(94,156,242,.14);color:var(--info);border-color:rgba(94,156,242,.35)}"
        ".pill.warn{background:rgba(224,108,80,.14);color:var(--acc);border-color:rgba(224,108,80,.35)}"
        ".nav{display:flex;gap:8px;flex-wrap:wrap}.nav a{padding:7px 13px;border-radius:10px;background:var(--card);border:1px solid var(--line);color:var(--txt);font-weight:600;font-size:13px}"
        ".nav a:hover{border-color:var(--acc);text-decoration:none}"
        ".kpis{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:12px;margin:14px 0}"
        ".kpi{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px 16px}"
        ".kpi .k{font-size:12px;color:var(--dim);text-transform:uppercase;letter-spacing:.04em}.kpi .v{font-size:20px;font-weight:700;margin-top:4px}.kpi .sub{font-size:12px;color:var(--dim);margin-top:4px}"
        ".grid2{display:grid;grid-template-columns:repeat(auto-fit,minmax(320px,1fr));gap:14px}"
        "section{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px 18px;margin:14px 0}"
        "section h3{margin:0 0 10px;font-size:16px;display:flex;align-items:center;justify-content:space-between}"
        ".bar-row{display:grid;grid-template-columns:72px 1fr 48px;gap:10px;align-items:center;margin:7px 0;font-size:13px}"
        ".track{height:8px;background:#272a35;border-radius:999px;overflow:hidden}.fill{height:100%%;background:linear-gradient(90deg,var(--acc),#f09673);border-radius:999px}"
        ".shots{display:grid;grid-template-columns:repeat(auto-fill,minmax(130px,1fr));gap:10px}"
        ".shot{display:block;background:#15171e;border:1px solid var(--line);border-radius:10px;overflow:hidden;font-size:11px;color:var(--dim)}"
        ".shot img{width:100%%;aspect-ratio:1/1;object-fit:cover;display:block}.shot span{display:block;padding:5px 7px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}"
        ".list-row{display:flex;justify-content:space-between;gap:10px;padding:7px 0;border-bottom:1px solid #252834;font-size:13px}.list-row:last-child{border-bottom:0}"
        "button{background:var(--acc);color:#18181c;border:0;border-radius:9px;padding:8px 14px;margin:4px 8px 4px 0;font-weight:700;cursor:pointer;font-size:13px}button:hover{filter:brightness(1.08)}"
        "pre{white-space:pre-wrap;color:#cfd4df;background:#14161c;border:1px solid var(--line);border-radius:10px;padding:12px;font-size:12px;overflow:auto;max-height:320px}"
        "small{color:var(--dim)}details summary{cursor:pointer;color:var(--dim);font-size:13px;font-weight:600}"
        "</style>"
        "<header><div class=brand><h1>TsuchiOS</h1><span id=devpill class=pill>H700</span></div>"
        "<div class=nav><a href=\"/library\">Library / 游戏库</a>" /* notr */
        "<a id=sharelnk href=\"#\">Save Share / 存档共享 :8787</a></div></header>" /* notr */
        "<p><small>Status on this LAN. No password — turn it off when you are done. "
        "局域网状态。没有密码，用完请关闭。</small></p>" /* notr */
        "<div class=kpis>"
        "<div class=kpi><div class=k>Battery &amp; Clock / 电量与时钟</div><div class=v id=kbat>--</div><div class=sub id=kclk>--</div></div>" /* notr */
        "<div class=kpi><div class=k>Game Library / 游戏库</div><div class=v id=klib>--</div><div class=sub id=kcht>--</div></div>" /* notr */
        "<div class=kpi><div class=k>RetroAchievements / 复古成就</div><div class=v id=kchv>--</div><div class=sub id=kchvs>--</div></div>" /* notr */
        "<div class=kpi><div class=k>LAN Netplay / 局域网联机</div><div class=v id=knp>--</div><div class=sub id=knps>--</div></div>" /* notr */
        "</div>"
        "<div class=grid2>"
        "<section><h3>Systems / 机种分布 <small id=syscnt></small></h3><div id=bars><small>Loading...</small></div></section>" /* notr */
        "<section><h3>Most Played / 常玩游戏</h3><div id=played><small>Loading...</small></div></section>" /* notr */
        "</div>"
        "<section><h3>Screenshots / 游戏截图 <small id=shotcnt></small></h3><div id=shots class=shots><small>Loading...</small></div></section>" /* notr */
        "<section><h3>Maintenance / 维护</h3>" /* notr */
        "<p><small>These do not delete games or saves. 不删除游戏和存档。</small></p>" /* notr */
        "<button data-id=check>Check config</button>"
        "<button data-id=clear-scan>Clear scan cache</button>"
        "<button data-id=clear-catalog>Clear theme cache</button>"
        "<button data-id=space>Free space</button>"
        "<pre id=m style=display:none></pre></section>"
        "<section><details><summary>Status JSON / 原始状态数据</summary><pre id=s>loading</pre></details></section>" /* notr */
        "<script>"
        "document.getElementById('sharelnk').href='http://'+location.hostname+':8787/';"
        "const esc=s=>String(s||'').replace(/[&<>\"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','\"':'&quot;',\"'\":'&#39;'}[c]));"
        "const fmtT=s=>{const h=Math.floor(s/3600),m=Math.floor((s%%3600)/60);return h?h+'h '+m+'m':m+'m'};"
        "async function jget(u){try{const r=await fetch(u);return r.ok?await r.json():null}catch(e){return null}}"
        "async function load(){"
        "const [st,dev,cnt,chv,np,sht,cht]=await Promise.all([jget('/api/status'),jget('/api/device'),jget('/api/counts'),jget('/api/cheevos'),jget('/api/netplay'),jget('/api/shots'),jget('/api/cheats')]);"
        "if(st){document.getElementById('s').textContent=JSON.stringify(st,null,2);"
        "document.getElementById('kbat').textContent=st.battery==null?'N/A':st.battery+'%%';"
        "document.getElementById('kclk').textContent=(st.clock||'')+(st.version?' · '+st.version:'');"
        "const pl=st.played||[];const pe=document.getElementById('played');"
        "pe.innerHTML=pl.length?pl.slice(0,6).map(x=>'<div class=list-row><span>'+esc((x.rom||'').split('/').pop())+'</span><span style=color:var(--dim)>'+fmtT(x.secs||x.seconds||0)+' ('+(x.launches||0)+'x)</span></div>').join(''):'<small>No play history yet</small>';}"
        "if(dev&&dev.model){document.getElementById('devpill').textContent=dev.model;}"
        "if(cnt&&cnt.rows){const tot=cnt.rows.reduce((a,b)=>a+(b.count||0),0);const mx=Math.max(1,...cnt.rows.map(x=>x.count||0));"
        "document.getElementById('klib').textContent=tot+' ROMs';"
        "document.getElementById('syscnt').textContent=cnt.rows.length+' systems';"
        "document.getElementById('bars').innerHTML=cnt.rows.length?cnt.rows.slice(0,10).map(x=>'<div class=bar-row><a href=\"/library?path='+encodeURIComponent(x.system)+'\">'+esc(x.system)+'</a><div class=track><div class=fill style=\"width:'+Math.round((x.count||0)*100/mx)+'%%\"></div></div><span style=text-align:right;color:var(--dim)>'+x.count+'</span></div>').join(''):'<small>No ROMs found</small>';}"
        "if(cht&&cht.paths){document.getElementById('kcht').textContent=cht.paths.length+' games with .cht cheats';}"
        "if(chv){document.getElementById('kchv').innerHTML=chv.enable?'<span class=\"pill ok\">'+(chv.hardcore?'Hardcore':'Enabled')+'</span>':'<span class=pill>Off</span>';"
        "document.getElementById('kchvs').textContent=chv.username?('User: '+chv.username):'Not configured';}"
        "if(np){const cl=np.mode==='host'?'ok':(np.mode==='client'?'info':'');"
        "document.getElementById('knp').innerHTML='<span class=\"pill '+cl+'\">'+(np.mode||'off').toUpperCase()+'</span>';"
        "document.getElementById('knps').textContent=np.mode==='client'?(np.host_ip+':'+np.port):(np.mode==='host'?('Port '+np.port+' · '+np.nickname):'Disabled');}"
        "if(sht&&sht.rows){document.getElementById('shotcnt').textContent=sht.rows.length+' files';"
        "document.getElementById('shots').innerHTML=sht.rows.length?sht.rows.slice(0,8).map(x=>'<a class=shot target=_blank href=\"/api/shot-file?name='+encodeURIComponent(x.name)+'\"><img loading=lazy src=\"/api/shot-file?name='+encodeURIComponent(x.name)+'\"><span>'+esc(x.name)+'</span></a>').join(''):'<small>No screenshots yet</small>';}}"
        "load();document.querySelectorAll('button').forEach(b=>b.onclick=async()=>{"
        "const m=document.getElementById('m');m.style.display='block';m.textContent='Running...';"
        "const r=await fetch('/api/task/'+b.dataset.id,{method:'POST'});"
        "m.textContent=await r.text();load()});</script>");
    if(o<0) o=0;
    respond(fd,200,"text/html; charset=utf-8",html,o);
    free(html);
}
static void htmlesc(const char *s,char *out,int n){
    int o=0;
    if(!s) s="";
    for(const unsigned char *p=(const unsigned char *)s;*p&&o<n-8;p++){
        if(*p=='&'){ memcpy(out+o,"&amp;",5); o+=5; }
        else if(*p=='<'){ memcpy(out+o,"&lt;",4); o+=4; }
        else if(*p=='>'){ memcpy(out+o,"&gt;",4); o+=4; }
        else if(*p=='"'){ memcpy(out+o,"&quot;",6); o+=6; }
        else out[o++]=*p;
    }
    out[o]=0;
}
static int urldec(const char *s,char *out,int n){
    int o=0;
    for(;*s&&o<n-1;s++){
        if(*s=='%'&&s[1]&&s[2]){
            char h[3]={s[1],s[2],0}; char *end=NULL;
            long v=strtol(h,&end,16);
            if(end&&end-h==2){ out[o++]=(char)v; s+=2; continue; }
        } else if(*s=='+'){ out[o++]=' '; continue; }
        out[o++]=*s;
    }
    out[o]=0;
    return o;
}
static const char *query_val(const char *target,const char *key,char *out,int cap){
    const char *q=strchr(target,'?');
    if(!q){ if(out&&cap>0) out[0]=0; return out; }
    size_t klen=strlen(key);
    for(const char *p=q+1;*p;){
        if(!strncmp(p,key,klen)&&p[klen]=='='){
            p+=klen+1;
            char raw[400]; int i=0;
            while(*p&&*p!='&'&&i<(int)sizeof(raw)-1) raw[i++]=*p++;
            raw[i]=0;
            urldec(raw,out,cap);
            return out;
        }
        const char *amp=strchr(p,'&');
        if(!amp) break;
        p=amp+1;
    }
    if(out&&cap>0) out[0]=0;
    return out;
}
static int fold_eq(char a,char b){
    if(a>='A'&&a<='Z') a=(char)(a-'A'+'a');
    if(b>='A'&&b<='Z') b=(char)(b-'A'+'a');
    return a==b;
}
/* Empty filter matches everything. Otherwise a case-insensitive substring. */
static int name_hit(const char *name,const char *q){
    if(!q||!q[0]) return 1;
    if(!name) return 0;
    for(const char *s=name;*s;s++){
        const char *a=s,*b=q;
        while(*a&&*b&&fold_eq(*a,*b)){ a++; b++; }
        if(!*b) return 1;
    }
    return 0;
}
static int library_json(const char *rel,const char *q,char **body){
    const char *roots[4];
    int nr=browse_roots(roots,4);
    BrowseEnt *ent=calloc(400,sizeof(BrowseEnt));
    if(!ent) return -1;
    int trunc=0;
    int n=browse_list(roots,nr,rel?rel:"",ent,400,&trunc);
    if(n<0){ free(ent); return -1; }
    char *js=malloc(96*1024);
    if(!js){ free(ent); return -1; }
    char pesc[400], qesc[160];
    json_esc(rel?rel:"",pesc,sizeof(pesc));
    json_esc(q?q:"",qesc,sizeof(qesc));
    int o=snprintf(js,96*1024,
        "{\"ok\":true,\"path\":\"%s\",\"q\":\"%s\",\"truncated\":%s,\"dirs\":[",
        pesc,qesc,trunc?"true":"false");
    int first=1;
    for(int i=0;i<n&&o<90*1024;i++) if(ent[i].is_dir&&name_hit(ent[i].name,q)){
        char e[240]; json_esc(ent[i].name,e,sizeof(e));
        o+=snprintf(js+o,96*1024-(size_t)o,"%s\"%s\"",first?"":",",e);
        first=0;
    }
    o+=snprintf(js+o,96*1024-(size_t)o,"],\"files\":[");
    first=1;
    for(int i=0;i<n&&o<90*1024;i++) if(!ent[i].is_dir&&name_hit(ent[i].name,q)){
        char e[240]; json_esc(ent[i].name,e,sizeof(e));
        int rom=rom_name_ok(ent[i].name);
        o+=snprintf(js+o,96*1024-(size_t)o,"%s{\"name\":\"%s\",\"rom\":%s}",
                    first?"":",",e,rom?"true":"false");
        first=0;
    }
    o+=snprintf(js+o,96*1024-(size_t)o,"]}");
    free(ent);
    *body=js;
    return o;
}
static void library_page(int fd,const char *rel,const char *q){
    const char *roots[4];
    int nr=browse_roots(roots,4);
    BrowseEnt *ent=calloc(400,sizeof(BrowseEnt));
    if(!ent){ respond(fd,500,"text/plain","oom\n",4); return; }
    int trunc=0;
    int n=browse_list(roots,nr,rel?rel:"",ent,400,&trunc);
    if(n<0){ free(ent); respond(fd,400,"text/plain","bad path\n",9); return; }
    char *html=malloc(128*1024);
    if(!html){ free(ent); respond(fd,500,"text/plain","oom\n",4); return; }
    char pesc[400], qesc[160], pathv[400];
    htmlesc(rel&&*rel?rel:"Roms",pesc,sizeof(pesc));
    htmlesc(q?q:"",qesc,sizeof(qesc));
    htmlesc(rel?rel:"",pathv,sizeof(pathv));
    /* notr: fixed bilingual page, not a launcher string. */
    int o=snprintf(html,128*1024,
        "<!doctype html><meta charset=utf-8><meta name=viewport content=\"width=device-width\">"
        "<title>TsuchiOS library</title>"
        "<style>body{background:#16171c;color:#eee;font:16px system-ui,sans-serif;padding:24px;max-width:720px;margin:auto}"
        "a{color:#e0a070}li{margin:6px 0}small{color:#999}input{margin:4px 4px 4px 0;padding:6px}</style>"
        "<p><a href=\"/\">Status / 状态</a></p>" /* notr */
        "<p><small>Read only. This page does not start games. 只读，不能从这里启动。</small></p>" /* notr */
        "<form action=\"/library\" method=\"get\">"
        "<input type=hidden name=path value=\"%s\">"
        "<input name=q value=\"%s\" placeholder=\"filter\">"
        "<button>Filter</button></form>" /* notr */
        "<h2>%s</h2><ul>",pathv,qesc,pesc);
    if(rel&&*rel){
        char parent[240]; snprintf(parent,sizeof(parent),"%s",rel);
        char *sl=strrchr(parent,'/');
        if(sl) *sl=0; else parent[0]=0;
        char enc[400];
        int ei=0;
        for(const char *p=parent;*p&&ei<(int)sizeof(enc)-4;p++){
            if((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='/'||*p=='-'||*p=='_'||*p=='.')
                enc[ei++]=*p;
            else ei+=snprintf(enc+ei,sizeof(enc)-(size_t)ei,"%%%02X",(unsigned char)*p);
        }
        enc[ei]=0;
        o+=snprintf(html+o,128*1024-(size_t)o,"<li><a href=\"/library%s%s\">..</a></li>",
                    parent[0]?"?path=":"",enc);
    }
    for(int i=0;i<n&&o<120*1024;i++){
        if(!name_hit(ent[i].name,q)) continue;
        char e[240]; htmlesc(ent[i].name,e,sizeof(e));
        if(ent[i].is_dir){
            char next[360];
            if(rel&&*rel) snprintf(next,sizeof(next),"%s/%s",rel,ent[i].name);
            else snprintf(next,sizeof(next),"%s",ent[i].name);
            char enc[500]; int ei=0;
            for(const char *p=next;*p&&ei<(int)sizeof(enc)-4;p++){
                if((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='/'||*p=='-'||*p=='_'||*p=='.')
                    enc[ei++]=*p;
                else ei+=snprintf(enc+ei,sizeof(enc)-(size_t)ei,"%%%02X",(unsigned char)*p);
            }
            enc[ei]=0;
            o+=snprintf(html+o,128*1024-(size_t)o,"<li><a href=\"/library?path=%s\">%s/</a></li>",enc,e);
        } else if(rom_name_ok(ent[i].name)){
            o+=snprintf(html+o,128*1024-(size_t)o,"<li>%s <small>game</small></li>",e); /* notr */
        } else {
            o+=snprintf(html+o,128*1024-(size_t)o,"<li>%s <small>not a game</small></li>",e); /* notr */
        }
    }
    if(trunc) o+=snprintf(html+o,128*1024-(size_t)o,"<li><small>truncated</small></li>");
    o+=snprintf(html+o,128*1024-(size_t)o,"</ul>");
    free(ent);
    if(o<0) o=0;
    respond(fd,200,"text/html; charset=utf-8",html,o);
    free(html);
}
static int task_allowed(const char *id){
    for(int i=0;WEB_TASKS[i];i++) if(!strcmp(id,WEB_TASKS[i])) return 1;
    return 0;
}
static void handle(int fd,const char *config,const char *state){
    char req[8192]; ssize_t n=recv(fd,req,sizeof(req)-1,0);
    if(n<=0) return;
    req[n]=0;
    char method[16]={0},target[512]={0};
    if(sscanf(req,"%15s %511s",method,target)!=2){
        respond(fd,400,"text/plain","bad request\n",12); return;
    }
    char rel[240]; query_val(target,"path",rel,sizeof(rel));
    char filt[64]; query_val(target,"q",filt,sizeof(filt));
    char stem[80]; query_val(target,"stem",stem,sizeof(stem));
    char gw[16], gh[16];
    query_val(target,"w",gw,sizeof(gw));
    query_val(target,"h",gh,sizeof(gh));
    char romq[360];
    query_val(target,"rom",romq,sizeof(romq));
    char shotname[160];
    query_val(target,"name",shotname,sizeof(shotname));
    char *qq=strchr(target,'?'); if(qq) *qq=0;
    if(!strcmp(method,"GET")&&(!strcmp(target,"/")||!strcmp(target,"/index.html"))){
        page(fd,config,state); return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/library")){
        library_page(fd,rel,filt); return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/device")){
        const DeviceProfile *dp=device_profile();
        char et[64], em[96], body[320];
        json_esc(dp->target,et,sizeof(et));
        json_esc(dp->model,em,sizeof(em));
        int dn=snprintf(body,sizeof(body),
            "{\"ok\":true,\"target\":\"%s\",\"model\":\"%s\",\"rotation_ccw\":%d,"
            "\"has_wifi\":%s,\"has_bt\":%s,\"has_lid\":%s,\"led_rings\":%d,\"has_sticks\":%d}\n",
            et,em,dp->rotation_ccw,dp->has_wifi?"true":"false",dp->has_bt?"true":"false",
            dp->has_lid?"true":"false",dp->led_rings,dp->has_sticks);
        if(dn<0||dn>=(int)sizeof(body)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",body,dn);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/cheevos")){
        char body[512];
        int cn=cheevos_status_json(config,body,sizeof(body));
        if(cn<0){ respond(fd,500,"text/plain","failed\n",7); return; }
        respond(fd,200,"application/json",body,cn);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/netplay")){
        char body[512];
        int nn=netplay_status_json(config,body,sizeof(body));
        if(nn<0){ respond(fd,500,"text/plain","failed\n",7); return; }
        respond(fd,200,"application/json",body,nn);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/shot-file")){
        const char *dir=shots_folder();
        if(!dir||!shotname[0]||shotname[0]=='.'||strchr(shotname,'/')||strchr(shotname,'\\')||strstr(shotname,"..")){
            respond(fd,400,"text/plain","bad name\n",9); return;
        }
        const char *dot=strrchr(shotname,'.');
        const char *ct=NULL;
        if(dot&&!strcasecmp(dot,".png")) ct="image/png";
        else if(dot&&(!strcasecmp(dot,".jpg")||!strcasecmp(dot,".jpeg"))) ct="image/jpeg";
        else if(dot&&!strcasecmp(dot,".bmp")) ct="image/bmp";
        if(!ct){ respond(fd,400,"text/plain","bad type\n",9); return; }
        char full[640];
        if(snprintf(full,sizeof(full),"%s/%s",dir,shotname)>=(int)sizeof(full)){
            respond(fd,400,"text/plain","bad name\n",9); return;
        }
        int sfd=open(full,O_RDONLY|O_NOFOLLOW);
        if(sfd<0){ respond(fd,404,"text/plain","not found\n",10); return; }
        struct stat st;
        if(fstat(sfd,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>8*1024*1024){
            close(sfd); respond(fd,404,"text/plain","not found\n",10); return;
        }
        char *buf=malloc((size_t)st.st_size);
        if(!buf){ close(sfd); respond(fd,500,"text/plain","oom\n",4); return; }
        size_t off=0, want=(size_t)st.st_size;
        while(off<want){
            ssize_t r=read(sfd,buf+off,want-off);
            if(r<0){ if(errno==EINTR) continue; break; }
            if(r==0) break;
            off+=(size_t)r;
        }
        close(sfd);
        if(off!=want){ free(buf); respond(fd,500,"text/plain","read failed\n",12); return; }
        respond(fd,200,ct,buf,(long)off);
        free(buf);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/geometry")){
        int w=atoi(gw), h=atoi(gh);
        if(w<1||h<1||w>8192||h>8192){ respond(fd,400,"text/plain","bad size\n",9); return; }
        int dw=0,dh=0,ox=0,oy=0;
        disp_scale_geometry(w,h,&dw,&dh,&ox,&oy);
        char body[160];
        int n=snprintf(body,sizeof(body),
            "{\"ok\":true,\"w\":%d,\"h\":%d,\"draw_w\":%d,\"draw_h\":%d,\"ox\":%d,\"oy\":%d}\n",
            w,h,dw,dh,ox,oy);
        respond(fd,200,"application/json",body,n);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/iscale")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char sp[512];
        int k=config?snprintf(sp,sizeof(sp),"%s/game-scale.txt",config):-1;
        if(k<=0||k>=(int)sizeof(sp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int m=iscale_lookup(sp,romq);
        char body[80];
        int nb=m<0?snprintf(body,sizeof(body),"{\"ok\":true,\"mode\":null}\n")
                  :snprintf(body,sizeof(body),"{\"ok\":true,\"mode\":%d}\n",m);
        if(nb<0||nb>=(int)sizeof(body)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",body,nb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/amute")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char mp[512];
        int mk=config?snprintf(mp,sizeof(mp),"%s/game-mute.txt",config):-1;
        if(mk<=0||mk>=(int)sizeof(mp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int mm=amute_lookup(mp,romq);
        char mbody[80];
        int mnb=mm<0?snprintf(mbody,sizeof(mbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(mbody,sizeof(mbody),"{\"ok\":true,\"mode\":%d}\n",mm);
        if(mnb<0||mnb>=(int)sizeof(mbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",mbody,mnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/vsmooth")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char vp[512];
        int vk=config?snprintf(vp,sizeof(vp),"%s/game-smooth.txt",config):-1;
        if(vk<=0||vk>=(int)sizeof(vp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int vm=vsmooth_lookup(vp,romq);
        char vbody[80];
        int vnb=vm<0?snprintf(vbody,sizeof(vbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(vbody,sizeof(vbody),"{\"ok\":true,\"mode\":%d}\n",vm);
        if(vnb<0||vnb>=(int)sizeof(vbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",vbody,vnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/rewind")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char rp[512];
        int rk=config?snprintf(rp,sizeof(rp),"%s/game-rewind.txt",config):-1;
        if(rk<=0||rk>=(int)sizeof(rp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int rm=rewind_lookup(rp,romq);
        char rbody[80];
        int rnb=rm<0?snprintf(rbody,sizeof(rbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(rbody,sizeof(rbody),"{\"ok\":true,\"mode\":%d}\n",rm);
        if(rnb<0||rnb>=(int)sizeof(rbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",rbody,rnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/ffwd")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char fp[512];
        int fk=config?snprintf(fp,sizeof(fp),"%s/game-ffwd.txt",config):-1;
        if(fk<=0||fk>=(int)sizeof(fp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int fm=ffwd_lookup(fp,romq);
        char fbody[80];
        int fnb=fm<0?snprintf(fbody,sizeof(fbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(fbody,sizeof(fbody),"{\"ok\":true,\"mode\":%d}\n",fm);
        if(fnb<0||fnb>=(int)sizeof(fbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",fbody,fnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/gvol")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char gp[512];
        int gk=config?snprintf(gp,sizeof(gp),"%s/game-vol.txt",config):-1;
        if(gk<=0||gk>=(int)sizeof(gp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int db=0;
        int have=gvol_lookup(gp,romq,&db)==0;
        char gbody[80];
        int gnb=have?snprintf(gbody,sizeof(gbody),"{\"ok\":true,\"db\":%d}\n",db)
                    :snprintf(gbody,sizeof(gbody),"{\"ok\":true,\"db\":null}\n");
        if(gnb<0||gnb>=(int)sizeof(gbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",gbody,gnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/aspect")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char ap[512];
        int ak=config?snprintf(ap,sizeof(ap),"%s/game-aspect.txt",config):-1;
        if(ak<=0||ak>=(int)sizeof(ap)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int am=aspect_lookup(ap,romq);
        char abody[80];
        int anb=am<0?snprintf(abody,sizeof(abody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(abody,sizeof(abody),"{\"ok\":true,\"mode\":%d}\n",am);
        if(anb<0||anb>=(int)sizeof(abody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",abody,anb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/rotate")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char rp[512];
        int rk=config?snprintf(rp,sizeof(rp),"%s/game-rotate.txt",config):-1;
        if(rk<=0||rk>=(int)sizeof(rp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int rm=rotate_lookup(rp,romq);
        char rbody[80];
        int rnb=rm<0?snprintf(rbody,sizeof(rbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(rbody,sizeof(rbody),"{\"ok\":true,\"mode\":%d}\n",rm);
        if(rnb<0||rnb>=(int)sizeof(rbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",rbody,rnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/ahead")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char hp[512];
        int hk=config?snprintf(hp,sizeof(hp),"%s/game-ahead.txt",config):-1;
        if(hk<=0||hk>=(int)sizeof(hp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int hm=ahead_lookup(hp,romq);
        char hbody[80];
        int hnb=hm<0?snprintf(hbody,sizeof(hbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(hbody,sizeof(hbody),"{\"ok\":true,\"mode\":%d}\n",hm);
        if(hnb<0||hnb>=(int)sizeof(hbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",hbody,hnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/fdelay")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char dp[512];
        int dk=config?snprintf(dp,sizeof(dp),"%s/game-delay.txt",config):-1;
        if(dk<=0||dk>=(int)sizeof(dp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int dm=fdelay_lookup(dp,romq);
        char dbody[80];
        int dnb=dm<0?snprintf(dbody,sizeof(dbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(dbody,sizeof(dbody),"{\"ok\":true,\"mode\":%d}\n",dm);
        if(dnb<0||dnb>=(int)sizeof(dbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",dbody,dnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/asave")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char vp[512];
        int vk=config?snprintf(vp,sizeof(vp),"%s/game-asave.txt",config):-1;
        if(vk<=0||vk>=(int)sizeof(vp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int vm=asave_lookup(vp,romq);
        char vbody[80];
        int vnb=vm<0?snprintf(vbody,sizeof(vbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(vbody,sizeof(vbody),"{\"ok\":true,\"mode\":%d}\n",vm);
        if(vnb<0||vnb>=(int)sizeof(vbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",vbody,vnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/crop")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char cp[512];
        int ck=config?snprintf(cp,sizeof(cp),"%s/game-crop.txt",config):-1;
        if(ck<=0||ck>=(int)sizeof(cp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int cm=crop_lookup(cp,romq);
        char cbody[80];
        int cnb=cm<0?snprintf(cbody,sizeof(cbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(cbody,sizeof(cbody),"{\"ok\":true,\"mode\":%d}\n",cm);
        if(cnb<0||cnb>=(int)sizeof(cbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",cbody,cnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/latency")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char lp[512];
        int lk=config?snprintf(lp,sizeof(lp),"%s/game-latency.txt",config):-1;
        if(lk<=0||lk>=(int)sizeof(lp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int lm=latency_lookup(lp,romq);
        char lbody[80];
        int lnb=lm<0?snprintf(lbody,sizeof(lbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(lbody,sizeof(lbody),"{\"ok\":true,\"mode\":%d}\n",lm);
        if(lnb<0||lnb>=(int)sizeof(lbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",lbody,lnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/vsync")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char yp[512];
        int yk=config?snprintf(yp,sizeof(yp),"%s/game-vsync.txt",config):-1;
        if(yk<=0||yk>=(int)sizeof(yp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int ym=vsync_lookup(yp,romq);
        char ybody[80];
        int ynb=ym<0?snprintf(ybody,sizeof(ybody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(ybody,sizeof(ybody),"{\"ok\":true,\"mode\":%d}\n",ym);
        if(ynb<0||ynb>=(int)sizeof(ybody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",ybody,ynb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/audsync")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char up[512];
        int uk=config?snprintf(up,sizeof(up),"%s/game-audsync.txt",config):-1;
        if(uk<=0||uk>=(int)sizeof(up)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int um=audsync_lookup(up,romq);
        char ubody[80];
        int unb=um<0?snprintf(ubody,sizeof(ubody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(ubody,sizeof(ubody),"{\"ok\":true,\"mode\":%d}\n",um);
        if(unb<0||unb>=(int)sizeof(ubody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",ubody,unb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/bfi")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char bp[512];
        int bk=config?snprintf(bp,sizeof(bp),"%s/game-bfi.txt",config):-1;
        if(bk<=0||bk>=(int)sizeof(bp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int bm=bfi_lookup(bp,romq);
        char bbody[96];
        int bnb=bm<0?snprintf(bbody,sizeof(bbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(bbody,sizeof(bbody),"{\"ok\":true,\"mode\":%d}\n",bm);
        if(bnb<0||bnb>=(int)sizeof(bbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",bbody,bnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/rstep")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char sp[512];
        int sk=config?snprintf(sp,sizeof(sp),"%s/game-rstep.txt",config):-1;
        if(sk<=0||sk>=(int)sizeof(sp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int sm=rstep_lookup(sp,romq);
        char sbody[80];
        int snb=sm<0?snprintf(sbody,sizeof(sbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(sbody,sizeof(sbody),"{\"ok\":true,\"mode\":%d}\n",sm);
        if(snb<0||snb>=(int)sizeof(sbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",sbody,snb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/ffskip")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char kp[512];
        int kk=config?snprintf(kp,sizeof(kp),"%s/game-ffskip.txt",config):-1;
        if(kk<=0||kk>=(int)sizeof(kp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int km=ffskip_lookup(kp,romq);
        char kbody[80];
        int knb=km<0?snprintf(kbody,sizeof(kbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(kbody,sizeof(kbody),"{\"ok\":true,\"mode\":%d}\n",km);
        if(knb<0||knb>=(int)sizeof(kbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",kbody,knb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/hsync")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char hp[512];
        int hk=config?snprintf(hp,sizeof(hp),"%s/game-hsync.txt",config):-1;
        if(hk<=0||hk>=(int)sizeof(hp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int hm=hsync_lookup(hp,romq);
        char hbody[96];
        int hnb=hm<0?snprintf(hbody,sizeof(hbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(hbody,sizeof(hbody),"{\"ok\":true,\"mode\":%d}\n",hm);
        if(hnb<0||hnb>=(int)sizeof(hbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",hbody,hnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/arate")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char qp[512];
        int qk=config?snprintf(qp,sizeof(qp),"%s/game-arate.txt",config):-1;
        if(qk<=0||qk>=(int)sizeof(qp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int qm=arate_lookup(qp,romq);
        char qbody[80];
        int qnb=qm<0?snprintf(qbody,sizeof(qbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(qbody,sizeof(qbody),"{\"ok\":true,\"mode\":%d}\n",qm);
        if(qnb<0||qnb>=(int)sizeof(qbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",qbody,qnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/chain")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char np[512];
        int nk=config?snprintf(np,sizeof(np),"%s/game-chain.txt",config):-1;
        if(nk<=0||nk>=(int)sizeof(np)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int nm=chain_lookup(np,romq);
        char nbody[80];
        int nnb=nm<0?snprintf(nbody,sizeof(nbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(nbody,sizeof(nbody),"{\"ok\":true,\"mode\":%d}\n",nm);
        if(nnb<0||nnb>=(int)sizeof(nbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",nbody,nnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/sindex")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char ip[512];
        int ik=config?snprintf(ip,sizeof(ip),"%s/game-sindex.txt",config):-1;
        if(ik<=0||ik>=(int)sizeof(ip)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int im=sindex_lookup(ip,romq);
        char ibody[80];
        int inb=im<0?snprintf(ibody,sizeof(ibody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(ibody,sizeof(ibody),"{\"ok\":true,\"mode\":%d}\n",im);
        if(inb<0||inb>=(int)sizeof(ibody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",ibody,inb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/skew")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char wp[512];
        int wk=config?snprintf(wp,sizeof(wp),"%s/game-skew.txt",config):-1;
        if(wk<=0||wk>=(int)sizeof(wp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int wm=skew_lookup(wp,romq);
        char wbody[80];
        int wnb=wm<0?snprintf(wbody,sizeof(wbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(wbody,sizeof(wbody),"{\"ok\":true,\"mode\":%d}\n",wm);
        if(wnb<0||wnb>=(int)sizeof(wbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",wbody,wnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/sram")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char xp[512];
        int xk=config?snprintf(xp,sizeof(xp),"%s/game-sram.txt",config):-1;
        if(xk<=0||xk>=(int)sizeof(xp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int xm=sram_lookup(xp,romq);
        char xbody[80];
        int xnb=xm<0?snprintf(xbody,sizeof(xbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(xbody,sizeof(xbody),"{\"ok\":true,\"mode\":%d}\n",xm);
        if(xnb<0||xnb>=(int)sizeof(xbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",xbody,xnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/vswap")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char jp[512];
        int jk=config?snprintf(jp,sizeof(jp),"%s/game-vswap.txt",config):-1;
        if(jk<=0||jk>=(int)sizeof(jp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int jm=vswap_lookup(jp,romq);
        char jbody[80];
        int jnb=jm<0?snprintf(jbody,sizeof(jbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(jbody,sizeof(jbody),"{\"ok\":true,\"mode\":%d}\n",jm);
        if(jnb<0||jnb>=(int)sizeof(jbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",jbody,jnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/ipoll")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char lp[512];
        int lk=config?snprintf(lp,sizeof(lp),"%s/game-ipoll.txt",config):-1;
        if(lk<=0||lk>=(int)sizeof(lp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int lm=ipoll_lookup(lp,romq);
        char lbody[80];
        int lnb=lm<0?snprintf(lbody,sizeof(lbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(lbody,sizeof(lbody),"{\"ok\":true,\"mode\":%d}\n",lm);
        if(lnb<0||lnb>=(int)sizeof(lbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",lbody,lnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/rbuf")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char ep[512];
        int ek=config?snprintf(ep,sizeof(ep),"%s/game-rbuf.txt",config):-1;
        if(ek<=0||ek>=(int)sizeof(ep)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int em=rbuf_lookup(ep,romq);
        char ebody[80];
        int enb=em<0?snprintf(ebody,sizeof(ebody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(ebody,sizeof(ebody),"{\"ok\":true,\"mode\":%d}\n",em);
        if(enb<0||enb>=(int)sizeof(ebody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",ebody,enb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/resamp")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char tp[512];
        int tk=config?snprintf(tp,sizeof(tp),"%s/game-resamp.txt",config):-1;
        if(tk<=0||tk>=(int)sizeof(tp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int tm=resamp_lookup(tp,romq);
        char tbody[80];
        int tnb=tm<0?snprintf(tbody,sizeof(tbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(tbody,sizeof(tbody),"{\"ok\":true,\"mode\":%d}\n",tm);
        if(tnb<0||tnb>=(int)sizeof(tbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",tbody,tnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/mlat")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char cp[512];
        int ck=config?snprintf(cp,sizeof(cp),"%s/game-mlat.txt",config):-1;
        if(ck<=0||ck>=(int)sizeof(cp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int cm=mlat_lookup(cp,romq);
        char cbody[80];
        int cnb=cm<0?snprintf(cbody,sizeof(cbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(cbody,sizeof(cbody),"{\"ok\":true,\"mode\":%d}\n",cm);
        if(cnb<0||cnb>=(int)sizeof(cbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",cbody,cnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/tper")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char zp[512];
        int zk=config?snprintf(zp,sizeof(zp),"%s/game-tper.txt",config):-1;
        if(zk<=0||zk>=(int)sizeof(zp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int zm=tper_lookup(zp,romq);
        char zbody[80];
        int znb=zm<0?snprintf(zbody,sizeof(zbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(zbody,sizeof(zbody),"{\"ok\":true,\"mode\":%d}\n",zm);
        if(znb<0||znb>=(int)sizeof(zbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",zbody,znb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/rctl")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char dp[512];
        int dk=config?snprintf(dp,sizeof(dp),"%s/game-rctl.txt",config):-1;
        if(dk<=0||dk>=(int)sizeof(dp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int dm=rctl_lookup(dp,romq);
        char dbody[80];
        int dnb=dm<0?snprintf(dbody,sizeof(dbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(dbody,sizeof(dbody),"{\"ok\":true,\"mode\":%d}\n",dm);
        if(dnb<0||dnb>=(int)sizeof(dbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",dbody,dnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/fdauto")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char gp[512];
        int gk=config?snprintf(gp,sizeof(gp),"%s/game-fdauto.txt",config):-1;
        if(gk<=0||gk>=(int)sizeof(gp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int gm=fdauto_lookup(gp,romq);
        char gbody[80];
        int gnb=gm<0?snprintf(gbody,sizeof(gbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(gbody,sizeof(gbody),"{\"ok\":true,\"mode\":%d}\n",gm);
        if(gnb<0||gnb>=(int)sizeof(gbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",gbody,gnb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/tmode")){
        if(!romq[0]){ respond(fd,400,"text/plain","bad rom\n",8); return; }
        char kp[512];
        int kk=config?snprintf(kp,sizeof(kp),"%s/game-tmode.txt",config):-1;
        if(kk<=0||kk>=(int)sizeof(kp)){ respond(fd,500,"text/plain","no config\n",10); return; }
        int km=tmode_lookup(kp,romq);
        char kbody[80];
        int knb=km<0?snprintf(kbody,sizeof(kbody),"{\"ok\":true,\"mode\":null}\n")
                    :snprintf(kbody,sizeof(kbody),"{\"ok\":true,\"mode\":%d}\n",km);
        if(knb<0||knb>=(int)sizeof(kbody)){ respond(fd,500,"text/plain","oom\n",4); return; }
        respond(fd,200,"application/json",kbody,knb);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/zones")){
        int cur=zone_picked();
        int n=zone_count();
        char *js=malloc(8192);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,8192,"{\"ok\":true,\"current\":%d,\"rows\":[",cur);
        for(int i=0;i<n&&o<7400;i++){
            char eid[80], elb[80];
            json_esc(zone_id(i),eid,sizeof(eid));
            json_esc(zone_label(i),elb,sizeof(elb));
            int w=snprintf(js+o,(size_t)(8192-o),
                "%s{\"index\":%d,\"id\":\"%s\",\"label\":\"%s\",\"current\":%s}",
                i?",":"",i,eid,elb,i==cur?"true":"false");
            if(w<0||o+w>=8192) break;
            o+=w;
        }
        if(o<8000) o+=snprintf(js+o,(size_t)(8192-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/bios")){
        char rows[16][96];
        int trunc=0;
        int n=bios_report(bios_folder(),rows,16,&trunc);
        if(n<0){ respond(fd,400,"text/plain","bad bios dir\n",13); return; }
        char *js=malloc(4096);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,4096,"{\"ok\":true,\"truncated\":%s,\"rows\":[",trunc?"true":"false");
        for(int i=0;i<n&&o<3600;i++){
            char id[32], st[16], file[64];
            id[0]=st[0]=file[0]=0;
            const char *t1=strchr(rows[i],'\t');
            if(!t1) continue;
            size_t il=(size_t)(t1-rows[i]); if(il>=sizeof(id)) il=sizeof(id)-1;
            memcpy(id,rows[i],il); id[il]=0;
            const char *t2=strchr(t1+1,'\t');
            size_t sl=t2?(size_t)(t2-(t1+1)):strlen(t1+1);
            if(sl>=sizeof(st)) sl=sizeof(st)-1;
            memcpy(st,t1+1,sl); st[sl]=0;
            if(t2){
                size_t fl=strlen(t2+1); if(fl>=sizeof(file)) fl=sizeof(file)-1;
                memcpy(file,t2+1,fl); file[fl]=0;
            }
            char eid[64], est[32], efile[96];
            json_esc(id,eid,sizeof(eid));
            json_esc(st,est,sizeof(est));
            json_esc(file,efile,sizeof(efile));
            int w=t2?snprintf(js+o,(size_t)(4096-o),"%s{\"id\":\"%s\",\"status\":\"%s\",\"file\":\"%s\"}",
                              i?",":"",eid,est,efile)
                    :snprintf(js+o,(size_t)(4096-o),"%s{\"id\":\"%s\",\"status\":\"%s\"}",
                              i?",":"",eid,est);
            if(w<0||o+w>=4096) break;
            o+=w;
        }
        if(o<4000) o+=snprintf(js+o,(size_t)(4096-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/sidecar")){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[20][240];
        int trunc=0;
        int n=sidecar_scan(roots,nr,lines,20,&trunc);
        if(n<0){ respond(fd,400,"text/plain","bad roots\n",10); return; }
        char *js=malloc(8192);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,8192,"{\"ok\":true,\"truncated\":%s,\"paths\":[",trunc?"true":"false");
        for(int i=0;i<n&&o<7600;i++){
            char ep[320];
            json_esc(lines[i],ep,sizeof(ep));
            int w=snprintf(js+o,(size_t)(8192-o),"%s\"%s\"",i?",":"",ep);
            if(w<0||o+w>=8192) break;
            o+=w;
        }
        if(o<8000) o+=snprintf(js+o,(size_t)(8192-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/added")){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[20][240];
        int trunc=0;
        int n=added_scan(roots,nr,lines,20,&trunc);
        if(n<0){ respond(fd,400,"text/plain","bad roots\n",10); return; }
        char *js=malloc(8192);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,8192,"{\"ok\":true,\"truncated\":%s,\"rows\":[",trunc?"true":"false");
        int wrote=0;
        for(int i=0;i<n&&o<7600;i++){
            char *tab=strchr(lines[i],'\t');
            if(!tab||tab==lines[i]) continue;
            int digits=1;
            for(char *p=lines[i];p<tab;p++) if(*p<'0'||*p>'9') digits=0;
            if(!digits) continue;
            char num[32];
            size_t nl=(size_t)(tab-lines[i]);
            if(nl>=sizeof(num)) continue;
            memcpy(num,lines[i],nl); num[nl]=0;
            char ep[320];
            json_esc(tab+1,ep,sizeof(ep));
            int w=snprintf(js+o,(size_t)(8192-o),"%s{\"mtime\":%s,\"path\":\"%s\"}",wrote?",":"",num,ep);
            if(w<0||o+w>=8192) break;
            o+=w; wrote++;
        }
        if(o<8000) o+=snprintf(js+o,(size_t)(8192-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/overrides")){
        if(!config||strstr(config,"..")){ respond(fd,400,"text/plain","bad config\n",11); return; }
        char p[512];
        int pk=snprintf(p,sizeof(p),"%s/game-cores.txt",config);
        if(pk<=0||pk>=(int)sizeof(p)){ respond(fd,500,"text/plain","no config\n",10); return; }
        char lines[20][240];
        int trunc=0;
        int n=core_overrides(p,lines,20,&trunc);
        if(n<0){ respond(fd,400,"text/plain","bad config\n",11); return; }
        char *js=malloc(8192);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,8192,"{\"ok\":true,\"truncated\":%s,\"rows\":[",trunc?"true":"false");
        int wrote=0;
        for(int i=0;i<n&&o<7600;i++){
            char *tab=strchr(lines[i],'\t');
            if(!tab) continue;
            *tab=0;
            char ec[80], er[320];
            json_esc(lines[i],ec,sizeof(ec));
            json_esc(tab+1,er,sizeof(er));
            int w=snprintf(js+o,(size_t)(8192-o),"%s{\"core\":\"%s\",\"rom\":\"%s\"}",wrote?",":"",ec,er);
            if(w<0||o+w>=8192) break;
            o+=w; wrote++;
        }
        if(o<8000) o+=snprintf(js+o,(size_t)(8192-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/patches")){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[20][240];
        int trunc=0;
        int n=patch_scan(roots,nr,lines,20,&trunc);
        if(n<0){ respond(fd,400,"text/plain","bad roots\n",10); return; }
        char *js=malloc(8192);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,8192,"{\"ok\":true,\"truncated\":%s,\"rows\":[",trunc?"true":"false");
        int wrote=0;
        for(int i=0;i<n&&o<7600;i++){
            char *tab=strchr(lines[i],'\t');
            if(!tab) continue;
            *tab=0;
            char ek[16], ep[320];
            json_esc(lines[i],ek,sizeof(ek));
            json_esc(tab+1,ep,sizeof(ep));
            int w=snprintf(js+o,(size_t)(8192-o),"%s{\"kind\":\"%s\",\"path\":\"%s\"}",wrote?",":"",ek,ep);
            if(w<0||o+w>=8192) break;
            o+=w; wrote++;
        }
        if(o<8000) o+=snprintf(js+o,(size_t)(8192-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/cheats")){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[20][240];
        int trunc=0;
        int n=cheat_scan(roots,nr,lines,20,&trunc);
        if(n<0){ respond(fd,400,"text/plain","bad roots\n",10); return; }
        char *js=malloc(8192);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,8192,"{\"ok\":true,\"truncated\":%s,\"paths\":[",trunc?"true":"false");
        for(int i=0;i<n&&o<7600;i++){
            char ep[320];
            json_esc(lines[i],ep,sizeof(ep));
            int w=snprintf(js+o,(size_t)(8192-o),"%s\"%s\"",i?",":"",ep);
            if(w<0||o+w>=8192) break;
            o+=w;
        }
        if(o<8000) o+=snprintf(js+o,(size_t)(8192-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/tracks")){
        const char *slash=strrchr(rel,'/');
        char folder[240], leaf[80];
        if(!rel[0]||strstr(rel,"..")){ respond(fd,400,"text/plain","bad path\n",9); return; }
        if(slash){
            size_t fl=(size_t)(slash-rel);
            if(fl==0||fl>=sizeof(folder)){ respond(fd,400,"text/plain","bad path\n",9); return; }
            memcpy(folder,rel,fl); folder[fl]=0;
            size_t ll=strlen(slash+1);
            if(ll==0||ll>=sizeof(leaf)){ respond(fd,400,"text/plain","bad path\n",9); return; }
            memcpy(leaf,slash+1,ll+1);
        } else {
            folder[0]=0;
            size_t ll=strlen(rel);
            if(ll>=sizeof(leaf)){ respond(fd,400,"text/plain","bad path\n",9); return; }
            memcpy(leaf,rel,ll+1);
        }
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char full[512];
        if(browse_resolve(roots,nr,folder,leaf,full,sizeof(full))!=0){
            respond(fd,400,"text/plain","bad path\n",9); return;
        }
        char lines[16][96];
        int trunc=0;
        int n=playlist_tracks(full,lines,16,&trunc);
        if(n<0){ respond(fd,400,"text/plain","bad path\n",9); return; }
        char *js=malloc(4096);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,4096,"{\"ok\":true,\"truncated\":%s,\"rows\":[",trunc?"true":"false");
        int wrote=0;
        for(int i=0;i<n&&o<3600;i++){
            char *tab=strchr(lines[i],'\t');
            if(!tab||(lines[i][0]!='0'&&lines[i][0]!='1')||lines[i][1]!='\t') continue;
            char en[120];
            json_esc(tab+1,en,sizeof(en));
            int w=snprintf(js+o,(size_t)(4096-o),"%s{\"name\":\"%s\",\"present\":%s}",
                           wrote?",":"",en,lines[i][0]=='1'?"true":"false");
            if(w<0||o+w>=4096) break;
            o+=w; wrote++;
        }
        if(o<4000) o+=snprintf(js+o,(size_t)(4096-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/shots")){
        const char *dir=shots_folder();
        if(!dir){ respond(fd,400,"text/plain","bad dir\n",8); return; }
        char lines[20][240];
        int trunc=0;
        int n=shot_list(dir,lines,20,&trunc);
        if(n<0){ respond(fd,400,"text/plain","bad dir\n",8); return; }
        char *js=malloc(8192);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,8192,"{\"ok\":true,\"truncated\":%s,\"rows\":[",trunc?"true":"false");
        int wrote=0;
        for(int i=0;i<n&&o<7600;i++){
            char *tab=strchr(lines[i],'\t');
            if(!tab||tab==lines[i]) continue;
            int digits=1;
            for(char *p=lines[i];p<tab;p++) if(*p<'0'||*p>'9') digits=0;
            if(!digits) continue;
            char num[32];
            size_t nl=(size_t)(tab-lines[i]);
            if(nl>=sizeof(num)) continue;
            memcpy(num,lines[i],nl); num[nl]=0;
            char en[240];
            json_esc(tab+1,en,sizeof(en));
            int w=snprintf(js+o,(size_t)(8192-o),"%s{\"mtime\":%s,\"name\":\"%s\"}",wrote?",":"",num,en);
            if(w<0||o+w>=8192) break;
            o+=w; wrote++;
        }
        if(o<8000) o+=snprintf(js+o,(size_t)(8192-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/counts")){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[40][96];
        int trunc=0;
        int n=rom_counts(roots,nr,lines,40,&trunc);
        if(n<0){ respond(fd,400,"text/plain","bad roots\n",10); return; }
        char *js=malloc(4096);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,4096,"{\"ok\":true,\"truncated\":%s,\"rows\":[",trunc?"true":"false");
        int wrote=0;
        for(int i=0;i<n&&o<3600;i++){
            char *tab=strchr(lines[i],'\t');
            if(!tab||tab==lines[i]) continue;
            int digits=1;
            for(char *p=tab+1;*p;p++) if(*p<'0'||*p>'9') digits=0;
            if(!digits||!tab[1]) continue;
            *tab=0;
            char es[80];
            json_esc(lines[i],es,sizeof(es));
            int w=snprintf(js+o,(size_t)(4096-o),"%s{\"system\":\"%s\",\"count\":%s}",wrote?",":"",es,tab+1);
            if(w<0||o+w>=4096) break;
            o+=w; wrote++;
        }
        if(o<4000) o+=snprintf(js+o,(size_t)(4096-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/saves")){
        SaveSlot slots[16];
        int n=saves_for_stem(saves_dir(),stem,slots,16);
        if(n<0){ respond(fd,400,"text/plain","bad stem\n",9); return; }
        char *js=malloc(4096);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        char esc[120]; json_esc(stem,esc,sizeof(esc));
        int o=snprintf(js,4096,"{\"ok\":true,\"stem\":\"%s\",\"slots\":[",esc);
        for(int i=0;i<n&&o<3800;i++){
            int w=snprintf(js+o,(size_t)(4096-o),"%s{\"slot\":%d,\"bytes\":%lld,\"png\":%s}",
                           i?",":"",slots[i].slot,slots[i].bytes,slots[i].png?"true":"false");
            if(w<0||o+w>=4096) break;
            o+=w;
        }
        if(o<4000) o+=snprintf(js+o,(size_t)(4096-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/dupes")){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[20][240];
        int trunc=0;
        int n=dupe_scan(roots,nr,lines,20,&trunc);
        if(n<0){ respond(fd,500,"text/plain","scan failed\n",12); return; }
        char *js=malloc(8192);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,8192,"{\"ok\":true,\"truncated\":%s,\"rows\":[",trunc?"true":"false");
        int wrote=0;
        for(int i=0;i<n&&o<7600;i++){
            char *tab=strchr(lines[i],'\t');
            if(!tab) continue;
            *tab=0;
            char ek[80], ep[240];
            json_esc(lines[i],ek,sizeof(ek));
            json_esc(tab+1,ep,sizeof(ep));
            int w=snprintf(js+o,(size_t)(8192-o),"%s{\"key\":\"%s\",\"path\":\"%s\"}",wrote?",":"",ek,ep);
            if(w<0||o+w>=8192) break;
            o+=w; wrote++;
        }
        if(o<8000) o+=snprintf(js+o,(size_t)(8192-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/missing")){
        const char *roots[4];
        int nr=browse_roots(roots,4);
        char lines[20][240];
        int trunc=0;
        int n=playlist_scan(roots,nr,lines,20,&trunc);
        if(n<0){ respond(fd,500,"text/plain","scan failed\n",12); return; }
        char *js=malloc(8192);
        if(!js){ respond(fd,500,"text/plain","oom\n",4); return; }
        int o=snprintf(js,8192,"{\"ok\":true,\"truncated\":%s,\"rows\":[",trunc?"true":"false");
        int wrote=0;
        for(int i=0;i<n&&o<7600;i++){
            char *tab=strchr(lines[i],'\t');
            if(!tab) continue;
            *tab=0;
            char ep[240], em[80];
            json_esc(lines[i],ep,sizeof(ep));
            json_esc(tab+1,em,sizeof(em));
            int w=snprintf(js+o,(size_t)(8192-o),"%s{\"playlist\":\"%s\",\"missing\":\"%s\"}",wrote?",":"",ep,em);
            if(w<0||o+w>=8192) break;
            o+=w; wrote++;
        }
        if(o<8000) o+=snprintf(js+o,(size_t)(8192-o),"]}");
        respond(fd,200,"application/json",js,o);
        free(js);
        return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/library")){
        char *body=NULL; int len=library_json(rel,filt,&body);
        if(len<0){ respond(fd,400,"text/plain","bad path\n",9); return; }
        respond(fd,200,"application/json",body,len);
        free(body); return;
    }
    if(!strcmp(method,"GET")&&!strcmp(target,"/api/status")){
        char st[4096]; int len=webdash_status(config,state,st,sizeof(st));
        if(len<0){ respond(fd,500,"text/plain","status failed\n",14); return; }
        respond(fd,200,"application/json",st,len); return;
    }
    if(!strcmp(method,"POST")&&!strncmp(target,"/api/task/",10)){
        const char *id=target+10;
        if(!task_allowed(id)){
            const char *e="that task is not available here\n";
            respond(fd,403,"text/plain",e,(long)strlen(e)); return;
        }
        char lines[8][TASK_LINE]; int nl=0;
        int rc=task_run(id,config,lines,8,&nl);
        char body[800]; int o=snprintf(body,sizeof(body),"{\"ok\":%s,\"lines\":[",rc==0?"true":"false");
        for(int i=0;i<nl&&o<(int)sizeof(body)-80;i++){
            char esc[120]; json_esc(lines[i],esc,sizeof(esc));
            o+=snprintf(body+o,sizeof(body)-(size_t)o,"%s\"%s\"",i?",":"",esc);
        }
        o+=snprintf(body+o,sizeof(body)-(size_t)o,"]}\n");
        respond(fd,200,"application/json",body,o); return;
    }
    respond(fd,404,"text/plain","not found\n",10);
}

int webdash_serve(const char *config,const char *state_path,int port,int seconds){
    signal(SIGPIPE,SIG_IGN);
    int s=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0);
    if(s<0) return 1;
    int one=1; setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&one,sizeof(one));
    struct sockaddr_in addr; memset(&addr,0,sizeof(addr));
    addr.sin_family=AF_INET; addr.sin_addr.s_addr=htonl(INADDR_ANY); addr.sin_port=htons((uint16_t)port);
    if(bind(s,(struct sockaddr*)&addr,sizeof(addr))!=0){ close(s); return 1; }
    if(listen(s,8)!=0){ close(s); return 1; }
    struct sockaddr_in sin; socklen_t sl=sizeof(sin);
    getsockname(s,(struct sockaddr*)&sin,&sl);
    FILE *pf=fopen(TS_WEB_PID,"w"); if(pf){ fprintf(pf,"%d\n",(int)getpid()); fclose(pf); }
    fprintf(stderr,"webdash: listening on 0.0.0.0:%d\n",ntohs(sin.sin_port));
    fflush(stderr);
    time_t start=time(NULL);
    while(1){
        if(seconds>0&&time(NULL)-start>=seconds) break;
        struct pollfd p={s,POLLIN,0};
        if(poll(&p,1,400)<=0) continue;
        int c=accept(s,NULL,NULL);
        if(c<0) continue;
        struct timeval tv={3,0};
        setsockopt(c,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));
        setsockopt(c,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv));
        handle(c,config,state_path);
        close(c);
    }
    close(s);
    remove(TS_WEB_PID);
    return 0;
}

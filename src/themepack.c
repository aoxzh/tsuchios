/* Theme packages: local zip import and a simple store list.
 *
 * A package is a zip with theme.txt at the root, or inside exactly one
 * top-level folder (the common "mytheme/theme.txt + bg.png" layout). It is
 * extracted into <themes>/<package-name>/ and the loader picks it up as a
 * normal folder theme. No network code here: the UI downloads the zip first.
 *
 * Uses the BusyBox/host unzip and cp applets, so it has no extra link
 * dependencies; tools/tests/test-themepack.sh exercises it on the host. */
#define _GNU_SOURCE
#include "tsuchi.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>


/* Directory name from the zip stem: no slashes, no leading dots, no control
 * bytes; spaces become '-'. UTF-8 letters are preserved. */
static void pack_name(const char *zip, char *out, int n){
    char tmp[256]; path_stem(zip,tmp,sizeof(tmp));
    int o=0;
    for(const unsigned char*p=(const unsigned char*)tmp; *p&&o<n-1; p++){
        if(*p=='/'||*p=='\\'||*p=='\''||*p=='"'||*p<0x20) continue;
        if(*p==' ') out[o++]='-'; else out[o++]=(char)*p;
    }
    out[o]=0;
    while(out[0]=='.') memmove(out,out+1,strlen(out+1)+1);
    if(!out[0]) snprintf(out,n,"theme-%ld",(long)getpid());
}

/* Refuse the obvious zip-slip names before extracting. */
static int zip_unsafe(const char *zip){
    char q[600]; shell_quote(zip,q,sizeof(q));
    char cmd[800];
    snprintf(cmd,sizeof(cmd),"unzip -l %s 2>/dev/null | grep -Eq '(^|[^[:alnum:]_])\\.\\./'",q);
    if(system(cmd)==0) return 1;
    snprintf(cmd,sizeof(cmd),"busybox unzip -l %s 2>/dev/null | grep -Eq '(^|[^[:alnum:]_])\\.\\./'",q);
    return system(cmd)==0;
}
int theme_import_zip(const char *zip,const char *themes_dir,char *out_name,int n){
    if(!file_readable(zip)||!themes_dir||!*themes_dir){ fprintf(stderr,"themepack: missing zip or themes dir\n"); return -1; }
    if(zip_unsafe(zip)){ fprintf(stderr,"themepack: refusing unsafe zip %s\n",zip); return -1; }
    char tmpl[700]; snprintf(tmpl,sizeof(tmpl),"%s/.import.XXXXXX",themes_dir);
    char *tmp=mkdtemp(tmpl); if(!tmp){ fprintf(stderr,"themepack: mkdtemp failed\n"); return -1; }
    {
        char qz[600],qd[700],cmd[1400]; shell_quote(zip,qz,sizeof(qz)); shell_quote(tmp,qd,sizeof(qd));
        snprintf(cmd,sizeof(cmd),
                 "unzip -oq %s -d %s 2>/dev/null || busybox unzip -oq %s -d %s 2>/dev/null",
                 qz,qd,qz,qd);
        if(system(cmd)!=0){
            fprintf(stderr,"themepack: unzip failed\n");
            snprintf(cmd,sizeof(cmd),"rm -rf %s",qd); if(system(cmd)){}
            return -1;
        }
        snprintf(cmd,sizeof(cmd),"find %s -type l 2>/dev/null | grep -q .",qd);
        if(system(cmd)==0){
            fprintf(stderr,"themepack: refusing package with symlinks\n");
            snprintf(cmd,sizeof(cmd),"rm -rf %s",qd); if(system(cmd)){}
            return -1;
        }
    }

    char src[800]=""; int src_is_dir=0;
    char root[800]; snprintf(root,sizeof(root),"%s/theme.txt",tmp);
    if(file_readable(root)){ snprintf(src,sizeof(src),"%s",tmp); }
    else {
        DIR*d=opendir(tmp); struct dirent*e; int found=0;
        if(d){
            while((e=readdir(d))){
                if(e->d_name[0]=='.')continue;
                char p[900]; snprintf(p,sizeof(p),"%s/%s/theme.txt",tmp,e->d_name);
                if(file_readable(p)){ found++; snprintf(src,sizeof(src),"%s/%s",tmp,e->d_name); }
            }
            closedir(d);
        }
        if(found!=1){ fprintf(stderr,"themepack: zip has no single theme.txt (%d)\n",found);
            char qt[800],c[900]; shell_quote(tmp,qt,sizeof(qt));
            snprintf(c,sizeof(c),"rm -rf %s",qt); if(system(c)){} return -1; }
        src_is_dir=1;
    }
    (void)src_is_dir;

    char name[128]; pack_name(zip,name,sizeof(name));
    char dest[800]; snprintf(dest,sizeof(dest),"%s/%s",themes_dir,name);
    char qs[900],qd[900],qt[800],cmd[1900];
    shell_quote(src,qs,sizeof(qs)); shell_quote(dest,qd,sizeof(qd)); shell_quote(tmp,qt,sizeof(qt));
    snprintf(cmd,sizeof(cmd),"rm -rf %s && mkdir -p %s && cp -a %s/. %s/ 2>/dev/null",qd,qd,qs,qd);
    int rc=system(cmd);
    char test[900]; snprintf(test,sizeof(test),"%s/theme.txt",dest);
    if(rc!=0 || !file_readable(test)){
        fprintf(stderr,"themepack: copy failed (rc=%d)\n",rc);
        snprintf(cmd,sizeof(cmd),"rm -rf %s %s",qt,qd); if(system(cmd)){}
        return -1;
    }
    snprintf(cmd,sizeof(cmd),"rm -rf %s",qt); if(system(cmd)){}
    snprintf(out_name,n,"%s",name);
    return 0;
}

int theme_store_load(const char *path, ThemeStoreEntry *out, int max){
    FILE*f=fopen(path,"r"); if(!f) return 0;
    char line[700]; int n=0;
    while(n<max && fgets(line,sizeof(line),f)){
        str_trim(line); if(!line[0]||line[0]=='#')continue;
        char *sep=strchr(line,'|'); if(!sep) sep=strchr(line,'\t');
        if(!sep)continue;
        *sep=0;
        char *name=line, *url=sep+1; str_trim(name); str_trim(url);
        if(!name[0]||!url[0])continue;
        if(strncmp(url,"http://",7)&&strncmp(url,"https://",8))continue;
        snprintf(out[n].name,sizeof(out[n].name),"%s",name);
        snprintf(out[n].url,sizeof(out[n].url),"%s",url);
        n++;
    }
    fclose(f);
    return n;
}

/* --------------------------- catalog JSON ------------------------------ */
static const char*cjk(const char*j,const char*key){
    char pat[80]; snprintf(pat,sizeof(pat),"\"%s\"",key);
    const char*p=strstr(j,pat); if(!p)return NULL;
    p+=strlen(pat); while(*p==' '||*p=='\t'||*p=='\r'||*p=='\n')p++;
    if(*p!=':') return NULL;
    p++;
    while(*p==' '||*p=='\t'||*p=='\r'||*p=='\n')p++;
    return p;
}
static int cjs(const char*p,char*out,int n){
    int o=0; if(!p||*p!='"')return 0; p++;
    while(*p&&*p!='"'&&o<n-1){
        if(*p=='\\'&&p[1]){
            p++;
            if(*p=='n')out[o++]='\n'; else if(*p=='r')out[o++]='\r';
            else if(*p=='t')out[o++]='\t'; else out[o++]=*p;
            p++;
        } else out[o++]=*p++;
    }
    out[o]=0; return o>0;
}
static const char*cobj_end(const char*start){
    if(!start||*start!='{')return NULL;
    int depth=0,in=0;
    for(const char*p=start;*p;p++){
        if(*p=='"'){
            int bs=0;
            for(const char*q=p;in&&q>start&&q[-1]=='\\';q--) bs++;
            if(!(in&&(bs&1))) in=!in;
            continue;
        }
        if(in)continue;
        if(*p=='{')depth++;
        else if(*p=='}'){ depth--; if(depth==0)return p; }
    }
    return NULL;
}
static void base_stem(const char*url,char*out,int n){
    path_stem(url,out,n);
    if(!out[0])snprintf(out,n,"theme");
}
int theme_catalog_parse(const char*json,ThemeCatalogEntry*out,int max){
    if(!json)return 0;
    const char*arr=cjk(json,"themes"); if(!arr)arr=cjk(json,"entries"); if(!arr)arr=cjk(json,"items");
    if(!arr)arr=strchr(json,'[');
    if(!arr)return 0;
    const char*p=strchr(arr,'['); if(!p)return 0; p++;
    int n=0;
    while(n<max&&(p=strchr(p,'{'))){
        const char*e=cobj_end(p); if(!e)break;
        size_t blen=(size_t)(e-p)+1; char*block=malloc(blen+1);
        if(block){
            memcpy(block,p,blen); block[blen]=0;
            ThemeCatalogEntry*c=&out[n];
            memset(c,0,sizeof(*c));
            cjs(cjk(block,"name"),c->name,sizeof(c->name));
            cjs(cjk(block,"author"),c->author,sizeof(c->author));
            cjs(cjk(block,"version"),c->version,sizeof(c->version));
            cjs(cjk(block,"url"),c->url,sizeof(c->url));
            cjs(cjk(block,"image"),c->image,sizeof(c->image));
            if(!cjs(cjk(block,"description"),c->desc,sizeof(c->desc)))cjs(cjk(block,"desc"),c->desc,sizeof(c->desc));
            if(c->url[0]&&( !strncmp(c->url,"http://",7)||!strncmp(c->url,"https://",8) )){
                if(!c->name[0])base_stem(c->url,c->name,sizeof(c->name));
                n++;
            }
            free(block);
        }
        p=e+1;
    }
    return n;
}
int theme_catalog_load(const char*cache,ThemeCatalogEntry*out,int max){
    FILE*f=fopen(cache,"r"); if(!f)return 0;
    fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET);
    if(n<=0||n>2*1024*1024){fclose(f);return 0;}
    char*j=malloc((size_t)n+1); if(!j){fclose(f);return 0;}
    size_t got=fread(j,1,(size_t)n,f); fclose(f); j[got]=0;
    int r=theme_catalog_parse(j,out,max); free(j); return r;
}
int theme_catalog_fetch(const char*url,const char*cache,char*msg,int n){
    if(!url||(strncmp(url,"http://",7)&&strncmp(url,"https://",8))){snprintf(msg,n,"%s","目录 URL 无效");return -1;}
    const char*curl=getenv("TSUCHI_CURL"); if(!curl||!*curl)curl="curl";
    char qurl[1000],tmp[800],qtmp[900],cmd[2600];
    shell_quote(url,qurl,sizeof(qurl));
    snprintf(tmp,sizeof(tmp),"%s.tmp",cache); shell_quote(tmp,qtmp,sizeof(qtmp));
    snprintf(cmd,sizeof(cmd),"%s -fsSL --max-time 25 -o %s %s 2>/dev/null || wget -q -O %s %s 2>/dev/null",
             curl,qtmp,qurl,qtmp,qurl);
    unlink(tmp);
    if(system(cmd)!=0||access(tmp,R_OK)!=0){unlink(tmp);snprintf(msg,n,"%s","下载主题目录失败");return -1;}
    if(rename(tmp,cache)!=0){unlink(tmp);snprintf(msg,n,"%s","写入主题目录缓存失败");return -1;}
    snprintf(msg,n,"%s","主题目录已更新"); return 0;
}


/* List entries that name a ROM which is no longer on the card.
 * history.txt, fav.txt, hidden.txt, and collections.txt keep paths after a
 * file is deleted. This reports those paths. It does not delete a ROM. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int path_ok(const char *path){
    return path&&path[0]=='/'&&!strstr(path,"..")&&!strchr(path,'\n')&&!strchr(path,'\r')&&!strchr(path,'\t');
}

static int gone(const char *path){
    return path_ok(path)&&access(path,F_OK)!=0;
}

static int push(char lines[][240], int max, int *n, int *trunc, const char *kind, const char *path){
    if(*n>=max){ if(trunc) *trunc=1; return 0; }
    int k=snprintf(lines[*n],240,"%s\t%s",kind,path);
    if(k<=0||k>=240){ if(trunc) *trunc=1; return 1; }
    (*n)++;
    return 1;
}

static void scan_lines(const char *file, const char *kind, int collections,
                       char lines[][240], int max, int *n, int *trunc){
    FILE *f=fopen(file,"r");
    if(!f) return;
    char line[600];
    while(fgets(line,sizeof(line),f)){
        line[strcspn(line,"\r\n")]=0;
        if(!line[0]||line[0]=='#') continue;
        if(collections&&line[0]=='[') continue;
        if(!gone(line)) continue;
        if(!push(lines,max,n,trunc,kind,line)) break;
    }
    fclose(f);
}

int stale_scan(const char *config, char lines[][240], int max, int *truncated){
    if(!config||!config[0]||!lines||max<=0||strstr(config,"..")) return -1;
    if(truncated) *truncated=0;
    int n=0, trunc=0;
    char file[512];
    const char *names[]={"history.txt","fav.txt","hidden.txt","collections.txt"};
    const char *kinds[]={"history","fav","hidden","collection"};
    for(int i=0;i<4;i++){
        int k=snprintf(file,sizeof(file),"%s/%s",config,names[i]);
        if(k<=0||k>=(int)sizeof(file)) return -1;
        scan_lines(file,kinds[i],i==3,lines,max,&n,&trunc);
        if(n>=max) break;
    }
    if(truncated) *truncated=trunc;
    return n;
}

static int rewrite_without(const char *file, const char *path, int collections){
    char tmp[540];
    int k=snprintf(tmp,sizeof(tmp),"%s.tmp",file);
    if(k<=0||k>=(int)sizeof(tmp)) return -1;
    FILE *in=fopen(file,"r");
    if(!in) return -1;
    FILE *out=fopen(tmp,"w");
    if(!out){ fclose(in); return -1; }
    char line[600];
    int removed=0;
    while(fgets(line,sizeof(line),in)){
        char keep[600];
        snprintf(keep,sizeof(keep),"%s",line);
        keep[strcspn(keep,"\r\n")]=0;
        if(!(collections&&keep[0]=='[')&&!strcmp(keep,path)){ removed=1; continue; }
        fputs(line,out);
    }
    fclose(in);
    if(fclose(out)!=0){ remove(tmp); return -1; }
    if(!removed){ remove(tmp); return 1; }
    if(rename(tmp,file)!=0){ remove(tmp); return -1; }
    return 0;
}

int stale_drop(const char *config, const char *kind, const char *path){
    if(!config||!config[0]||strstr(config,"..")||!path_ok(path)||!kind) return -1;
    const char *file=NULL;
    int collections=0;
    if(!strcmp(kind,"history")) file="history.txt";
    else if(!strcmp(kind,"fav")) file="fav.txt";
    else if(!strcmp(kind,"hidden")) file="hidden.txt";
    else if(!strcmp(kind,"collection")){ file="collections.txt"; collections=1; }
    else return -1;
    /* Only a path that is actually gone. A ROM that came back stays listed. */
    if(!gone(path)) return -1;
    char full[512];
    int k=snprintf(full,sizeof(full),"%s/%s",config,file);
    if(k<=0||k>=(int)sizeof(full)) return -1;
    return rewrite_without(full,path,collections);
}

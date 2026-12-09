/* game-cores.txt: "core<TAB>rom path", the per-game core the launcher writes.
 * A report only. A core must be a plain name. A path or file containing ".."
 * is rejected and never opened. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int core_ok(const char *s){
    if(!s||!s[0]||strstr(s,"..")) return 0;
    for(const unsigned char *p=(const unsigned char *)s;*p;p++){
        int ok=(*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')
            ||*p=='_'||*p=='-'||*p=='.'||*p=='+';
        if(!ok) return 0;
    }
    return 1;
}
static int path_ok(const char *s){
    return s&&s[0]&&!strstr(s,"..")&&!strchr(s,'\t')&&!strchr(s,'\n')&&!strchr(s,'\r');
}
static int put_line(char *dst, int cap, const char *core, const char *rom){
    size_t a=strlen(core), b=strlen(rom);
    if((int)(a+1+b)>=cap) return -1;
    memcpy(dst,core,a);
    dst[a]='\t';
    memcpy(dst+a+1,rom,b+1);
    return 0;
}
int core_overrides(const char *path, char lines[][240], int max, int *trunc){
    if(!path||!path[0]||strstr(path,"..")||!lines||max<1) return -1;
    if(trunc) *trunc=0;
    FILE *f=fopen(path,"r");
    if(!f) return 0;
    int n=0, cut=0;
    char raw[600];
    while(fgets(raw,sizeof(raw),f)){
        raw[strcspn(raw,"\r\n")]=0;
        if(!raw[0]) continue;
        char *tab=strchr(raw,'\t');
        if(!tab||tab==raw||!tab[1]) continue;
        *tab=0;
        if(!core_ok(raw)||!path_ok(tab+1)) continue;
        if(n>=max){ cut=1; continue; }
        if(put_line(lines[n],240,raw,tab+1)!=0){ cut=1; continue; }
        n++;
    }
    fclose(f);
    if(trunc) *trunc=cut;
    return n;
}

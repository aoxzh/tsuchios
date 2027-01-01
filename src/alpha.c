/* Letter buckets and the name-sort key.
 *
 * alpha_fold() is what the game list uses: labels in () and [] are dropped,
 * ASCII is case-folded, CJK becomes pinyin with no spaces. English aliases
 * (魂斗罗 -> Contra) stay out of this key so the visible title and the letter
 * group agree. alpha_search_keys() is the search index: the same fold, then
 * one alias prepended. Search used to live in data.c; it moved here so the
 * pinyin table is compiled once.
 */
#include "tsuchi.h"
#include "pinyin_tbl.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static void norm_ascii(const char *s, char *out, int cap){
    int o=0;
    for(const char *p=s; *p && o<cap-1; p++){
        char c=*p;
        if(c>='A'&&c<='Z') c=(char)(c+32);
        if((c>='a'&&c<='z')||(c>='0'&&c<='9')) out[o++]=c;
    }
    out[o]=0;
}
static const char *syllable_of(unsigned int cp){
    if(cp<0x4E00u||cp>0x9FFFu) return NULL;
    unsigned short s=py_syllable[cp-0x4E00u];
    if(!s||s>PY_SYL_COUNT) return NULL;
    return py_syllables[s-1];
}
static int utf8_char(const unsigned char **sp){
    const unsigned char *s=*sp; int c=*s++;
    if(c<0x80){ *sp=s; return c; }
    if((c&0xE0)==0xC0){ if(!*s){*sp=s;return '?';} c=((c&0x1F)<<6)|(*s++&0x3F); *sp=s; return c; }
    if((c&0xF0)==0xE0){ if(!s[0]||!s[1]){*sp=s;return '?';} c=((c&0x0F)<<12)|((s[0]&0x3F)<<6)|(s[1]&0x3F); s+=2; *sp=s; return c; }
    if((c&0xF8)==0xF0){ if(!s[0]||!s[1]||!s[2]){*sp=s;return '?';} c=((c&0x07)<<18)|((s[0]&0x3F)<<12)|((s[1]&0x3F)<<6)|(s[2]&0x3F); s+=3; *sp=s; return c; }
    *sp=s; return '?';
}
/* Strip hack labels [..] (..) and the 【】 brackets themselves. */
static void strip_labels(const char *s, char *out, int cap){
    int o=0;
    for(const char *p=s; *p && o<cap-1;){
        if(*p=='['){ const char *e=strchr(p,']'); p=e?e+1:p+1; continue; }
        if(*p=='('){ const char *e=strchr(p,')'); p=e?e+1:p+1; continue; }
        if((unsigned char)p[0]==0xE3&&(unsigned char)p[1]==0x80&&(unsigned char)p[2]==0x90){ p+=3; continue; }
        if((unsigned char)p[0]==0xE3&&(unsigned char)p[1]==0x80&&(unsigned char)p[2]==0x91){ p+=3; continue; }
        out[o++]=*p++;
    }
    out[o]=0;
}
static void fold_title(const char *title, char *full, int fcap, char *ini, int icap){
    char base[256];
    if(!title) title="";
    strip_labels(title, base, sizeof(base));
    if(!base[0]) snprintf(base, sizeof(base), "%s", title);
    int fo=0, io=0;
    const unsigned char *p=(const unsigned char *)base;
    while(*p){
        int cp=utf8_char(&p);
        const char *syl=syllable_of((unsigned)cp);
        if(syl){
            int l=(int)strlen(syl);
            if(fo+l<fcap){ memcpy(full+fo, syl, (size_t)l); fo+=l; }
            if(io<icap-1 && syl[0]) ini[io++]=syl[0];
        } else if(cp<128){
            char c=(char)tolower(cp);
            if((c>='a'&&c<='z')||(c>='0'&&c<='9')){
                if(fo<fcap-1) full[fo++]=c;
                if(io<icap-1) ini[io++]=c;
            }
        }
    }
    full[fo]=0; ini[io]=0;
    if(!ini[0] && fo>0 && icap>1) snprintf(ini, (size_t)icap, "%s", full);
}

void alpha_fold(const char *title, char *out, int cap){
    char junk[2];
    if(!out||cap<=0) return;
    out[0]=0;
    fold_title(title, out, cap, junk, (int)sizeof(junk));
}

char alpha_bucket(const char *title){
    char full[512];
    alpha_fold(title, full, (int)sizeof(full));
    unsigned char c=(unsigned char)full[0];
    if(c>='a'&&c<='z') return (char)(c-32);
    if(c>='A'&&c<='Z') return (char)c;
    return '#';
}

/* Letters A-Z first, then titles that fold to a digit, then everything
 * else. A plain strcmp would put "1942" before "Mario". */
static int fold_rank(const char *fold){
    unsigned char c=fold?(unsigned char)fold[0]:0;
    if(c>='a'&&c<='z') return c-'a';
    if(c>='A'&&c<='Z') return c-'A';
    if(c>='0'&&c<='9') return 26;
    return 27;
}
int alpha_cmp_folded(const char *fa, const char *fb){
    int ra=fold_rank(fa), rb=fold_rank(fb);
    if(ra!=rb) return ra<rb?-1:1;
    return strcmp(fa?fa:"", fb?fb:"");
}
int alpha_cmp(const char *a, const char *b){
    char fa[512], fb[512];
    alpha_fold(a, fa, (int)sizeof(fa));
    alpha_fold(b, fb, (int)sizeof(fb));
    return alpha_cmp_folded(fa, fb);
}

int alpha_find(int n, char letter, char (*bucket_at)(int index, void *ctx), void *ctx){
    if(n<=0||!bucket_at) return -1;
    char want=letter;
    if(want>='a'&&want<='z') want=(char)(want-'a'+'A');
    if(!((want>='A'&&want<='Z')||want=='#')) return -1;
    for(int i=0;i<n;i++) if(bucket_at(i, ctx)==want) return i;
    return -1;
}

int alpha_seek(int n, int pos, int dir, char (*bucket_at)(int index, void *ctx), void *ctx){
    if(n<=0||!bucket_at) return 0;
    if(pos<0) pos=0;
    if(pos>=n) pos=n-1;
    if(dir==0) return pos;
    int step=dir>0?1:-1;
    char cur=bucket_at(pos, ctx);
    int i=pos;
    for(int k=0;k<n;k++){
        i+=step;
        if(i>=n) i=0;
        if(i<0) i=n-1;
        if(bucket_at(i, ctx)!=cur){
            if(step<0){
                char b=bucket_at(i, ctx);
                for(;;){
                    int p=i-1;
                    if(p<0) break;
                    if(bucket_at(p, ctx)!=b) break;
                    i=p;
                }
            }
            return i;
        }
    }
    return pos;
}

void alpha_search_keys(const char *title, char *full, int fcap, char *ini, int icap){
    if(!full||fcap<=0||!ini||icap<=0) return;
    full[0]=0; ini[0]=0;
    if(!title) title="";
    fold_title(title, full, fcap, ini, icap);
    for(int k=0;k<PY_ALIAS_COUNT;k++){
        if(!py_aliases[k].zh||!strstr(title, py_aliases[k].zh)) continue;
        char en[48]; norm_ascii(py_aliases[k].en?py_aliases[k].en:"", en, (int)sizeof(en));
        if(en[0]){
            char merged[96];
            snprintf(merged, sizeof(merged), "%s%s", en, full);
            snprintf(full, (size_t)fcap, "%s", merged);
            char ai[24]={0}; int ao=0;
            for(const char *q=py_aliases[k].en; *q && ao<23;){
                while(*q && !isalnum((unsigned char)*q)) q++;
                if(!*q) break;
                ai[ao++]=(char)tolower((unsigned char)*q);
                while(*q && isalnum((unsigned char)*q)) q++;
            }
            ai[ao]=0;
            char merged2[48];
            snprintf(merged2, sizeof(merged2), "%s%s", ini, ai);
            snprintf(ini, (size_t)icap, "%s", merged2);
        }
        break;
    }
}

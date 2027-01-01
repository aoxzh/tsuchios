/* Correctness and speedup checks for the 0.5.7 hot-path work. */
#define _GNU_SOURCE
#include "tsuchi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static double now(void){
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static int cmp_fold_every_time(const void *x, const void *y){
    const char *const *a=x, *const *b=y;
    return alpha_cmp(*a, *b);
}
typedef struct { const char *title; char fold[160]; } Key;
static int cmp_prefold(const void *x, const void *y){
    const Key *a=x, *b=y;
    return alpha_cmp_folded(a->fold, b->fold);
}

int main(void){
    enum { N=2500 };
    char (*titles)[48]=calloc((size_t)N, 48);
    const char **naive=calloc((size_t)N, sizeof(char*));
    Key *keys=calloc((size_t)N, sizeof(Key));
    CHECK(titles && naive && keys);
    for(int i=0;i<N;i++){
        if(i%4==0) snprintf(titles[i], 48, "超级马里奥 %d", i);
        else snprintf(titles[i], 48, "Quest Title %04d (USA)", i);
        naive[i]=titles[i];
        keys[i].title=titles[i];
        alpha_fold(titles[i], keys[i].fold, 160);
    }
    double t0=now();
    qsort(naive, (size_t)N, sizeof(char*), cmp_fold_every_time);
    double t1=now();
    qsort(keys, (size_t)N, sizeof(Key), cmp_prefold);
    double t2=now();
    for(int i=0;i<N;i++) CHECK(!strcmp(naive[i], keys[i].title));
    double naive_ms=(t1-t0)*1000.0, fast_ms=(t2-t1)*1000.0;
    printf("sort naive_ms=%.2f prefold_ms=%.2f\n", naive_ms, fast_ms);
    CHECK(fast_ms < naive_ms);

    /* Playlist hide: linear vs hashed, same kept count. */
    enum { F=1200, R=400 };
    char files[F][32], refs[R][32];
    for(int i=0;i<F;i++) snprintf(files[i], 32, "Game%04d.bin", i);
    for(int i=0;i<R;i++) snprintf(refs[i], 32, "Game%04d.bin", i*2);
    int kept_lin=0, kept_hash=0;
    t0=now();
    for(int rep=0;rep<20;rep++){
        kept_lin=0;
        for(int i=0;i<F;i++){
            int hit=0;
            for(int k=0;k<R;k++) if(!strcasecmp(files[i], refs[k])){ hit=1; break; }
            if(!hit) kept_lin++;
        }
    }
    t1=now();
    int slots=1; while(slots<R*2) slots<<=1;
    for(int rep=0;rep<20;rep++){
        int *tab=malloc(sizeof(int)*(size_t)slots);
        for(int i=0;i<slots;i++) tab[i]=-1;
        for(int k=0;k<R;k++){
            unsigned h=2166136261u;
            for(const unsigned char *p=(const unsigned char*)refs[k]; *p; p++){
                unsigned char c=*p; if(c>='A'&&c<='Z') c=(unsigned char)(c+32);
                h=(h^c)*16777619u;
            }
            unsigned slot=h&(unsigned)(slots-1);
            while(tab[slot]>=0) slot=(slot+1)&(unsigned)(slots-1);
            tab[slot]=k;
        }
        kept_hash=0;
        for(int i=0;i<F;i++){
            unsigned h=2166136261u;
            for(const unsigned char *p=(const unsigned char*)files[i]; *p; p++){
                unsigned char c=*p; if(c>='A'&&c<='Z') c=(unsigned char)(c+32);
                h=(h^c)*16777619u;
            }
            unsigned slot=h&(unsigned)(slots-1); int hit=0, guard=0;
            while(tab[slot]>=0 && guard++<slots){
                if(!strcasecmp(files[i], refs[tab[slot]])){ hit=1; break; }
                slot=(slot+1)&(unsigned)(slots-1);
            }
            if(!hit) kept_hash++;
        }
        free(tab);
    }
    t2=now();
    CHECK(kept_lin==kept_hash);
    CHECK(kept_lin==F-R);
    printf("playlist linear_ms=%.2f hash_ms=%.2f kept=%d\n", (t1-t0)*1000.0, (t2-t1)*1000.0, kept_hash);
    CHECK((t2-t1) < (t1-t0));

    free(titles); free(naive); free(keys);
    if(failures){ fprintf(stderr, "%d checks failed\n", failures); return 1; }
    printf("perf ok\n");
    return 0;
}

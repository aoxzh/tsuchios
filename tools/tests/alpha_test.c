/* Host-side check for src/alpha.c. No display, device or qemu. */
#include "tsuchi.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if(!(cond)){ \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while(0)

static const char *g_titles;

static char bucket_at(int index, void *ctx){
    const char *const *titles=ctx;
    return alpha_bucket(titles[index]);
}
static int seek(const char **titles, int n, int pos, int dir){
    (void)g_titles;
    return alpha_seek(n, pos, dir, bucket_at, (void *)titles);
}

int main(void){
    CHECK(alpha_bucket("Mario") == 'M');
    CHECK(alpha_bucket("mario") == 'M');
    CHECK(alpha_bucket("1942") == '#');
    CHECK(alpha_bucket("") == '#');
    CHECK(alpha_bucket(NULL) == '#');
    CHECK(alpha_bucket("!!!") == '#');
    /* Region and dump tags are not part of the letter. */
    CHECK(alpha_bucket("Zelda (USA)") == 'Z');
    CHECK(alpha_bucket("[!] Metroid") == 'M');
    /* 马 里 奥 -> ma li ao. 超 -> chao, so the longer title is C. */
    CHECK(alpha_bucket("马里奥") == 'M');
    CHECK(alpha_bucket("超级马里奥") == 'C');

    char fold[64];
    alpha_fold("Mario (USA)", fold, (int)sizeof(fold));
    CHECK(!strcmp(fold, "mario"));
    alpha_fold("超级马里奥", fold, (int)sizeof(fold));
    CHECK(fold[0]=='c');

    /* Letters sort before numbers. Pinyin sits with the same Latin letter. */
    CHECK(alpha_cmp("Apple", "Banana") < 0);
    {
        char fa[64], fb[64];
        alpha_fold("Apple", fa, (int)sizeof(fa));
        alpha_fold("Banana", fb, (int)sizeof(fb));
        CHECK(alpha_cmp_folded(fa, fb) == alpha_cmp("Apple", "Banana"));
        alpha_fold("马里奥", fa, (int)sizeof(fa));
        alpha_fold("Metroid", fb, (int)sizeof(fb));
        CHECK(alpha_cmp_folded(fa, fb) == alpha_cmp("马里奥", "Metroid"));
    }
    CHECK(alpha_cmp("Zelda", "1942") < 0);
    CHECK(alpha_cmp("马里奥", "Metroid") < 0);
    CHECK(alpha_cmp("mario", "马里奥") > 0); /* maliao < mario */
    CHECK(alpha_cmp("Mario", "mario") == 0);
    CHECK(alpha_cmp("10", "2") < 0);

    /* Search index still prepends the English alias and keeps pinyin. */
    char full[96], ini[48];
    alpha_search_keys("魂斗罗", full, (int)sizeof(full), ini, (int)sizeof(ini));
    CHECK(!strncmp(full, "contra", 6));
    CHECK(strstr(ini, "c") != NULL);
    alpha_search_keys("马里奥", full, (int)sizeof(full), ini, (int)sizeof(ini));
    CHECK(!strncmp(full, "ma", 2));
    CHECK(full[0]=='m');

    const char *grouped[]={"1942", "Apple", "Axe", "Banana", "Zelda"};
    /* buckets: # A A B Z */
    CHECK(seek(grouped, 5, 1, 1) == 3);  /* Apple -> Banana */
    CHECK(seek(grouped, 5, 2, 1) == 3);  /* Axe (mid-group) -> Banana */
    CHECK(seek(grouped, 5, 3, -1) == 1); /* Banana -> start of A */
    CHECK(seek(grouped, 5, 2, -1) == 0); /* mid A, previous group is # */
    CHECK(seek(grouped, 5, 4, 1) == 0);  /* Z wraps to # */
    CHECK(seek(grouped, 5, 0, -1) == 4); /* # wraps to Z */
    CHECK(seek(grouped, 5, 1, 0) == 1);
    CHECK(alpha_find(5, 'B', bucket_at, (void *)grouped) == 3);
    CHECK(alpha_find(5, 'b', bucket_at, (void *)grouped) == 3);
    CHECK(alpha_find(5, 'A', bucket_at, (void *)grouped) == 1);
    CHECK(alpha_find(5, '#', bucket_at, (void *)grouped) == 0);
    CHECK(alpha_find(5, 'Z', bucket_at, (void *)grouped) == 4);
    CHECK(alpha_find(5, 'Q', bucket_at, (void *)grouped) == -1);
    CHECK(alpha_find(5, '1', bucket_at, (void *)grouped) == -1);
    CHECK(alpha_find(0, 'A', bucket_at, (void *)grouped) == -1);

    const char *only[]={"Metroid", "Mario"};
    CHECK(seek(only, 2, 0, 1) == 0);
    CHECK(seek(only, 2, 1, -1) == 1);

    CHECK(alpha_seek(0, 0, 1, bucket_at, NULL) == 0);
    CHECK(alpha_seek(3, 5, 1, bucket_at, (void *)grouped) == seek(grouped, 3, 2, 1));

    if(failures){
        fprintf(stderr, "%d checks failed\n", failures);
        return 1;
    }
    printf("alpha ok\n");
    return 0;
}

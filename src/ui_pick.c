/* Random / unplayed / least-played picker (SCR_PICK).
 * L/R changes the pool. X rerolls. A launches the highlighted game. */
#include "tsuchi.h"
#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int pk_mode, pk_gi, pk_tries;

static int fill_ids(App *a, int *ids, int max){
    int n=0;
    if(!a->games||a->ngames<=0) return 0;
    /* Prefer the current home list when it has games; otherwise the whole library. */
    if(a->list && a->nlist>0){
        for(int i=0;i<a->nlist && n<max;i++) ids[n++]=a->list[i];
        return n;
    }
    for(int i=0;i<a->ngames && n<max;i++) ids[n++]=i;
    return n;
}
static void reroll(App *a){
    int ids[MAX_GAMES];
    int n=fill_ids(a, ids, MAX_GAMES);
    unsigned seed=(unsigned)time(NULL) ^ (unsigned)getpid() ^ (unsigned)(++pk_tries)*2654435761u;
    pk_gi=-1;
    if(pick_choose(n, ids, a->hide, a->play_count, a->play_secs, pk_mode, seed, &pk_gi)!=0)
        pk_gi=-1;
}
void ui_pick_open(App *a){
    pk_mode=0;
    pk_tries=0;
    reroll(a);
    a->screen=SCR_PICK;
    a->dirty=1;
}
void ui_draw_pick(App *a){
    Pal p=ui_pal(a);
    Canvas *c=&a->canvas;
    const char *modes[3]={tr("全部"), tr("还没玩过"), tr("玩得最少")};
    ui_page_header(a, p, tr("随机挑选"), modes[pk_mode]);
    fill_round(c, 40, 160, 640, 360, 18, rgb(30,31,38));
    stroke_round(c, 40, 160, 640, 360, 18, p.text, 30);
    if(pk_gi<0 || !a->games || pk_gi>=a->ngames){
        draw_text_center(a, 360, 310, 20, p.text, tr("这一组里没有可挑选的游戏"));
    } else {
        Game *g=&a->games[pk_gi];
        Card *card=card_get(a, pk_gi);
        if(card && card->card){
            int x=360-card->w/2, y=190;
            blit_565_clip(c, x, y, card->w, card->h, card->card, card->w, card->h, 10);
            char tf[180];
            draw_text_center(a, 360, 430, 22, p.text, ui_fit_text(a, 22, ui_disp_title(g), 580, tf, sizeof(tf)));
            if(g->sys<(uint32_t)a->nsys)
                draw_text_center(a, 360, 466, 14, p.dim, a->systems[g->sys].name);
        } else {
            /* The placeholder sleeve already draws the title and system id. */
            draw_placeholder_card(a, c, 360-CARD_W/2, 168, g);
        }
    }
    static const char *hk[]={"A","X","L/R","B"};
    static const char *hl[]={"启动","再抽一次","换一组","返回"};
    ui_footer_hints(a, p, 664, hk, hl, 4);
}
void ui_pick_key(App *a, int key){
    if(key==K_B){ a->screen=SCR_INSTALLED; a->dirty=1; return; }
    if(key==K_L||key==K_LEFT){ pk_mode=(pk_mode+2)%3; reroll(a); }
    else if(key==K_R||key==K_RIGHT){ pk_mode=(pk_mode+1)%3; reroll(a); }
    else if(key==K_X) reroll(a);
    else if(key==K_A && pk_gi>=0){ ui_launch_game(a, pk_gi); return; }
    a->dirty=1;
}

/* Host test for input.c: buttons pressed during a game must not reach the
 * menu once the game is gone.
 *
 * Regression: A in the list starts the game from inside input_poll, the
 * launcher's event nodes stay open meanwhile, and on return input_poll went on
 * reading what the player had pressed in the game. The first A relaunched the
 * selected game, so quitting a game opened it again, over and over.
 *
 * A pipe stands in for /dev/input/eventN (reads return whole input_event
 * records, as evdev does). The fake "game" presses A twice and then returns
 * through input_after_game(), as run_inline does.
 *
 *   sh tools/tests/test-input-after-game.sh
 */
#include "../../src/input.c"

static int launches, game_presses_per_run = 2, wfd;

static void press(int code, int value){
    struct input_event e; memset(&e, 0, sizeof(e));
    e.type = EV_KEY; e.code = code; e.value = value;
    if(write(wfd, &e, sizeof(e)) != (ssize_t)sizeof(e)){ perror("write"); exit(2); }
    memset(&e, 0, sizeof(e)); e.type = EV_SYN;
    if(write(wfd, &e, sizeof(e)) != (ssize_t)sizeof(e)){ perror("write"); exit(2); }
}

static void fake_run_inline(App *a){
    launches++;
    if(launches > 5){ fprintf(stderr, "FAIL: relaunch loop (%d launches)\n", launches); exit(1); }
    for(int i = 0; i < game_presses_per_run; i++){ press(BTN_SOUTH, 1); press(BTN_SOUTH, 0); }
    input_after_game(a);
}

/* --- what input.c needs from the rest of the launcher -------------------- */
void ui_key(App *a, int key, int down){ if(key == K_A && down == 1) fake_run_inline(a); }
int ui_launch_query(App *a, const char *q){ (void)q; fake_run_inline(a); return 0; }
int ui_open_app(App *a, const char *q){ (void)a; (void)q; return 0; }
int ui_screenshot(App *a, const char *p){ (void)a; (void)p; return 0; }
void ui_state_write(App *a){ (void)a; }
void ui_power_menu(App *a){ (void)a; }
void ui_ssh_refresh(App *a){ (void)a; }
void ui_open_screen(App *a, int screen){ (void)a; (void)screen; }
void ui_letter_goto(App *a, const char *spec){ (void)a; (void)spec; }
void ui_history_clear(App *a){ (void)a; }
void ui_hidden_reload(App *a){ (void)a; }
void ui_set_motion(App *a, int on){ (void)a; (void)on; }
void ui_set_volume(App *a, int v){ (void)a; (void)v; }
void ui_set_theme(App *a, int n){ (void)a; (void)n; }
void ui_set_lang(App *a, int l){ (void)a; (void)l; }
void ui_set_sort(App *a, int n){ (void)a; (void)n; }
void ui_set_contrast(App *a, int on){ (void)a; (void)on; }
void text_scale_set(App *a, int pct){ (void)a; (void)pct; }
void sysconf_set(int key, int value){ (void)key; (void)value; }
int sysconf_save(const char *config){ (void)config; return 0; }
int bt_open(App *a){ (void)a; return 0; }
void settings_save(App *a){ (void)a; }
void disp_shutdown(App *a){ (void)a; }
int disp_init(App *a){ (void)a; return 0; }
int hw_logical_for(int pb){ return pb; }

static App app;

int main(void){
    int p[2];
    if(pipe(p)){ perror("pipe"); return 2; }
    fcntl(p[0], F_SETFL, O_NONBLOCK);
    wfd = p[1];
    fds[0] = p[0]; nfds = 1;

    /* the player presses A on a game in the list */
    press(BTN_SOUTH, 1); press(BTN_SOUTH, 0);
    for(int i = 0; i < 4; i++) input_poll(&app, 0);
    if(launches != 1){ fprintf(stderr, "FAIL: %d launches from one A press\n", launches); return 1; }
    if(app.pressed[BTN_SOUTH]){ fprintf(stderr, "FAIL: A still marked pressed\n"); return 1; }
    printf("  ok: in-game presses dropped after the game (1 launch)\n");

    /* the menu still answers the next real press */
    game_presses_per_run = 0;
    press(BTN_SOUTH, 1); press(BTN_SOUTH, 0);
    input_poll(&app, 0);
    if(launches != 2){ fprintf(stderr, "FAIL: the next A press was lost (%d launches)\n", launches); return 1; }
    printf("  ok: the next press after returning still works\n");
    return 0;
}

#define _GNU_SOURCE
/* UI sound effects, played in-process on one persistent PCM stream.
 *
 * No libasound: the kernel PCM ioctls are used directly (see <sound/asound.h>),
 * so the launcher links statically and drops onto any Linux with /dev/snd.
 * One stream, opened once, also means the speaker amplifier is not toggled
 * on every key press -- that was the source of the crackle when each press
 * used to spawn its own `aplay`.
 */
#include "tsuchi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <sound/asound.h>

#define SFX_MAX 8
#define SFX_GAIN 0.75f
#define SFX_PERIOD_US 10000
#define SFX_BUFFER_US 80000
#define SFX_RATE 44100
/* Older kernels (4.9 on the H700) only know the historic 0x13 ioctl; newer
 * uapi headers dropped it in favour of 0x50. Try the old one first. */
#ifndef SNDRV_PCM_IOCTL_WRITEI
#define SNDRV_PCM_IOCTL_WRITEI _IOW('A', 0x13, struct snd_xferi)
#endif
#ifndef SNDRV_PCM_IOCTL_WRITEI_FRAMES
#define SNDRV_PCM_IOCTL_WRITEI_FRAMES _IOW('A', 0x50, struct snd_xferi)
#endif

typedef struct {
    char name[24];
    int16_t *pcm;   /* interleaved stereo */
    int frames;
    int rate;
} Clip;

static Clip clips[SFX_MAX];
static int nclips;
static App *sapp;

static int pcm_fd = -1;
static unsigned int actual_rate = SFX_RATE;
static unsigned int actual_period = 441;
static unsigned long writei_cmd = 0;

static pthread_t worker_thread;
static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
static int want = -1;
static int quit_flag;
static int audio_ok;

static int16_t *mixbuf;
static int mixcap;

static int rd32(const unsigned char *p){
    return (int)(p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24));
}
static int rd16(const unsigned char *p){ return p[0] | (p[1] << 8); }

/* Parse a PCM WAV and return it as interleaved stereo s16. */
static int load_wav(const char *path, int16_t **out, int *frames, int *rate){
    FILE *f = fopen(path, "rb");
    if(!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if(n < 44){ fclose(f); return -1; }
    unsigned char *raw = malloc((size_t)n);
    if(!raw){ fclose(f); return -1; }
    if(fread(raw, 1, (size_t)n, f) != (size_t)n){ free(raw); fclose(f); return -1; }
    fclose(f);

    if(memcmp(raw, "RIFF", 4) || memcmp(raw + 8, "WAVE", 4)){ free(raw); return -1; }
    int ch = 0, br = 0, bits = 0, fmt = 0;
    const unsigned char *data = NULL;
    int dlen = 0;
    long off = 12;
    while(off + 8 <= n){
        const unsigned char *ck = raw + off;
        int sz = rd32(ck + 4);
        if(sz < 0) break;
        if(!memcmp(ck, "fmt ", 4) && sz >= 16){
            fmt = rd16(ck + 8); ch = rd16(ck + 10); br = rd32(ck + 12); bits = rd16(ck + 22);
        } else if(!memcmp(ck, "data", 4)){
            data = ck + 8;
            dlen = sz;
            if(off + 8 + sz > n) dlen = (int)(n - off - 8);
        }
        off += 8 + sz + (sz & 1);
    }
    if(!data || fmt != 1 || bits != 16 || ch < 1 || ch > 2 || dlen < 2){ free(raw); return -1; }

    int nf = dlen / (2 * ch);
    int16_t *samples = malloc((size_t)nf * 2 * sizeof(int16_t));
    if(!samples){ free(raw); return -1; }
    const unsigned char *p = data;
    for(int i = 0; i < nf; i++){
        int16_t l = (int16_t)rd16(p);
        int16_t r = (ch == 2) ? (int16_t)rd16(p + 2) : l;
        samples[i * 2] = l;
        samples[i * 2 + 1] = r;
        p += 2 * ch;
    }
    free(raw);
    *out = samples; *frames = nf; *rate = br > 0 ? br : SFX_RATE;
    return 0;
}

/* ---- raw kernel PCM ---------------------------------------------------- */
static void params_wildcard(struct snd_pcm_hw_params *p){
    memset(p, 0, sizeof(*p));
    for(int i = 0; i <= SNDRV_PCM_HW_PARAM_LAST_MASK - SNDRV_PCM_HW_PARAM_FIRST_MASK; i++)
        memset(&p->masks[i], 0xff, sizeof(p->masks[i]));
    for(int i = 0; i <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL; i++){
        p->intervals[i].min = 0;
        p->intervals[i].max = ~0u;
        p->intervals[i].openmin = 0;
        p->intervals[i].openmax = 0;
        p->intervals[i].integer = 0;
        p->intervals[i].empty = 0;
    }
}
static void params_set_mask(struct snd_pcm_hw_params *p, int param, unsigned int bit){
    struct snd_mask *m = &p->masks[param - SNDRV_PCM_HW_PARAM_FIRST_MASK];
    memset(m, 0, sizeof(*m));
    m->bits[bit / 32] = 1u << (bit % 32);
}
static void params_set_int(struct snd_pcm_hw_params *p, int param, unsigned int v){
    struct snd_interval *iv = &p->intervals[param - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];
    iv->min = iv->max = v;
    iv->openmin = iv->openmax = 0;
    iv->integer = 1;
    iv->empty = 0;
}
static unsigned int params_get_int(struct snd_pcm_hw_params *p, int param){
    struct snd_interval *iv = &p->intervals[param - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];
    return iv->min;
}

static int pcm_open_raw(void){
    const char *devs[] = { "/dev/snd/pcmC0D0p", "/dev/snd/pcmC0D0p", NULL };
    for(int i = 0; devs[i]; i++){
        /* Non-blocking open: opening a busy PCM blocks in the kernel until
         * the current owner closes it. A launcher that was killed while it
         * held the stream can leave the vendor ALSA substream stuck in SETUP
         * with a dead owner_pid, and then the next launcher hangs forever in
         * snd_pcm_open before it ever draws. Fail with -EBUSY instead, go
         * silent, and let the UI come up. */
        pcm_fd = open(devs[i], O_RDWR | O_NONBLOCK);
        if(pcm_fd >= 0){
            int fl = fcntl(pcm_fd, F_GETFL);
            if(fl >= 0) fcntl(pcm_fd, F_SETFL, fl & ~O_NONBLOCK);
            break;
        }
    }
    if(pcm_fd < 0){
        fprintf(stderr, "sfx: audio busy (%s); continuing without sound\n", strerror(errno));
        return -1;
    }

    int ver = 0;
    if(ioctl(pcm_fd, SNDRV_PCM_IOCTL_PVERSION, &ver) < 0){ close(pcm_fd); pcm_fd = -1; return -1; }

    struct snd_pcm_hw_params p;
    params_wildcard(&p);
    params_set_mask(&p, SNDRV_PCM_HW_PARAM_ACCESS, SNDRV_PCM_ACCESS_RW_INTERLEAVED);
    params_set_mask(&p, SNDRV_PCM_HW_PARAM_FORMAT, SNDRV_PCM_FORMAT_S16_LE);
    params_set_int(&p, SNDRV_PCM_HW_PARAM_CHANNELS, 2);
    params_set_int(&p, SNDRV_PCM_HW_PARAM_RATE, SFX_RATE);
    params_set_int(&p, SNDRV_PCM_HW_PARAM_PERIOD_TIME, SFX_PERIOD_US);
    params_set_int(&p, SNDRV_PCM_HW_PARAM_BUFFER_TIME, SFX_BUFFER_US);

    if(ioctl(pcm_fd, SNDRV_PCM_IOCTL_HW_PARAMS, &p) < 0){
        /* Retry without explicit timing: let the driver pick. */
        params_wildcard(&p);
        params_set_mask(&p, SNDRV_PCM_HW_PARAM_ACCESS, SNDRV_PCM_ACCESS_RW_INTERLEAVED);
        params_set_mask(&p, SNDRV_PCM_HW_PARAM_FORMAT, SNDRV_PCM_FORMAT_S16_LE);
        params_set_int(&p, SNDRV_PCM_HW_PARAM_CHANNELS, 2);
        params_set_int(&p, SNDRV_PCM_HW_PARAM_RATE, SFX_RATE);
        if(ioctl(pcm_fd, SNDRV_PCM_IOCTL_HW_PARAMS, &p) < 0){
            close(pcm_fd); pcm_fd = -1; return -1;
        }
    }
    actual_rate = params_get_int(&p, SNDRV_PCM_HW_PARAM_RATE);
    actual_period = params_get_int(&p, SNDRV_PCM_HW_PARAM_PERIOD_SIZE);
    if(actual_rate == 0) actual_rate = SFX_RATE;
    return 0;
}

static int pcm_write_all(const int16_t *buf, int frames){
    int left = frames;
    const int16_t *p = buf;
    while(left > 0){
        struct snd_xferi x;
        memset(&x, 0, sizeof(x));
        x.buf = (void*)p;
        x.frames = (snd_pcm_uframes_t)left;
        unsigned long cmd = writei_cmd ? writei_cmd : (unsigned long)SNDRV_PCM_IOCTL_WRITEI;
        if(ioctl(pcm_fd, cmd, &x) < 0){
            if(!writei_cmd && (errno == ENOTTY || errno == EINVAL)){
                writei_cmd = SNDRV_PCM_IOCTL_WRITEI_FRAMES;
                continue;
            }
            if(errno == EPIPE){
                ioctl(pcm_fd, SNDRV_PCM_IOCTL_PREPARE, 0);
                continue;
            }
            if(errno == EAGAIN){ usleep(1000); continue; }
            return -1;
        }
        writei_cmd = cmd;
        int done = (int)x.result;
        if(done <= 0) return -1;
        p += done * 2;
        left -= done;
    }
    return 0;
}

static void mixer_route(int volume){
    /* Optional: only when the image ships amixer. Software gain already
     * applies the app volume, so a missing mixer tool is not fatal. */
    char cmd[512];
    snprintf(cmd, sizeof(cmd),
        "if command -v amixer >/dev/null 2>&1; then "
        "amixer -c 0 sset 'LINEOUT' on >/dev/null 2>&1; "
        "amixer -c 0 sset 'SPK' on >/dev/null 2>&1; "
        "amixer -c 0 sset 'OutputL Mixer DACL' on >/dev/null 2>&1; "
        "amixer -c 0 sset 'OutputR Mixer DACR' on >/dev/null 2>&1; "
        "amixer -c 0 sset 'digital volume' %d%% >/dev/null 2>&1; fi",
        volume < 0 ? 0 : (volume > 100 ? 100 : volume));
    if(system(cmd)){}
}

static void play_clip(int idx){
    if(pcm_fd < 0 || idx < 0 || idx >= nclips) return;
    Clip *c = &clips[idx];
    int vol = sapp ? sapp->set.volume : 70;
    if(vol < 0) vol = 0;
    if(vol > 100) vol = 100;
    if(vol == 0) return;
    float g = SFX_GAIN * (float)vol / 100.0f;

    int n = c->frames;
    if(n > mixcap){
        free(mixbuf);
        mixbuf = malloc((size_t)n * 2 * sizeof(int16_t));
        mixcap = mixbuf ? n : 0;
        if(!mixbuf) return;
    }
    for(int k = 0; k < n * 2; k++){
        int v = (int)(c->pcm[k] * g);
        if(v > 32767) v = 32767;
        if(v < -32768) v = -32768;
        mixbuf[k] = (int16_t)v;
    }

    ioctl(pcm_fd, SNDRV_PCM_IOCTL_DROP, 0);
    if(ioctl(pcm_fd, SNDRV_PCM_IOCTL_PREPARE, 0) < 0) return;
    if(pcm_write_all(mixbuf, n)) return;
    ioctl(pcm_fd, SNDRV_PCM_IOCTL_DRAIN, 0);
}

static void *worker_main(void *arg){
    (void)arg;
    for(;;){
        pthread_mutex_lock(&mtx);
        while(!quit_flag && want < 0) pthread_cond_wait(&cond, &mtx);
        if(quit_flag){ pthread_mutex_unlock(&mtx); break; }
        int idx = want;
        want = -1;
        pthread_mutex_unlock(&mtx);
        play_clip(idx);
    }
    return NULL;
}

/* Theme sound packs live under <assets>/sfx/<name>/; "" is the flat default
 * pack the launcher always had. A missing pack falls back to it. */
static const char *sfx_dir_default(App*a){
    static char p[600]; snprintf(p,sizeof(p),"%s/sfx",a->assets); return p;
}
static const char *sfx_dir(App*a){
    static char p[600];
    const Theme*t=theme(a);
    if(t&&t->sound[0]){
        snprintf(p,sizeof(p),"%s/sfx/%s",a->assets,t->sound);
        if(access(p,R_OK)==0) return p;
        fprintf(stderr,"sfx: theme sound pack %s missing, using the default\n",t->sound);
    }
    return sfx_dir_default(a);
}
static void clips_free(void){
    for(int i=0;i<nclips;i++){ free(clips[i].pcm); clips[i].pcm=NULL; }
    nclips=0;
}
int sfx_init(App *a){
    if(audio_ok) return 0;
    sapp = a;
    static const char *names[] = { "nav", "confirm", "back", "error" };
    char path[600];
    const char *dir = sfx_dir(a);
    for(int i = 0; i < (int)(sizeof(names) / sizeof(names[0])) && nclips < SFX_MAX; i++){
        snprintf(path, sizeof(path), "%s/%s.wav", dir, names[i]);
        int16_t *pcm_data = NULL; int frames = 0, rate = 0;
        if(load_wav(path, &pcm_data, &frames, &rate)) continue;
        Clip *c = &clips[nclips++];
        snprintf(c->name, sizeof(c->name), "%s", names[i]);
        c->pcm = pcm_data; c->frames = frames; c->rate = rate;
    }
    if(nclips == 0 && strcmp(dir, sfx_dir_default(a))){
        fprintf(stderr, "sfx: no wav files in %s, using the default pack\n", dir);
        dir = sfx_dir_default(a);
        for(int i = 0; i < (int)(sizeof(names) / sizeof(names[0])) && nclips < SFX_MAX; i++){
            snprintf(path, sizeof(path), "%s/%s.wav", dir, names[i]);
            int16_t *pcm_data = NULL; int frames = 0, rate = 0;
            if(load_wav(path, &pcm_data, &frames, &rate)) continue;
            Clip *c = &clips[nclips++];
            snprintf(c->name, sizeof(c->name), "%s", names[i]);
            c->pcm = pcm_data; c->frames = frames; c->rate = rate;
        }
    }
    if(nclips == 0){ fprintf(stderr, "sfx: no wav files in %s\n", dir); return -1; }
    fprintf(stderr, "sfx: %d clips from %s\n", nclips, dir);

    mixer_route(a->set.volume);
    if(pcm_open_raw()){
        fprintf(stderr, "sfx: no playback device\n");
        return -1;
    }
    if(pthread_create(&worker_thread, NULL, worker_main, NULL) != 0){
        fprintf(stderr, "sfx: cannot start thread\n");
        return -1;
    }
    audio_ok = 1;
    fprintf(stderr, "sfx: %d clips, %u Hz, period %u frames (raw pcm)\n", nclips, actual_rate, actual_period);
    return 0;
}

void sfx_play(App *a, const char *name){
    if(!ui_sound_on(sysconf_get(SC_UI_SOUND))) return;
    if(!audio_ok && sfx_init(a)) return;
    int idx = -1;
    for(int i = 0; i < nclips; i++) if(!strcmp(clips[i].name, name)){ idx = i; break; }
    if(idx < 0) return;
    pthread_mutex_lock(&mtx);
    want = idx;
    pthread_cond_signal(&cond);
    pthread_mutex_unlock(&mtx);
}

void sfx_shutdown(App *a){
    (void)a;
    if(!audio_ok) return;
    pthread_mutex_lock(&mtx);
    quit_flag = 1;
    pthread_cond_signal(&cond);
    pthread_mutex_unlock(&mtx);
    pthread_join(worker_thread, NULL);
    if(pcm_fd >= 0){ ioctl(pcm_fd, SNDRV_PCM_IOCTL_DROP, 0); close(pcm_fd); pcm_fd = -1; }
    audio_ok = 0;
}
/* Theme changed: drop the old pack. If audio is already open, reopen it now;
 * otherwise the next sfx_play loads the new pack. */
void sfx_reload(App *a){
    clips_free();
    if(!audio_ok) return;
    sfx_shutdown(a);
    sfx_init(a);
}

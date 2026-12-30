#include "game/audio.h"
#include "utils/logger.h"

#include <psp2/audioout.h>
#include <psp2/kernel/threadmgr.h>
#include <vorbis/vorbisfile.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RATE       44100
#define GRAIN      1024
#define SFX_COUNT  47
#define BGM_FIRST  900
#define BGM_COUNT  3
#define VOICES     8
#define VOLUME_Q8  205 // 0.8, the volume the Java code uses

typedef struct { int16_t *pcm; int frames; int channels; volatile bool ready; } Sfx;
typedef struct { const Sfx *sfx; int pos; } Voice;

static Sfx sfx[SFX_COUNT];
static Voice voices[VOICES];
static int next_voice;
static SceUID lock = -1;

// Written by the game thread under `lock`, consumed by the audio thread.
static int bgm_request = -1;
static bool bgm_loop, bgm_stop;

static void load_sfx(int id) {
    char path[128];
    snprintf(path, sizeof(path), DATA_PATH "res/raw/s%03d.ogg", id);

    OggVorbis_File vf;
    if (ov_fopen(path, &vf) < 0) {
        if (id != 1) // the game ships no s001
            l_error("audio: can't open %s", path);
        return;
    }

    int channels = ov_info(&vf, -1)->channels;
    ogg_int64_t frames = ov_pcm_total(&vf, -1);
    int size = (int)frames * channels * 2;
    int16_t *pcm = (frames > 0 && channels <= 2) ? malloc(size) : NULL;
    if (pcm) {
        int done = 0, section;
        while (done < size) {
            long n = ov_read(&vf, (char *)pcm + done, size - done, 0, 2, 1, &section);
            if (n == OV_HOLE) continue;
            if (n <= 0) break;
            done += n;
        }
        sfx[id].pcm = pcm;
        sfx[id].channels = channels;
        sfx[id].frames = done / (channels * 2);
        __sync_synchronize();
        sfx[id].ready = true;
    }
    ov_clear(&vf);
}

static int loader_thread(SceSize args, void *argp) {
    for (int i = 0; i < SFX_COUNT; i++)
        load_sfx(i);
    l_info("audio: effects loaded");
    return sceKernelExitDeleteThread(0);
}

static int audio_thread(SceSize args, void *argp) {
    static int16_t out[2][GRAIN * 2];
    static int16_t music[GRAIN * 2];
    static int32_t mix[GRAIN * 2];
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, GRAIN, RATE, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) {
        l_error("audio: can't open port: 0x%08x", port);
        return sceKernelExitDeleteThread(0);
    }

    OggVorbis_File vf;
    bool playing = false, loop = false;
    int buf = 0;

    while (1) {
        sceKernelLockMutex(lock, 1, NULL);
        int request = bgm_request;
        bool stop = bgm_stop, request_loop = bgm_loop;
        bgm_request = -1;
        bgm_stop = false;
        memset(mix, 0, sizeof(mix));
        for (int v = 0; v < VOICES; v++) {
            const Sfx *s = voices[v].sfx;
            if (!s) continue;
            for (int i = 0; i < GRAIN && voices[v].pos < s->frames; i++, voices[v].pos++) {
                const int16_t *f = s->pcm + voices[v].pos * s->channels;
                mix[i * 2]     += f[0];
                mix[i * 2 + 1] += f[s->channels - 1];
            }
            if (voices[v].pos >= s->frames) voices[v].sfx = NULL;
        }
        sceKernelUnlockMutex(lock, 1);

        if (playing && (stop || request >= 0)) {
            ov_clear(&vf);
            playing = false;
        }
        if (request >= 0) {
            char path[128];
            snprintf(path, sizeof(path), DATA_PATH "res/raw/bgm%d.ogg", request);
            if (ov_fopen(path, &vf) == 0) {
                if (ov_info(&vf, -1)->channels == 2) {
                    playing = true;
                    loop = request_loop;
                } else {
                    l_error("audio: %s is not stereo", path);
                    ov_clear(&vf);
                }
            } else {
                l_error("audio: can't open %s", path);
            }
        }

        if (playing) {
            int done = 0, section, rewinds = 0;
            while (done < (int)sizeof(music)) {
                long n = ov_read(&vf, (char *)music + done, sizeof(music) - done, 0, 2, 1, &section);
                if (n > 0) { done += n; rewinds = 0; continue; }
                if (n == OV_HOLE) continue;
                if (n == 0 && loop && rewinds++ == 0 && ov_pcm_seek(&vf, 0) == 0) continue;
                ov_clear(&vf);
                playing = false;
                break;
            }
            for (int i = 0; i < done / 2; i++)
                mix[i] += music[i];
        }

        for (int i = 0; i < GRAIN * 2; i++) {
            int32_t s = (mix[i] * VOLUME_Q8) >> 8;
            out[buf][i] = s > 32767 ? 32767 : s < -32768 ? -32768 : s;
        }
        sceAudioOutOutput(port, out[buf]); // blocks until the previous buffer is queued
        buf ^= 1;
    }
}

void audio_init(void) {
    lock = sceKernelCreateMutex("audio_lock", 0, 0, NULL);
    SceUID t = sceKernelCreateThread("audio_mixer", audio_thread, 0x40, 256 * 1024, 0, 0, NULL);
    if (t >= 0) sceKernelStartThread(t, 0, NULL);
    t = sceKernelCreateThread("audio_loader", loader_thread, 0x10000100 + 20, 256 * 1024, 0, 0, NULL);
    if (t >= 0) sceKernelStartThread(t, 0, NULL);
}

void audio_play(int id, int loop) {
    if (lock < 0) return;
    if (id >= BGM_FIRST && id < BGM_FIRST + BGM_COUNT) {
        sceKernelLockMutex(lock, 1, NULL);
        bgm_request = id - BGM_FIRST;
        bgm_loop = loop;
        sceKernelUnlockMutex(lock, 1);
    } else if (id >= 0 && id < SFX_COUNT && sfx[id].ready) {
        sceKernelLockMutex(lock, 1, NULL);
        int v = next_voice;
        for (int i = 0; i < VOICES; i++)
            if (!voices[i].sfx) { v = i; break; }
        if (v == next_voice) next_voice = (next_voice + 1) % VOICES;
        voices[v].sfx = &sfx[id];
        voices[v].pos = 0;
        sceKernelUnlockMutex(lock, 1);
    }
}

void audio_stop_bgm(void) {
    if (lock < 0) return;
    sceKernelLockMutex(lock, 1, NULL);
    bgm_request = -1;
    bgm_stop = true;
    sceKernelUnlockMutex(lock, 1);
}

void audio_stop_all(void) {
    if (lock < 0) return;
    sceKernelLockMutex(lock, 1, NULL);
    bgm_request = -1;
    bgm_stop = true;
    memset(voices, 0, sizeof(voices));
    sceKernelUnlockMutex(lock, 1);
}

/* A pause in ETA Player (`eta play`): the music fades out instead of stopping dead, and goes on after a resume where it was
 * heard last. The real player and sender code, a sine in a WAV file, about 2 s. make -C mac test-etad
 * SPDX-License-Identifier: MIT */
#include "../mac/Daemon/source_test.c"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#define RATE_ 44100
static float heard[RATE_ * 4];
static _Atomic uint32_t n_heard;
static uint32_t epoch;
bool control_dsd_use_dop(uint32_t r) { (void)r; return false; }
void control_wake(void) {}
static int take(const uint8_t d[6], const void *b, size_t len)
{
    (void)d;
    const uint8_t *s = (const uint8_t *)b + ETA_AUDIO_HDR;
    uint32_t n = atomic_load(&n_heard);
    for (size_t i = 0; i < (len - ETA_AUDIO_HDR) / 8 && n < RATE_ * 4; i++) {
        int32_t l;
        memcpy(&l, s + i * 8, 4);
        heard[n++] = (float)(l / 2147483648.0);
    }
    atomic_store(&n_heard, n);
    return 0;
}

static void open_stream(void)
{
    uint32_t pay = 1500 - ETA_AUDIO_HDR;
    stream_params p = { .live = true, .epoch = ++epoch, .gen = 7, .rate = RATE_, .phys = ETA_SHM_PHYS_S16, .wire = ETA_FMT_S32_LE, .bpf_phys = 4,
                        .bpf_wire = 8, .ppc = eta_packets_per_cycle(RATE_, 8, (uint16_t)pay, 4000), .cap_frames = pay / 8, .cycle_us = 4000 };
    stream_publish(&p);
    atomic_store(&W.shm->link_state, ETA_LINK_STREAMING);
}

static void cycles(int ms) { for (int i = 0; i < ms; i++) { sender_cycle(mach_absolute_time()); usleep(1000); } }

static float value(uint32_t i) { return (float)((int16_t)(16000 * sin(2 * M_PI * 200 * i / RATE_)) / 32768.0); }

int main(void)
{
    W.shm = calloc(1, sizeof *W.shm);
    W.shm->ring_bytes = ETA_SHM_RING_BYTES;
    W.send = take;
    FILE *f = tmpfile();
    uint32_t n = RATE_ * 5, h[11] = { 0x46464952, 36 + n * 4, 0x45564157, 0x20746d66, 16, 2u << 16 | 1, RATE_, RATE_ * 4, 16u << 16 | 4, 0x61746164, n * 4 };
    assert(f && fwrite(h, 4, 11, f) == 11);
    for (uint32_t i = 0; i < n; i++) { int16_t v[2] = { (int16_t)(16000 * sin(2 * M_PI * 200 * i / RATE_)), 0 }; v[1] = v[0]; fwrite(v, 2, 2, f); }
    fflush(f);
    rewind(f);
    static play_req r = { .file = true, .n = 1, .name = { "sine" } };
    r.fd[0] = dup(fileno(f));
    const char *err;
    assert(!play_start(&r, &err));
    while (!play_ready()) usleep(1000);
    open_stream();
    uint32_t from = 0;
    for (int k = 0; k < 4; k++) {   /* four pauses, at different points of the wave */
        cycles(303 + 7 * k);
        play_pause();
        for (int i = 0; i < 500 && !play_paused(); i++) cycles(1);
        assert(play_paused());
        W.sp.live = false;   /* control closes the stream */
        atomic_store(&W.shm->link_state, 0);
        uint32_t got = atomic_load(&n_heard), quiet = 0;
        float most = 0;
        while (quiet < got && heard[got - 1 - quiet] == 0) quiet++;
        for (uint32_t i = 1; i < got; i++) most = fmaxf(most, fabsf(heard[i] - heard[i - 1]));
        assert(got > RATE_ / 5 && fabsf(heard[got - 1]) < 0.005f && most < 0.02f);   /* the wave's own steps: 0.014; a dead stop: up to 0.49 */
        from += (uint32_t)atomic_load(&W.shm->stream_base);   /* the track frame the stream began at */
        assert(fabsf(heard[0] - value(from)) < 1e-4f && fabsf(heard[100] - value(from + 100)) < 1e-4f);
        assert(P.pos_base >= from + got - quiet && P.pos_base <= from + got);   /* it goes on right after the fade */
        from = (uint32_t)P.pos_base;
        atomic_store(&n_heard, 0);
        play_resume();
        while (play_paused()) usleep(1000);
        while (!atomic_load(&P.published)) usleep(1000);
        usleep(5000);
        open_stream();
    }
    play_stop();
    for (int i = 0; i < 500 && play_active(); i++) cycles(1);
    assert(!play_active());
    fclose(f);
    puts("ok   ETA Player's pause fades out, and the song goes on where it stopped");
    return 0;
}

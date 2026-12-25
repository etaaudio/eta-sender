/* Windows platform layer for eta-send. SPDX-License-Identifier: MIT
 * Timing (high-resolution waitable timer, then spin), "Pro Audio" thread
 * priority, randomness and the computer name. Included by main.c on _WIN32. */
#ifndef WIN_PLAT_H
#define WIN_PLAT_H

#include <winsock2.h>
#include <windows.h>
#include <avrt.h>
#include <bcrypt.h>
#include <mmsystem.h>
#include <stdint.h>
#include <stdio.h>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

/* Sleep to this far before each deadline, then spin. The high-resolution timer wakes within ~0.5 ms,
 * but many PCs do better: plat_realtime() measures this one's, so that short cycles can sleep too
 * instead of keeping a core busy. One wake-up past its deadline puts the full margin back for good. */
#define WIN_EARLY_WAKE_NS 600000ull
static uint64_t win_early = WIN_EARLY_WAKE_NS;

static inline uint64_t plat_mono_ns(void)
{
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (uint64_t)((__int128)c.QuadPart * 1000000000 / f.QuadPart);
}

static inline void plat_sleep_until(uint64_t t)
{
    static HANDLE timer;
    if (!timer) timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer) timer = CreateWaitableTimerExW(NULL, NULL, 0, TIMER_ALL_ACCESS);   /* older Windows: coarser */
    uint64_t now = plat_mono_ns();
    if (!timer || t <= now + win_early) return;
    LARGE_INTEGER due = { .QuadPart = -(LONGLONG)((t - win_early - now) / 100) };   /* relative, 100 ns units */
    if (SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) WaitForSingleObject(timer, INFINITE);
    if (win_early < WIN_EARLY_WAKE_NS && plat_mono_ns() > t) win_early = WIN_EARLY_WAKE_NS;
}

/* How late this PC's timer wakes at worst in 100 short sleeps (about 0.1 s), and 0.1 ms more. */
static inline void win_measure_timer(void)
{
    uint64_t worst = 0;
    win_early = 0;
    for (int i = 0; i < 100; i++) {
        uint64_t t = plat_mono_ns() + 200000 + (uint64_t)i * 3000, now;
        plat_sleep_until(t);
        now = plat_mono_ns();
        win_early = 0;
        if (now > t && now - t > worst) worst = now - t;
    }
    win_early = worst + 100000 < WIN_EARLY_WAKE_NS ? worst + 100000 : WIN_EARLY_WAKE_NS;
}

/* MMCSS "Pro Audio" plus time-critical priority, 1 ms scheduler tick. */
static inline void plat_realtime(void)
{
    DWORD task = 0;
    timeBeginPeriod(1);
    if (!AvSetMmThreadCharacteristicsW(L"Pro Audio", &task))
        fprintf(stderr, "eta-send: warning: no MMCSS Pro Audio class (%lu)\n", GetLastError());
    if (!SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL))
        fprintf(stderr, "eta-send: warning: no time-critical priority (%lu)\n", GetLastError());
    win_measure_timer();
    fprintf(stderr, "eta-send: wakes %llu us before each send\n", (unsigned long long)(win_early / 1000));
}

static inline int plat_entropy(void *buf, size_t n)
{
    return BCRYPT_SUCCESS(BCryptGenRandom(NULL, buf, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG)) ? 0 : -1;
}

static inline int plat_hostname(char *buf, size_t cap)
{
    DWORD n = (DWORD)cap;
    return GetComputerNameA(buf, &n) ? 0 : -1;
}

#endif

/* What win_plat.h's timing does on this PC: how early it wakes, how late it sends, how much of a core it uses.
 * SPDX-License-Identifier: MIT   Run: timer-check.exe */
#include "win_plat.h"
#include <stdlib.h>

static double cpu(void)
{
    FILETIME a, b, k, u;
    GetThreadTimes(GetCurrentThread(), &a, &b, &k, &u);
    return (((uint64_t)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((uint64_t)u.dwHighDateTime << 32 | u.dwLowDateTime)) / 1e7;
}

static int by_size(const void *a, const void *b) { return (*(const uint64_t *)a > *(const uint64_t *)b) - (*(const uint64_t *)a < *(const uint64_t *)b); }

static void run(const char *what, uint64_t cycle)
{
    enum { S = 4 };
    int n = (int)(S * 1000000000ull / cycle);
    uint64_t *late = malloc((size_t)n * sizeof *late), t = plat_mono_ns(), now, t0 = t;
    double c = cpu();
    for (int i = 0; i < n; i++) {
        t += cycle;
        plat_sleep_until(t);
        while ((now = plat_mono_ns()) < t) {}
        late[i] = now - t;
    }
    c = (cpu() - c) / ((double)(now - t0) / 1e9);
    qsort(late, (size_t)n, sizeof *late, by_size);
    printf("%-8s %4llu us cycle: %3.0f%% of a core; late 99%% under %.1f us, worst %.0f us; margin now %llu us\n", what,
           (unsigned long long)cycle / 1000, c * 100, late[n * 99 / 100] / 1e3, late[n - 1] / 1e3, (unsigned long long)win_early / 1000);
    free(late);
}

int main(void)
{
    plat_realtime();
    uint64_t mine = win_early;
    if (mine < 100000 || mine > WIN_EARLY_WAKE_NS) return 1;
    static const uint64_t cycles[] = { 500000, 1000000, 4000000 };
    for (int i = 0; i < 3; i++) {
        win_early = WIN_EARLY_WAKE_NS;
        run("before", cycles[i]);
        win_early = mine;
        run("measured", cycles[i]);
    }
    return 0;
}

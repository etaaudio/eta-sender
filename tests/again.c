/* again <program> [arguments]: runs a test that needs real time. One that fails while this machine kept us waiting is run again,
 * up to 8 times, as test_ahead_mac does with its scenes: GitHub's Macs are virtual and stand still for up to 180 ms now and then.
 * One that fails on a machine that kept up has failed. SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define LATE 10   /* ms beyond a sleep of 2 ms */

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6; }

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    for (int n = 0;; n++) {
        fflush(stdout);
        pid_t p = fork();
        if (p < 0) { perror("again: fork"); return 2; }
        if (!p) { execv(argv[1], argv + 1); perror(argv[1]); _exit(127); }
        int st;
        double late = 0;
        while (!waitpid(p, &st, WNOHANG)) {
            double t = now();
            usleep(2000);
            t = now() - t - 2;
            if (t > late) late = t;
        }
        if (WIFEXITED(st) && !WEXITSTATUS(st)) return 0;
        printf("%s failed; this machine kept us waiting for %.0f ms at most\n", argv[1], late);
        if (late < LATE || n == 8) return 1;
        printf("again, this machine was busy: %s\n", argv[1]);
    }
}

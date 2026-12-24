/* A new receiver takes the place of the paired one when that is gone (SPEC 11.5). One rule for eta-send, BAE
 * Sender and the Mac's etad, asked once a second (each HELLO) while the paired receiver doesn't answer.
 * SPDX-License-Identifier: MIT */
#ifndef ETA_SWITCH_H
#define ETA_SWITCH_H
#include <stdbool.h>
#include <stdint.h>

#define SWITCH_ROUNDS  50             /* seconds others must have answered without it: a Pi that restarts is back before */
#define SWITCH_LOOK    10             /* seconds before a sender that knew its address asks everyone */
#define SWITCH_HEARD   2500000000ull  /* ns: "answers now", so one lost reply doesn't matter */
#define SWITCH_SHOWN 600000000000ull  /* ns the apps say so */

/* A receiver other than the paired one that answers now. same_addr: at the paired one's address. busy: it plays
 * from another sender. */
typedef struct { bool same_addr, busy, wifi; } switch_seen;

/* Index of the one to pair with, or -1. *rounds: 0 whenever the paired receiver answers. */
static inline int switch_pick(const switch_seen *o, int n, unsigned *rounds)
{
    for (int i = 0; i < n; i++) if (o[i].same_addr) return i;   /* a new card in the same computer: the old one can't come back beside it */
    *rounds = n ? *rounds + 1 : 0;   /* nobody answers: more likely our own cable */
    return n == 1 && *rounds >= SWITCH_ROUNDS && !o[0].busy && !o[0].wifi ? 0 : -1;   /* two or more: the user picks */
}
#endif

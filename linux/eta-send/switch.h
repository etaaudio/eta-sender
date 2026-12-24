/* A new receiver takes the place of the paired one when that is gone (SPEC 11.5). One rule for eta-send, BAE
 * Sender and the Mac's etad, asked once a second (each HELLO) while the paired receiver doesn't answer.
 * SPDX-License-Identifier: MIT */
#ifndef ETA_SWITCH_H
#define ETA_SWITCH_H
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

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

/* ---- receivers switched off because they don't answer (SPEC 11.6) ---- */
#define GONE_ROUNDS (SWITCH_LOOK + SWITCH_ROUNDS)   /* seconds a member may be silent while another answers */
#define GONE_NOW    3000000000ull                   /* ns: not answering, when the user picks another */
#define GONE_ASK    5000000000ull                   /* ns between HELLOs to everyone while one is listed as not answering */

typedef struct { uint8_t id[16]; char name[65]; uint64_t at; } gone_rx;   /* at 0: a free place */
#define GONE_MAX 8

static inline void gone_del(gone_rx *g, const uint8_t id[16])
{
    for (int i = 0; i < GONE_MAX; i++) if (!memcmp(g[i].id, id, 16)) g[i].at = 0;
}

static inline void gone_add(gone_rx *g, const uint8_t id[16], const char *name, uint64_t now)
{
    gone_del(g, id);
    int k = 0;
    for (int i = 1; i < GONE_MAX; i++) if (g[i].at < g[k].at) k = i;   /* a free place, else the oldest */
    memcpy(g[k].id, id, 16);
    snprintf(g[k].name, sizeof g[k].name, "%s", name);
    g[k].at = now;
}

/* Any listed still? They go after SWITCH_SHOWN. */
static inline bool gone_any(gone_rx *g, uint64_t now)
{
    bool any = false;
    for (int i = 0; i < GONE_MAX; i++) {
        if (g[i].at && now - g[i].at > SWITCH_SHOWN) g[i].at = 0;
        any |= g[i].at != 0;
    }
    return any;
}

/* ---- ETA's defaults, when the first stream to a newly paired receiver fails (SPEC 11.7) ---- */
#define DEF_CYCLE_US  500
#define DEF_BUFFER_US 20000
#define FIRST_OK 5000000000ull   /* ns a first stream has to play */

/* WATCH: the first stream hasn't played yet. WANT, UNDO: change the settings before the next one. ON: trying the defaults. */
typedef struct { enum { TRY_OFF, TRY_WATCH, TRY_WANT, TRY_ON, TRY_UNDO } st; uint32_t cycle_us, buffer_us; } try_set;

static inline void try_failed(try_set *t)
{
    if (t->st == TRY_WATCH) t->st = TRY_WANT;
    else if (t->st == TRY_ON) t->st = TRY_UNDO;
}

/* The settings for the next stream: true if they change. min_us: the receiver's smallest buffer; buffer 0: it has no such setting. */
static inline bool try_step(try_set *t, uint32_t *cycle_us, uint32_t *buffer_us, uint32_t min_us)
{
    uint32_t def = min_us > DEF_BUFFER_US ? min_us : DEF_BUFFER_US;
    if (t->st == TRY_WANT) {
        t->st = TRY_OFF;
        if (*cycle_us == DEF_CYCLE_US && (!*buffer_us || *buffer_us == def)) return false;   /* they are the defaults already */
        t->cycle_us = *cycle_us;
        t->buffer_us = *buffer_us;
        *cycle_us = DEF_CYCLE_US;
        if (*buffer_us) *buffer_us = def;
        t->st = TRY_ON;
        return true;
    }
    if (t->st != TRY_UNDO) return false;
    t->st = TRY_OFF;
    *cycle_us = t->cycle_us;
    *buffer_us = t->buffer_us;
    return true;
}
#endif

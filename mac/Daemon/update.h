/* Sends an update file to a receiver (SPEC 7.5): update.c, for etad and for eta-send. SPDX-License-Identifier: MIT */
#ifndef ETA_UPDATE_RUN_H
#define ETA_UPDATE_RUN_H

#include "eta_proto.h"
#include "eta_update.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { UPD_NONE, UPD_BEGIN, UPD_SENDING, UPD_WRITING, UPD_RESTARTING, UPD_KEEPING, UPD_DONE, UPD_FAILED };
typedef struct {
    int st;
    uint8_t *file;            /* the whole file, malloc'd, while it runs */
    eta_update u;
    bool had_dac, no_dac;     /* before; and now, on the new version */
    uint16_t epoch;           /* the receiver's before the update: another one is a new start */
    uint32_t place, piece;
    bool waiting;
    int again;
    uint64_t began, heard, moved, sent, rest, written;   /* moved: the last time the receiver took a new piece */
    char error[160];
} update_run;
bool update_active(const update_run *r);
int update_percent(const update_run *r);
const char *update_check(const uint8_t *file, size_t size, const char *system, const char *running, eta_update *u);
const char *update_start(update_run *r, uint8_t *file, size_t size, const char *system, const char *running, bool dac, uint16_t epoch, uint32_t room, uint64_t now);
size_t update_next(update_run *r, uint64_t now, uint16_t epoch, uint8_t *b, size_t cap);
void update_answer(update_run *r, const eta_tlv_index *t, uint64_t now);
void update_caps(update_run *r, const char *system, const char *version, bool dac, uint16_t epoch);

#endif

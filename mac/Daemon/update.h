/* Sends an update file to a receiver (SPEC 7.5), or asks it to start the other system on its card: update.c, for etad and for eta-send. SPDX-License-Identifier: MIT */
#ifndef ETA_UPDATE_RUN_H
#define ETA_UPDATE_RUN_H

#include "eta_proto.h"
#include "eta_update.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* βETA OS's eta-update/update.md, "start the other system". Until eta_proto.h and eta_update.h have them */
#define ETA_TAG_OTHER_SYSTEM 0x33   /* in CAPS, beside SYSTEM: the name of another system whole on this card; in UPDATE: the one to start */
#define ETA_UPD_SWITCH 5            /* UPDATE_STEP */

enum { UPD_NONE, UPD_BEGIN, UPD_SENDING, UPD_WRITING, UPD_RESTARTING, UPD_KEEPING, UPD_DONE, UPD_FAILED };
typedef struct {
    int st;                   /* a switch: BEGIN (asking), RESTARTING, then DONE or FAILED */
    char to[ETA_UPD_NAME];    /* a switch: the system to start; "": an update, and only that has file and u */
    uint8_t *file;            /* the whole file, malloc'd, while it runs */
    eta_update u;
    bool had_dac, no_dac;     /* before; and now, on the new version */
    uint16_t epoch;           /* the receiver's before the update: another one is a new start */
    uint32_t place, piece;
    bool waiting;
    int again;
    uint64_t began, heard, moved, sent, rest, written;   /* moved: the last time the receiver took a new piece */
    uint8_t others[16][ETA_DEVID_LEN];   /* a switch: receivers that ran that system all along */
    int nothers;
    char error[160];
} update_run;
bool update_active(const update_run *r);
int update_percent(const update_run *r);
const char *update_check(const uint8_t *file, size_t size, const char *system, const char *running, eta_update *u);
const char *update_start(update_run *r, uint8_t *file, size_t size, const char *system, const char *running, bool dac, uint16_t epoch, uint32_t room, uint64_t now);
size_t update_next(update_run *r, uint64_t now, uint16_t epoch, uint8_t *b, size_t cap);
void update_answer(update_run *r, const eta_tlv_index *t, uint64_t now);
void update_caps(update_run *r, const char *system, const char *version, bool dac, uint16_t epoch);

/* "Switch to ODE": the same run with another aim, so never both at once */
bool switch_active(const update_run *r);
void switch_offer(const uint8_t *v, size_t len, char out[ETA_UPD_NAME]);   /* CAPS OTHER_SYSTEM, v NULL: none; "" unless it is a name */
const char *switch_start(update_run *r, const char *to, const char *offered, uint16_t epoch, uint64_t now);
/* A CAPS from any receiver with a DEVICE_ID. ours: from the one asked. True: the other system runs, as this receiver: play to it. */
bool switch_caps(update_run *r, const uint8_t id[ETA_DEVID_LEN], bool ours, const char *system, uint16_t epoch, uint64_t now);

#endif

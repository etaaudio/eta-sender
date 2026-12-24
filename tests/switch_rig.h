/* Pretend receivers for test_switch_mac.c and test_switch_send.c: the senders' own code against the same cases
 * (SPEC 11.5), on a pretend clock. The including file gives deliver(), tick_sender(), playing_to() (the receiver it
 * is READY for, or ""), says_switched() (what the apps show, or ""), start(chosen) and set_wifi(). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef assert   /* stderr is the sender's log */
#define assert(x) do { if (!(x)) { printf("line %d: %s; playing to \"%s\", says \"%s\"\n", __LINE__, #x, playing_to(), says_switched()); exit(1); } } while (0)

typedef struct { const char *name; uint8_t id, mac; int ifi; bool on, busy, refuses, knows; } fake_rx;
static fake_rx R[4];
static uint64_t T = 1000000000000ull;
static struct { int who, type; } reply[64];
static int nreply;

static void deliver(int ifi, const uint8_t *b, int len, const uint8_t mac[6]);
static void tick_sender(void);
static const char *playing_to(void);
static const char *says_switched(void);
static void start(const char *chosen);
static void set_wifi(bool on);

static void rig_send(int ifi, const uint8_t dst[6], const uint8_t *b)
{
    if (b[3] != ETA_T_HELLO) return;
    for (int i = 0; i < 4; i++) {
        uint8_t mac[6] = { 2, 0, 0, 0, 0, R[i].mac };
        if (R[i].on && R[i].ifi == ifi && (dst[0] == 0xff || !memcmp(dst, mac, 6)) && nreply < 64) {
            reply[nreply].who = i;
            reply[nreply++].type = R[i].refuses ? ETA_T_ERROR : ETA_T_CAPS;
        }
    }
}

static void say(int i, int type)
{
    uint8_t b[256], v = ETA_VERSION, st = R[i].busy ? ETA_ST_STREAMING : ETA_ST_IDLE, zero = 0, id[ETA_DEVID_LEN], f[5] = { ETA_FMT_S16_LE }, p[2], mac[6] = { 2, 0, 0, 0, 0, R[i].mac };
    memset(id, R[i].id, sizeof id);
    eta_put32(f + 1, 48000);
    eta_ctrl_begin(b, sizeof b, (uint8_t)type, R[i].id);
    if (type == ETA_T_CAPS) {
        eta_put16(p, 1500);
        eta_ctrl_add_tlv(b, sizeof b, ETA_TAG_VERSIONS, &v, 1);
        eta_ctrl_add_tlv(b, sizeof b, ETA_TAG_NAME, R[i].name, (uint8_t)strlen(R[i].name));
        eta_ctrl_add_tlv(b, sizeof b, ETA_TAG_FORMATS, f, 5);
        eta_ctrl_add_tlv(b, sizeof b, ETA_TAG_MAX_PACKET, p, 2);
        eta_ctrl_add_tlv(b, sizeof b, ETA_TAG_STATE, &st, 1);
        eta_ctrl_add_tlv(b, sizeof b, ETA_TAG_DEVICE_ID, id, sizeof id);
        R[i].knows = true;
    } else if (type == ETA_T_STATUS) {
        st = ETA_ST_IDLE;
        eta_ctrl_add_tlv(b, sizeof b, ETA_TAG_STATE, &st, 1);
        eta_ctrl_add_tlv(b, sizeof b, ETA_TAG_OUTPUT_RUNNING, &zero, 1);
    } else {
        eta_put16(p, ETA_ERR_NOT_PAIRED);
        eta_ctrl_add_tlv(b, sizeof b, ETA_TAG_ERROR_CODE, p, 2);
    }
    deliver(R[i].ifi, b, eta_ctrl_finish(b), mac);
}

static void run(double seconds)
{
    for (int k = 0; k < (int)(seconds * 10); k++) {
        T += 100000000ull;
        int n = nreply;
        struct { int who, type; } now_[64];
        memcpy(now_, reply, sizeof now_);
        nreply = 0;
        for (int i = 0; i < n; i++) if (R[now_[i].who].on) say(now_[i].who, now_[i].type);
        for (int i = 0; i < 4; i++) if (R[i].on && R[i].knows) say(i, ETA_T_STATUS);   /* every peer gets it (SPEC 11) */
        tick_sender();
    }
}

enum { C, OLD, NEW, D };   /* C answers before OLD: the unlucky order */
static void begin(const char *what, const char *chosen)
{
    printf("     %s\n", what);
    static const fake_rx r[4] = { { "Bedroom", 0xc1, 3, 0, 0, 0, 0, 0 }, { "Beta-OS", 0xa1, 1, 0, 1, 0, 0, 0 },
                                  { "Lyte-OS", 0xb1, 1, 0, 0, 0, 0, 0 }, { "Kitchen", 0xd1, 4, 0, 0, 0, 0, 0 } };
    memcpy(R, r, sizeof R);
    nreply = 0;
    set_wifi(false);
    start(chosen);
    run(4);
    assert(!strcmp(playing_to(), "Beta-OS") && !says_switched()[0]);
}
static void off(int i) { R[i].on = R[i].knows = false; }
#define ON(who) assert(!strcmp(playing_to(), who))

static void cases(void)
{
    begin("card swapped in the same Pi: the new one within 3 s, and the apps say so", "");
    off(OLD); run(20); ON(""); R[NEW].on = true; run(3); ON("Lyte-OS"); assert(!strcmp(says_switched(), "Beta-OS"));
    run(700); ON("Lyte-OS"); assert(!says_switched()[0]);

    begin("the same card set up again: followed, nothing to tell", "");
    off(OLD); R[NEW].on = true; R[NEW].name = "Beta-OS"; run(3); ON("Beta-OS"); assert(!says_switched()[0]);

    begin("the old one restarts within 45 s, another is there: stays with the old one", "");
    R[C].on = true; off(OLD); run(45); ON(""); R[OLD].on = true; run(3); ON("Beta-OS"); run(120); ON("Beta-OS"); assert(!says_switched()[0]);

    begin("gone for good, one other: switches after about a minute, and stays when the old one returns", "");
    R[C].on = true; off(OLD); run(48); ON(""); run(20); ON("Bedroom"); assert(!strcmp(says_switched(), "Beta-OS"));
    R[OLD].on = true; run(120); ON("Bedroom");

    begin("two others: the user picks", "");
    R[C].on = R[D].on = true; off(OLD); run(300); ON("");

    begin("the other one plays from another sender: left alone until it stops", "");
    R[C].on = R[C].busy = true; off(OLD); run(300); ON(""); R[C].busy = false; run(4); ON("Bedroom");

    begin("the other one doesn't pair by itself (pair_all = off): never", "");
    R[C].on = R[C].refuses = true; off(OLD); run(300); ON("");

    begin("our own cable out for five minutes, then both answer, the other one first: stays", "");
    R[C].on = true; off(OLD); off(C); run(300); ON(""); R[OLD].on = R[C].on = true; run(100); ON("Beta-OS");

    begin("the other one only on Wi-Fi: never", "");
    off(OLD); set_wifi(true); R[C].on = true; run(300); ON("");
}

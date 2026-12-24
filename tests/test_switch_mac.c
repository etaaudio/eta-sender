/* etad's control.c itself, SPEC 11.5: a new receiver in the place of one that is gone. make -C mac test-etad */
#define etad_now_ns pretend_now_ns
#include "../mac/Daemon/control.c"
#include "switch_rig.h"
uint64_t pretend_now_ns(void) { return T; }
etad_t W;
_Atomic int sender_pace;
const uint8_t etad_broadcast[6] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
static bpf_if ifs[2] = { { .fd = 1, .name = "en3", .mtu = 1500, .ufd = -1 }, { .fd = 2, .name = "en0", .wifi = true, .mtu = 1500, .ufd = -1 } };
static disc_rec none[DISC_MAX];
static char dir[] = "build/switch-XXXXXX";   /* run from mac/ */
int bpf_set_peer(bpf_if *t, const uint8_t m[6]) { (void)t; (void)m; return 0; }
int bpf_send(bpf_if *t, const uint8_t dst[6], const void *b, size_t n) { (void)n; rig_send((int)(t - ifs), dst, b); return 0; }
int bpf_recv(bpf_if *t, uint8_t *b, size_t n, uint8_t s[6]) { (void)t; (void)b; (void)n; (void)s; return 0; }
int iface_scan(iface_info *o, int max)
{
    (void)max;
    for (int i = 0; i < 2; i++) { o[i] = (iface_info){ .wifi = ifs[i].wifi, .link = true, .mtu = 1500 }; strcpy(o[i].name, ifs[i].name); }
    return 2;
}
void iface_refresh(const char *name, bool *link, uint32_t *mtu) { (void)name; *link = true; *mtu = 1500; }
int dnssd_start(dispatch_queue_t x) { (void)x; return 0; }
const disc_rec *dnssd_table(void) { return none; }
bool eui64_mac(const struct in6_addr *a, uint8_t m[6]) { (void)a; (void)m; return false; }
void stream_publish(const stream_params *p) { (void)p; }
bool play_active(void) { return false; }
bool play_ready(void) { return false; }
bool play_paused(void) { return false; }
void play_info(play_status *o) { memset(o, 0, sizeof *o); }

static void deliver(int ifi, const uint8_t *b, int len, const uint8_t mac[6]) { on_packet(ifi, b, len, mac, T); }
static void tick_sender(void) { tick(); }
static const char *playing_to(void) { return c.st == READY ? c.rx_name : ""; }
static const char *says_switched(void) { return c.switched_from[0] && T - c.switched_at < SWITCH_SHOWN ? c.switched_from : ""; }
static void set_wifi(bool on) { for (int i = 0; on && i < 4; i++) if (i != OLD) R[i].ifi = 1; }
static void start(const char *chosen)
{
    memset(&c, 0, sizeof c);
    memset(g, 0, sizeof g);
    ng = 1;
    c.pinned = -1;
    c.mode_auto = true;
    c.state_dir = dir;
    c.ifs = ifs;
    c.nifs = 2;
    c.cycle_us = 500;
    eta_clock_init(&c.clk, 48000, 0, 0);
    if (chosen[0]) { char sel[MAX_MEMBERS][65] = { { 0 } }; strlcpy(sel[0], chosen, 65); save_group(chosen); apply_group(sel, 1, T); }
}

int main(void)
{
    freopen("/dev/null", "w", stderr);
    assert(mkdtemp(dir));
    W.shm = calloc(1, sizeof *W.shm);
    W.shm->ring_bytes = ETA_SHM_RING_BYTES;
    cases();

    begin("the receiver chosen by name: the choice moves too, for the next start", "Beta-OS");
    off(OLD); R[NEW].on = true; run(3); ON("Lyte-OS");
    char f[80], v[80] = "", want[33];
    snprintf(f, sizeof f, "%s/group", dir);
    assert(eta_state_load(f, v, sizeof v - 1) > 0);
    memset(want, 0, sizeof want);
    for (int i = 0; i < 32; i += 2) memcpy(want + i, "b1", 2);
    assert(!strncmp(v, want, 32) && !strcmp(g[0].sel, want));

    begin("the network changed too (cable swapped): looks everywhere, still switches", "");
    off(OLD); run(2); c.pinned = -1; go(DISCOVERING); run(10); R[NEW].on = true; run(3); ON("Lyte-OS");

    begin("the same Pi, paired over Wi-Fi: its new card is found on the cable", "");
    off(OLD); strcpy(c.pr.ifname, "en0"); c.pinned = -1; go(DISCOVERING); R[NEW].on = true; run(4); ON("Lyte-OS");

    begin("a group of receivers: never", "");
    char two[MAX_MEMBERS][65] = { "Beta-OS", "Kitchen" };
    apply_group(two, 2, T);
    off(OLD); run(5); R[NEW].on = R[C].on = true; run(300); ON("");

    begin("unpaired by the user: nothing to tell any more", "");
    off(OLD); R[NEW].on = true; run(3); ON("Lyte-OS"); assert(says_switched()[0]); unpair_now(T); assert(!says_switched()[0]);
    printf("ok   etad: a new receiver in the place of one that is gone\n");
}

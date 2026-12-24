/* linux/eta-send/main.c itself (Linux, Windows and BAE Sender), SPEC 11.5: a new receiver in the place of one that
 * is gone. sh tests/run.sh, on Linux or a Mac. */
#ifdef __linux__
#define _GNU_SOURCE
#define main eta_send_main
#include "../linux/eta-send/main.c"
#else
#include "host_stub.c"
void host_name(char *o, size_t n) { snprintf(o, n, "test"); }
bool host_heard(void) { return false; }
#endif
#undef main
#include "switch_rig.h"

int net_raw_open(net_tx *n, const char *i) { (void)n; (void)i; return -1; }
int net_raw_send(net_tx *n, const uint8_t d[6], const void *b, size_t len) { (void)n; (void)len; rig_send(0, d, b); return 0; }
int net_raw_recv(net_tx *n, uint8_t *b, size_t c, uint8_t m[6]) { (void)n; (void)b; (void)c; (void)m; return 0; }
int net_udp_open(net_tx *n, const char *i) { (void)n; (void)i; return -1; }
int net_udp_send(net_tx *n, const net_addr *d, const void *b, size_t len) { (void)n; (void)d; (void)b; (void)len; return 0; }
int net_udp_recv(net_tx *n, uint8_t *b, size_t c, net_addr *a) { (void)n; (void)b; (void)c; (void)a; return 0; }
bool net_wifi(const char *i) { (void)i; return false; }
int drv_open(void) { return 0; }
drv_format drv_get_format(void) { return (drv_format){ 0 }; }
void drv_read(eta_format w, uint8_t *o, uint32_t f, uint32_t owed) { (void)w; (void)o; (void)f; (void)owed; }
void drv_set_ppb(int64_t p) { (void)p; }
drv_stats drv_get_stats(void) { return (drv_stats){ 0 }; }
void player_init(void) {}
bool player_want(eta_phys *p, uint32_t *r) { (void)p; (void)r; return false; }
void player_dop(void) {}
void player_dsd_changed(void) {}
void player_unplayable(const char *w) { (void)w; }
uint32_t player_read(uint8_t *o, uint32_t f) { (void)o; (void)f; return 0; }
void player_json(char *o, size_t n) { snprintf(o, n, "null"); }
bool player_take_started(void) { return false; }
static char shown_status[16384];
const char *status_default_path(void) { return ""; }
int status_start(const char *p) { (void)p; return 0; }
void status_publish(const char *a, const char *b, const char *i) { (void)b; (void)i; snprintf(shown_status, sizeof shown_status, "%s", a); }
bool status_take_unpair(void) { return false; }
uint32_t status_take_cycle(void) { return 0; }
int status_take_dsd(void) { return -1; }
uint32_t status_take_rx_buffer(void) { return 0; }
int status_take_mode(void) { return -1; }
bool status_take_rx_pair(char o[2 * ETA_DEVID_LEN + 1]) { (void)o; return false; }
bool status_take_rx_output(char *o, size_t n) { (void)o; (void)n; return false; }
bool status_take_group(char *o, size_t n) { (void)o; (void)n; return false; }
static char dir[] = "/tmp/eta-switch-XXXXXX";
const char *host_state_dir(void);
const char *host_state_dir(void) { static char d[64]; snprintf(d, sizeof d, "%s/eta", dir); return d; }

static void deliver(int ifi, const uint8_t *b, int len, const uint8_t mac[6])
{
    (void)ifi;
    net_addr a = { .kind = NET_RAW };
    memcpy(a.mac, mac, 6);
    on_packet(b, len, &a, T);
}
static void tick_sender(void) { timers(T); }
static const char *playing_to(void) { return g[0].st == READY ? g[0].rx_name : ""; }
static const char *says_switched(void)
{
    static char n[64];
    n[0] = 0;
    const char *p = strstr(shown_status, "\"switched_from\":\"");
    if (p) sscanf(p + 17, "%63[^\"]", n);
    return n;
}
static void set_wifi(bool on) { s.wifi = on; }
static void start(const char *chosen)
{
    memset(&s, 0, sizeof s);
    memset(g, 0, sizeof g);
    ng = 1;
    s.leader = -1;
    s.epoch = 7;
    s.net.kind = NET_RAW;
    s.net.mtu = s.net.max_packet = 1500;
    set_group(chosen, T);
}

int main(void)
{
    if (!freopen("/dev/null", "w", stderr) || !mkdtemp(dir)) return 1;
    setenv("XDG_STATE_HOME", dir, 1);
    mkdir(host_state_dir(), 0700);
    cfg.iface = "test0";
    cfg.binding = NET_RAW;
    cfg.driver = true;
    cfg.fmt = ETA_FMT_S16_LE;
    cfg.rate = 48000;
    cases();

    begin("the receiver chosen by name: the choice moves too, for the next start", "Beta-OS");
    off(OLD); R[NEW].on = true; run(3); ON("Lyte-OS");
    char v[80] = "";
    FILE *f = fopen(state_path("group"), "r");
    assert(f && fgets(v, sizeof v, f) && !strncmp(v, "b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1", 32) && !strncmp(g[0].sel, v, 32));
    fclose(f);
    remove(state_path("group"));

    begin("a group of receivers: never", "");
    set_group("Beta-OS,Kitchen", T); run(3);
    off(OLD); run(5); R[NEW].on = R[C].on = true; run(300); ON("");

    begin("--receivers: never", "");
    cfg.receivers = "Beta-OS"; set_group("Beta-OS", T); run(3);
    off(OLD); run(5); R[NEW].on = true; run(300); ON("");
    rmdir(host_state_dir());
    rmdir(dir);
    printf("ok   eta-send: a new receiver in the place of one that is gone\n");
}

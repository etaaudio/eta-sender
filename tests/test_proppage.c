/* The ETA tab of the Windows sound settings: its own code (win_stub.h) against a pretend eta-send that takes and refuses
 * settings as linux/eta-send does. SPDX-License-Identifier: MIT */
#include "win_stub.h"
#define socket(...) 1
#define connect(...) (up ? 0 : -1)
#define setsockopt(s, l, o, v, n) ((void)(v))
#define send(s, b, n, f) hear(b, n)
#define recv(s, b, n, f) answer(b, n)
static bool up;
static void hear(const char *b, int n);
static int answer(char *b, int cap);
#include "proppage.c"

uint64_t win_ms;
LONG_PTR win_result;
static char said[300];   /* the last message box */
int MessageBoxA(HWND w, const char *text, const char *title, UINT flags) { (void)w; (void)title; (void)flags; snprintf(said, sizeof said, "%s", text); return 0; }

/* ---- eta-send (main.c, status.c) and a receiver ---- */
static unsigned cycle = 500, buffer = 5000;   /* us */
static unsigned want_cycle, want_buffer, on_its_way, sets;     /* asked for on the socket; at the receiver; how many SETs */
static bool paired = true, lost;                               /* lost: the receiver never gets the SET */
static char err[100], told[300], line[100];                    /* told: `status`, as published last */

static void publish(void)
{
    snprintf(told, sizeof told, "{\"ok\":true,\"state\":\"READY\",\"paired\":%s,\"receiver\":\"Attic\",\"dac\":\"DAC\",\"rate\":48000,\"cycle_setting_us\":%u,\"buffer_ms\":%g,\"buffer_min_ms\":2%s%s%s}\n",
             paired ? "true" : "false", cycle, paired ? buffer / 1000.0 : 50, err[0] ? ",\"last_error\":\"" : "", err, err[0] ? "\"" : "");
}

void Sleep(unsigned long ms)
{
    for (; ms; ms--) {
        if (++win_ms % 20 == 0 && on_its_way) { buffer = on_its_way; on_its_way = 0; }   /* CAPS */
        if (win_ms % 200 == 0) publish();
        if (want_cycle) {   /* the cycle first, as main.c takes them */
            if (want_cycle * 2 > buffer) snprintf(err, sizeof err, "cycle: the %g ms buffer needs half that or less", buffer / 1000.0);
            else { cycle = want_cycle; err[0] = 0; }
        }
        if (want_buffer) {
            if (want_buffer < 2 * cycle) snprintf(err, sizeof err, "rx buffer: %g ms needs a send cycle of half that or less", want_buffer / 1000.0);
            else { if (!lost) on_its_way = want_buffer; err[0] = 0; sets++; }
        }
        want_cycle = want_buffer = 0;
    }
}

static void hear(const char *b, int n) { strncat(line, b, (size_t)n); }
static int answer(char *b, int cap)
{
    double ms = 0;
    const char *r = "{\"ok\":true}\n";
    if (!strcmp(line, "status\n")) r = told;
    else if (sscanf(line, "cycle %u\n", &want_cycle) != 1 && sscanf(line, "rx buffer %lf\n", &ms) != 1) r = "{\"ok\":false,\"error\":\"unknown command\"}\n";
    if (ms > 0) want_buffer = (unsigned)(ms * 1000 + 0.5);
    line[0] = 0;
    return snprintf(b, (size_t)cap, "%s", r);
}

/* ---- the page's boxes ---- */
static struct { int n, sel; bool on; } box[2];
LRESULT SendDlgItemMessageA(HWND d, int id, UINT msg, WPARAM w, LPARAM l)
{
    (void)d; (void)l;
    int i = id == IDC_BUFFER;
    if (msg == CB_RESETCONTENT) { box[i].n = 0; box[i].sel = -1; }
    if (msg == CB_ADDSTRING) box[i].n++;
    if (msg == CB_SETCURSEL) box[i].sel = (int)w;
    return box[i].sel;
}
BOOL EnableWindow(HWND w, BOOL on) { return box[(intptr_t)w == IDC_BUFFER].on = on; }

#define check(x) do { if (!(x)) { printf("line %d: %s; cycle %u us, buffer %u us; the page says \"%s\"\n", __LINE__, #x, cycle, buffer, said); exit(1); } } while (0)

static void refresh(void) { page_proc(NULL, WM_COMMAND, IDC_REFRESH, 0); }
static bool set(unsigned c, unsigned b)   /* chosen in the boxes (0: left alone), then Apply. True: the page took it */
{
    for (int i = 0; c && i < box[0].n; i++) if (CYCLES[i] == c) box[0].sel = i;
    for (int i = 0; b && i < box[1].n; i++) if (BUFFERS[buf_first + (size_t)i] == b) box[1].sel = i;
    said[0] = 0;
    page_proc(NULL, WM_NOTIFY, 0, (LPARAM)&(NMHDR){ PSN_APPLY });
    bool took = win_result == PSNRET_NOERROR;
    Sleep(1000);
    return took;
}

int main(void)
{
    page_proc(NULL, WM_INITDIALOG, 0, 0);   /* eta-send isn't running yet */
    check(!box[0].on && !box[1].on);
    up = true;
    publish();
    refresh();
    check(box[1].on);
    check(box[0].on);
    paired = false;
    publish();
    refresh();
    check(box[0].on && !box[1].on);
    paired = true;
    publish();
    refresh();

    check(set(4000, 200000) && cycle == 4000 && buffer == 200000);   /* longer sends wait for the larger buffer */
    refresh();
    check(set(500, 10000) && cycle == 500 && buffer == 10000);       /* and a smaller buffer for the shorter ones */
    refresh();
    check(set(1000, 5000) && set(500, 20000) && cycle == 500 && buffer == 20000);   /* without a Refresh too */

    lost = true;   /* the page says so, and the next Apply asks again */
    check(!set(0, 50000) && said[0] && buffer == 20000);
    lost = false;
    check(set(0, 50000) && buffer == 50000);
    check(set(0, 5000) && !set(4000, 0) && strstr(said, "twice") && cycle == 500 && buffer == 5000);   /* they don't fit: neither changes */
    check(!set(4000, 0));
    refresh();

    cycle = 750, buffer = 100000;   /* `eta-send --cycle 750`: not in the box, which shows the next smaller one */
    publish();
    refresh();
    check(set(0, 200000) && cycle == 750 && buffer == 200000);   /* only what was chosen changes */
    refresh();
    buffer = 300000;   /* another computer sets it meanwhile */
    check(set(1000, 0) && cycle == 1000 && buffer == 300000);
    cycle = 4000, buffer = 5000;   /* on the receiver itself */
    publish();
    refresh();
    unsigned n = sets;
    check(set(0, 0) && sets == n && !said[0]);   /* OK with nothing chosen closes the dialog */

    up = false;
    check(!set(500, 0) && strstr(said, "answer"));
    puts("the ETA tab: ok");
    return 0;
}

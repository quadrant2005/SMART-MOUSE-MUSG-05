/* musgwatch -- live byte-diff monitor for the MUSG-05 (read-only, C89)
 * Run it, then change settings in the ORIGINAL app.  Whenever the config
 * blob (report 4, polled ~5x/s) or the key table (report 6, ~1x/s) changes,
 * it prints and logs which bytes changed (reads are majority-voted/debounced:
 * the mouse returns movement noise in these reports while it moves).  Writes musgwatch_log.txt.
 * Type a label + Enter to put a marker in the log (e.g. "rgb_off_clicked").
 * Press Ctrl+C to quit. Nothing is ever written to the mouse. */
#include <windows.h>
#include <conio.h>
#include <stdarg.h>
#include "oemdrv.h"
#include "protocol.h"

static FILE *g_log;

static void say(const char *fmt, ...)
{
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(b, sizeof(b) - 1, fmt, ap);
    va_end(ap);
    b[sizeof(b) - 1] = '\0';
    fputs(b, stdout);
    if (g_log) { fputs(b, g_log); fflush(g_log); }
}

static void stamp(void)
{
    SYSTEMTIME t;
    GetLocalTime(&t);
    say("[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
}

static void diff(const char *name, const unsigned char *a, const unsigned char *b, int n)
{
    int i, c = 0;
    for (i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            if (!c) { stamp(); say("%s changed:\n", name); }
            say("    data[0x%03X]  %02x -> %02x\n", i, a[i], b[i]);
            c++;
        }
    }
}

int main(void)
{
    DevState dev;
    AppCfg cfg;
    unsigned char c0[PR_CFG_LEN], k0[PR_FEAT_KEYS], kt[PR_FEAT_KEYS], k2[PR_FEAT_KEYS];
    char line[64];
    int have_k = 0, tick = 0, ll = 0;

    g_log = fopen("musgwatch_log.txt", "w");
    memset(&cfg, 0, sizeof(cfg));
    cfg.vid = OEM_VID; cfg.pid = OEM_PID; cfg.sensor = OEM_SENSOR;
    if (hid_open(&dev, &cfg) != 0) { say("offline: %s\n", dev.status); return 1; }
    say("watching %s -- %s\nchange settings in the original app; type a label + Enter for a marker; Ctrl+C quits.\n\n",
        dev.product_string, dev.status);
    memcpy(c0, dev.cfg_blob, PR_CFG_LEN);
    if (hid_get_feature(&dev, PR_REPID_KEYS, k0, PR_FEAT_KEYS) == 0) have_k = 1;
    stamp(); say("baseline captured (config %d bytes, key table %s)\n", PR_CFG_LEN, have_k ? "ok" : "unavailable");

    for (;;) {
        Sleep(200);
        while (_kbhit()) {
            int ch = _getch();
            if (ch == '\r') { line[ll] = '\0'; stamp(); say("MARK: %s\n", line); ll = 0; }
            else if (ll < 60) { line[ll++] = (char)ch; }
        }
        if (hid_read_config(&dev) == 0) {
            diff("config(report 4)", c0, dev.cfg_blob, PR_CFG_LEN);
            memcpy(c0, dev.cfg_blob, PR_CFG_LEN);
        }
        if (++tick % 5 == 0 && hid_get_feature(&dev, PR_REPID_KEYS, kt, PR_FEAT_KEYS) == 0) {
            /* movement noise: accept a byte only if two reads agree */
            if (hid_get_feature(&dev, PR_REPID_KEYS, k2, PR_FEAT_KEYS) == 0) {
                int q;
                for (q = 0; q < PR_FEAT_KEYS; q++)
                    if (kt[q] != k2[q]) kt[q] = have_k ? k0[q] : k2[q];
                if (have_k) diff("keys(report 6)", k0, kt, PR_FEAT_KEYS - 1);
                memcpy(k0, kt, PR_FEAT_KEYS);
                have_k = 1;
            }
        }
    }
}

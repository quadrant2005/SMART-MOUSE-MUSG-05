/* musgdump -- READ-ONLY backup of everything the MUSG-05 exposes over its
 * vendor HID reports (C89).  Nothing is ever written to the mouse.
 *
 * Creates a folder  musg05_backup_YYYYMMDD_HHMMSS  next to the exe holding:
 *   config_report4.bin     154-byte config blob (0x99 data bytes), majority-voted
 *   keytable_report6.bin   key/macro table (1151 data bytes), majority-voted
 *   raw_config_N.bin       every individual raw read of report 4
 *   raw_keytable_N.bin     every individual raw read of report 6
 *   dump.txt               hex dumps + a list of bytes that varied between reads
 *   info.txt               device strings, IDs, report lengths
 * Keep the mouse STILL and close the original app while it runs.            */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "oemdrv.h"
#include "protocol.h"

#define NCFG  15
#define NKEY  21
#define KLEN  (PR_FEAT_KEYS - 1)

static FILE *g_txt;
static char  g_dir[MAX_PATH];

static void out(const char *fmt, ...)
{
    char b[512];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(b, sizeof(b) - 1, fmt, ap);
    va_end(ap);
    b[sizeof(b) - 1] = '\0';
    fputs(b, stdout);
    if (g_txt) fputs(b, g_txt);
}

static void save_bin(const char *name, const unsigned char *d, int n)
{
    char p[MAX_PATH * 2];
    FILE *f;
    _snprintf(p, sizeof(p), "%s\\%s", g_dir, name);
    p[sizeof(p) - 1] = '\0';
    f = fopen(p, "wb");
    if (f) { fwrite(d, 1, (size_t)n, f); fclose(f); }
}

static void hexdump(const unsigned char *d, int n)
{
    int i, j;
    for (i = 0; i < n; i += 16) {
        out("%04X  ", i);
        for (j = 0; j < 16; j++) {
            if (i + j < n) out("%02x ", d[i + j]); else out("   ");
            if (j == 7) out(" ");
        }
        out(" |");
        for (j = 0; j < 16 && i + j < n; j++) out("%c", (d[i + j] >= 32 && d[i + j] < 127) ? d[i + j] : '.');
        out("|\n");
    }
}

/* majority vote per byte over n reads of len bytes; reports noisy bytes */
static void vote(unsigned char *reads, int n, int len, unsigned char *res, const char *label)
{
    int i, j, k, noisy = 0;
    for (i = 0; i < len; i++) {
        int best = 0, bestc = 0, distinct = 0;
        for (j = 0; j < n; j++) {
            int c = 0;
            for (k = 0; k < n; k++) if (reads[k * len + i] == reads[j * len + i]) c++;
            if (c > bestc) { bestc = c; best = reads[j * len + i]; }
        }
        res[i] = (unsigned char)best;
        for (j = 0; j < n; j++) if (reads[j * len + i] != best) distinct++;
        if (distinct) {
            if (!noisy) out("\n%s: bytes that differed between reads (offset: voted value, reads that disagreed):\n", label);
            out("  0x%03X: %02x  (%d of %d reads differed)\n", i, best, distinct, n);
            noisy++;
        }
    }
    out("%s: %d byte(s) varied between reads%s\n", label, noisy, noisy ? " (movement noise - the voted value is used)" : "");
}

int main(void)
{
    DevState dev;
    AppCfg cfg;
    SYSTEMTIME t;
    static unsigned char creads[NCFG][PR_CFG_LEN];
    static unsigned char kreads[NKEY][KLEN];
    static unsigned char kbuf[PR_FEAT_KEYS];
    unsigned char cvote[PR_CFG_LEN], kvote[KLEN];
    char p[MAX_PATH * 2];
    int i, nc = 0, nk = 0, rc = 0;

    memset(&cfg, 0, sizeof(cfg));
    cfg.vid = OEM_VID; cfg.pid = OEM_PID; cfg.sensor = OEM_SENSOR;
    if (hid_open(&dev, &cfg) != 0) {
        printf("Mouse not found: %s\n(Is it plugged in, and is the original app closed?)\n", dev.status);
        printf("Press Enter to exit.\n"); getchar();
        return 1;
    }

    GetLocalTime(&t);
    GetModuleFileNameA(NULL, p, MAX_PATH);
    { char *s = strrchr(p, '\\'); if (s) *s = '\0'; }
    _snprintf(g_dir, sizeof(g_dir), "%s\\musg05_backup_%04d%02d%02d_%02d%02d%02d", p,
              t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    g_dir[sizeof(g_dir) - 1] = '\0';
    CreateDirectoryA(g_dir, NULL);
    _snprintf(p, sizeof(p), "%s\\dump.txt", g_dir);
    p[sizeof(p) - 1] = '\0';
    g_txt = fopen(p, "w");

    out("MUSG-05 read-only backup  %04d-%02d-%02d %02d:%02d:%02d\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    out("Product: %s   status: %s\n", dev.product_string, dev.status);
    out("Report lengths: config=%u keys=%u rate=%u events=%u\n", (unsigned)dev.len_cfg, (unsigned)dev.len_keys,
        (unsigned)dev.len_rate, (unsigned)dev.len_evt);
    out("KEEP THE MOUSE STILL while this runs (about 10 seconds).\n\n");

    /* ---- report 4: config ---- */
    for (i = 0; i < NCFG; i++) {
        unsigned char b[PR_FEAT_MAX];
        memset(b, 0, sizeof(b));
        b[0] = PR_REPID_CONFIG;
        if (hid_get_feature(&dev, PR_REPID_CONFIG, b, PR_CFG_LEN + 1) == 0) {
            char nm[40];
            memcpy(creads[nc], b + 1, PR_CFG_LEN);
            _snprintf(nm, sizeof(nm), "raw_config_%02d.bin", nc + 1);
            save_bin(nm, creads[nc], PR_CFG_LEN);
            nc++;
        }
        Sleep(40);
    }
    out("Config (report 4): %d of %d reads succeeded\n", nc, NCFG);
    if (nc >= 3) {
        vote(&creads[0][0], nc, PR_CFG_LEN, cvote, "config");
        save_bin("config_report4.bin", cvote, PR_CFG_LEN);
        out("\n==== config_report4.bin (%d bytes) ====\n", PR_CFG_LEN);
        hexdump(cvote, PR_CFG_LEN);
        out("Marker at 0x93: %c%c%c%c%c%c  (should read SKC922)\n", cvote[0x93], cvote[0x94], cvote[0x95], cvote[0x96], cvote[0x97], cvote[0x98]);
    } else { out("!! could not read enough config reports\n"); rc = 2; }

    /* ---- report 6: key / macro table ---- */
    for (i = 0; i < NKEY; i++) {
        memset(kbuf, 0, sizeof(kbuf));
        if (hid_get_feature(&dev, PR_REPID_KEYS, kbuf, PR_FEAT_KEYS) == 0) {
            char nm[40];
            memcpy(kreads[nk], kbuf + 1, KLEN);
            _snprintf(nm, sizeof(nm), "raw_keytable_%02d.bin", nk + 1);
            save_bin(nm, kreads[nk], KLEN);
            nk++;
        }
        Sleep(150);                     /* this report is read intermittently */
    }
    out("\nKey table (report 6): %d of %d reads succeeded\n", nk, NKEY);
    if (nk >= 3) {
        vote(&kreads[0][0], nk, KLEN, kvote, "keytable");
        save_bin("keytable_report6.bin", kvote, KLEN);
        out("\n==== keytable_report6.bin (%d bytes) ====\n", KLEN);
        hexdump(kvote, KLEN);
    } else { out("!! could not read enough key-table reports\n"); rc = rc ? rc : 3; }

    /* ---- info ---- */
    {
        char s[128]; int k;
        out("\n==== device strings ====\n");
        for (k = 1; k <= 3; k++) {
            s[0] = '\0';
            if (hid_get_string(&dev, (unsigned short)k, s, sizeof(s)) == 0) out("string %d: %s\n", k, s);
        }
        out("VID/PID: %04x/%04x\n", cfg.vid, cfg.pid);
    }

    out("\nSaved to: %s\n", g_dir);
    out("%s\n", rc ? "FINISHED WITH PROBLEMS - see messages above." : "Backup complete.");
    if (g_txt) fclose(g_txt);
    hid_close(&dev);
    printf("\nPress Enter to exit.\n");
    getchar();
    return rc;
}

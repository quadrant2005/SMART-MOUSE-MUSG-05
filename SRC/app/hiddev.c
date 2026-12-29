/* ============================================================================
 * hiddev.c -- HID device layer for the OemDrv clone  (C89, MSVC 2010)
 *
 * REWRITTEN to follow what the ORIGINAL Lowerdev.dll / OemDrv.exe actually do
 * (see protocol.h for the evidence):
 *
 *   1. enumerate every HID interface (SetupAPI),
 *   2. keep those whose device path contains "vid_258a&pid_0017",
 *   3. open each, read HidP_GetCaps,
 *   4. keep the VENDOR collections (UsagePage 0xFF00, Usage 1) and tell them
 *      apart by report size:  CONFIG 0x9A / RATE 9 / KEYS 0x480 / EVENTS in=5,
 *   5. handshake: GetFeature(report 4) and check the "SKC922" marker.
 *
 * The earlier clone opened the FIRST interface with a matching VID/PID.  That
 * is the plain mouse (or keyboard) collection, which Windows reserves for
 * itself, and it also used feature buffers of the wrong length -- either of
 * which makes every HidD_SetFeature/GetFeature call fail.
 *
 * HID.DLL functions used: HidD_GetAttributes, HidD_GetFeature,
 *   HidD_SetFeature, HidD_SetOutputReport, HidD_GetProductString,
 *   HidD_GetPreparsedData, HidD_FreePreparsedData, HidP_GetCaps.
 * ==========================================================================*/

#include <windows.h>
#include "oemdrv.h"
#include "protocol.h"

#include <setupapi.h>
#include <initguid.h>
#include <hidsdi.h>
#include <hidpi.h>

#pragma comment(lib, "hid.lib")
#pragma comment(lib, "setupapi.lib")

/* HID interface class GUID, obtained from Windows via HidD_GetHidGuid()
 * (the real value is {4D1E55B2-F16F-11CF-88CB-001111000030}; the old clone
 * had a wrong hand-typed GUID, so it enumerated nothing).                    */
static GUID PR_HID_CLASS_GUID;

#define PR_RETRIES      3        /* original: 3 tries ...                     */
#define PR_RETRY_MS     100      /* ... 100 ms apart                          */

/* ---- small helpers -------------------------------------------------------- */

/* case-insensitive "does path contain needle" (ASCII needle, wide path)      */
static int wpath_contains(const WCHAR *path, const char *needle)
{
    size_t nlen = strlen(needle);
    size_t plen = wcslen(path);
    size_t i, j;

    if (nlen == 0 || plen < nlen) return 0;
    for (i = 0; i + nlen <= plen; i++) {
        for (j = 0; j < nlen; j++) {
            WCHAR a = path[i + j];
            char  b = needle[j];
            if (a >= L'A' && a <= L'Z') a = (WCHAR)(a - L'A' + L'a');
            if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
            if (a != (WCHAR)(unsigned char)b) break;
        }
        if (j == nlen) return 1;
    }
    return 0;
}

static void set_status(DevState *dev, const char *msg)
{
    size_t n = strlen(msg);
    if (n >= sizeof(dev->status)) n = sizeof(dev->status) - 1;
    memcpy(dev->status, msg, n);
    dev->status[n] = '\0';
}

/* Open one HID path.  R/W first; if Windows refuses (exclusive collection) fall
 * back to a zero-access handle, which is still good for feature reports.     */
static HANDLE open_path(const WCHAR *path)
{
    HANDLE h = CreateFileW(path, GENERIC_READ | GENERIC_WRITE,
                           FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        h = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                        NULL, OPEN_EXISTING, 0, NULL);
    }
    return h;
}

/* ---- raw channel access (always exact collection length) ------------------ */

/* GetFeature on one channel.  out receives the DATA bytes (report id stripped),
 * data_len bytes.  Retries like the original GetCommand.                     */
static int chan_get(void *h, unsigned short flen, unsigned char rep_id,
                    unsigned char *out, int data_len)
{
    unsigned char tmp[PR_FEAT_MAX];
    int tries;

    if (h == NULL || flen < 2 || flen > PR_FEAT_MAX) return -1;
    if (data_len < 0 || data_len > (int)flen - 1) return -1;

    for (tries = 0; tries < PR_RETRIES; tries++) {
        memset(tmp, 0, flen);
        tmp[0] = rep_id;
        if (HidD_GetFeature((HANDLE)h, tmp, (ULONG)flen)) {
            if (out != NULL && data_len > 0) memcpy(out, tmp + 1, (size_t)data_len);
            return 0;
        }
        Sleep(PR_RETRY_MS);
    }
    return -1;
}

/* SetFeature on one channel.  data is data_len bytes (no report id); the rest of
 * the exact-length report is zero padded.                                    */
static int chan_set(void *h, unsigned short flen, unsigned char rep_id,
                    const unsigned char *data, int data_len)
{
    unsigned char tmp[PR_FEAT_MAX];
    int tries;

    if (h == NULL || flen < 2 || flen > PR_FEAT_MAX) return -1;
    if (data_len < 0 || data_len > (int)flen - 1) return -1;

    memset(tmp, 0, flen);
    tmp[0] = rep_id;
    if (data != NULL && data_len > 0) memcpy(tmp + 1, data, (size_t)data_len);

    for (tries = 0; tries < PR_RETRIES; tries++) {
        if (HidD_SetFeature((HANDLE)h, tmp, (ULONG)flen)) return 0;
        Sleep(PR_RETRY_MS);
    }
    return -1;
}

/* ---- find + open ---------------------------------------------------------- */

static void close_all(DevState *dev)
{
    if (dev->h_cfg)  CloseHandle((HANDLE)dev->h_cfg);
    if (dev->h_rate) CloseHandle((HANDLE)dev->h_rate);
    if (dev->h_keys) CloseHandle((HANDLE)dev->h_keys);
    if (dev->h_evt)  CloseHandle((HANDLE)dev->h_evt);
    dev->h_cfg = dev->h_rate = dev->h_keys = dev->h_evt = NULL;
    dev->h_device = NULL;
}

/* Enumerate, classify and keep the vendor collections, then handshake.
 * Returns 0 when the CONFIG collection is open AND the handshake passed
 * (dev->found = 1).  Returns -1 otherwise; dev->status says why.  If only the
 * handshake failed the channels stay open (dev->found = 0) so a diagnostic can
 * still read them; call hid_close() when done.                               */
int hid_open(DevState *dev, const AppCfg *cfg)
{
    HDEVINFO sp;
    DWORD    idx;
    char     needle[40];
    int      n_match = 0, n_vendor = 0;
    char     msg[160];

    if (dev == NULL || cfg == NULL) return -1;
    memset(dev, 0, sizeof(*dev));
    HidD_GetHidGuid(&PR_HID_CLASS_GUID);

    snprintf(needle, sizeof(needle), "vid_%04x&pid_%04x",
             (unsigned)(cfg->vid & 0xFFFF), (unsigned)(cfg->pid & 0xFFFF));
    needle[sizeof(needle) - 1] = '\0';

    sp = SetupDiGetClassDevsW((const GUID *)&PR_HID_CLASS_GUID, NULL, NULL,
                              DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (sp == INVALID_HANDLE_VALUE) {
        set_status(dev, "SetupDiGetClassDevs failed");
        return -1;
    }

    for (idx = 0; ; idx++) {
        SP_DEVICE_INTERFACE_DATA intf;
        PSP_DEVICE_INTERFACE_DETAIL_DATA_W dtd;
        DWORD req = 0;
        HANDLE h;
        PHIDP_PREPARSED_DATA pp = NULL;
        HIDP_CAPS caps;
        int keep = 0;

        memset(&intf, 0, sizeof(intf));
        intf.cbSize = sizeof(SP_DEVICE_INTERFACE_DATA);
        if (!SetupDiEnumDeviceInterfaces(sp, NULL,
                (const GUID *)&PR_HID_CLASS_GUID, idx, &intf)) break;

        SetupDiGetDeviceInterfaceDetailW(sp, &intf, NULL, 0, &req, NULL);
        if (req == 0) continue;
        dtd = (PSP_DEVICE_INTERFACE_DETAIL_DATA_W)malloc(req);
        if (dtd == NULL) continue;
        dtd->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);

        if (!SetupDiGetDeviceInterfaceDetailW(sp, &intf, dtd, req, NULL, NULL) ||
            !wpath_contains(dtd->DevicePath, needle)) {
            free(dtd);
            continue;
        }
        n_match++;

        h = open_path(dtd->DevicePath);
        free(dtd);
        if (h == INVALID_HANDLE_VALUE) continue;

        memset(&caps, 0, sizeof(caps));
        if (HidD_GetPreparsedData(h, &pp)) {
            if (HidP_GetCaps(pp, &caps) == HIDP_STATUS_SUCCESS &&
                caps.UsagePage == PR_USAGE_PAGE && caps.Usage == PR_USAGE) {
                n_vendor++;
                if (caps.FeatureReportByteLength == PR_FEAT_CONFIG && !dev->h_cfg) {
                    dev->h_cfg = h;  dev->len_cfg = caps.FeatureReportByteLength;  keep = 1;
                } else if (caps.FeatureReportByteLength == PR_FEAT_RATE && !dev->h_rate) {
                    dev->h_rate = h; dev->len_rate = caps.FeatureReportByteLength; keep = 1;
                } else if (caps.FeatureReportByteLength == PR_FEAT_KEYS && !dev->h_keys) {
                    dev->h_keys = h; dev->len_keys = caps.FeatureReportByteLength; keep = 1;
                } else if (caps.InputReportByteLength == PR_IN_EVENTS && !dev->h_evt) {
                    dev->h_evt = h;  dev->len_evt = caps.InputReportByteLength;    keep = 1;
                }
            }
            HidD_FreePreparsedData(pp);
        }
        if (!keep) CloseHandle(h);
    }
    SetupDiDestroyDeviceInfoList(sp);

    if (n_match == 0) {
        set_status(dev, "mouse not found (no HID interface matches VID/PID)");
        return -1;
    }
    if (dev->h_cfg == NULL) {
        snprintf(msg, sizeof(msg),
                 "found %d HID interfaces but no usable config collection "
                 "(%d vendor 0xFF00/1) - run hidprobe.exe", n_match, n_vendor);
        msg[sizeof(msg) - 1] = '\0';
        set_status(dev, msg);
        close_all(dev);
        return -1;
    }
    dev->h_device = dev->h_cfg;
    dev->prod_vid = (unsigned short)cfg->vid;
    dev->prod_pid = (unsigned short)cfg->pid;

    /* identity (best effort) */
    {
        HIDD_ATTRIBUTES attrs;
        WCHAR wbuf[64];
        int k;
        memset(&attrs, 0, sizeof(attrs));
        attrs.Size = sizeof(HIDD_ATTRIBUTES);
        if (HidD_GetAttributes((HANDLE)dev->h_cfg, &attrs)) {
            dev->prod_vid = attrs.VendorID;
            dev->prod_pid = attrs.ProductID;
        }
        dev->product_string[0] = '\0';
        memset(wbuf, 0, sizeof(wbuf));
        if (HidD_GetProductString((HANDLE)dev->h_cfg, wbuf, sizeof(wbuf))) {
            for (k = 0; k < 63 && wbuf[k]; k++) {
                if (wbuf[k] < 32 || wbuf[k] > 126) break;
                dev->product_string[k] = (char)wbuf[k];
            }
            dev->product_string[k] = '\0';
        }
    }

    /* handshake: read report 4 and check the marker string                   */
    if (hid_read_config(dev) != 0) {
        set_status(dev, "opened config collection but GetFeature(report 4) failed");
        dev->found = 0;
        return -1;
    }
    if (memcmp(dev->cfg_blob + PR_CFG_OFF_PSD, PR_PSD, PR_PSD_LEN) != 0) {
        set_status(dev, "handshake: PSD marker (SKC922) not found - "
                        "writes disabled, see hidprobe.exe output");
        dev->found = 0;
        return -1;
    }
    if (dev->sensor_nibble != PR_SENSOR_NIBBLE_7350) {
        snprintf(msg, sizeof(msg),
                 "handshake: unexpected sensor nibble 0x%X (want 0x%X) - "
                 "writes disabled", dev->sensor_nibble, PR_SENSOR_NIBBLE_7350);
        msg[sizeof(msg) - 1] = '\0';
        set_status(dev, msg);
        dev->found = 0;
        return -1;
    }

    dev->found = 1;
    snprintf(msg, sizeof(msg),
             "online: cfg=%s rate=%s keys=%s events=%s",
             dev->h_cfg  ? "ok" : "-", dev->h_rate ? "ok" : "-",
             dev->h_keys ? "ok" : "-", dev->h_evt  ? "ok" : "-");
    msg[sizeof(msg) - 1] = '\0';
    set_status(dev, msg);
    return 0;
}

void hid_close(DevState *dev)
{
    if (!dev) return;
    close_all(dev);
    dev->found = 0;
    dev->cfg_valid = 0;
}


/* ---- generic feature access (routed by report id) ------------------------- */

static void *route(const DevState *d, unsigned char rep_id, unsigned short *flen)
{
    switch (rep_id) {
    case PR_REPID_CONFIG: *flen = d->len_cfg;  return d->h_cfg;
    case PR_REPID_RATE:   *flen = d->len_rate; return d->h_rate;
    case PR_REPID_KEYS:   *flen = d->len_keys; return d->h_keys;
    default:              *flen = 0;           return NULL;
    }
}

/* buf[0] = report id.  On success buf[1..len-1] holds the data bytes.       */
int hid_get_feature(const DevState *d, unsigned char rep_id,
                    unsigned char *buf, int len)
{
    unsigned short flen;
    void *h;

    if (d == NULL || buf == NULL || len < 2) return -1;
    h = route(d, rep_id, &flen);
    if (h == NULL) return -1;
    buf[0] = rep_id;
    return chan_get(h, flen, rep_id, buf + 1, len - 1);
}

/* buf[0] is ignored (the report id argument wins); buf[1..len-1] = data.
 * Reports 4 and 6 are refused: a short caller buffer would zero-pad and wipe
 * the rest of the blob.  Use hid_write_config() for report 4.               */
int hid_set_feature(const DevState *d, unsigned char rep_id,
                    const unsigned char *buf, int len)
{
    unsigned short flen;
    void *h;

    if (d == NULL || buf == NULL || len < 2) return -1;
    if (d->found != 1) return -1;
    if (rep_id == PR_REPID_CONFIG || rep_id == PR_REPID_KEYS) return -1;
    h = route(d, rep_id, &flen);
    if (h == NULL) return -1;
    return chan_set(h, flen, rep_id, buf + 1, len - 1);
}

int hid_output_report(DevState *dev, unsigned char *buf, int len)
{
    /* the original has SetOutputReport but never uses it for settings */
    if (dev == NULL || dev->h_evt == NULL || buf == NULL || len <= 0) return -1;
    return HidD_SetOutputReport((HANDLE)dev->h_evt, buf, (ULONG)len) ? 0 : -1;
}


/* ---- identity helpers ----------------------------------------------------- */

int hid_get_product_id(const DevState *d, unsigned short *vid_out,
                       unsigned short *pid_out)
{
    if (d == NULL || d->h_cfg == NULL || vid_out == NULL || pid_out == NULL)
        return -1;
    *vid_out = d->prod_vid;
    *pid_out = d->prod_pid;
    return 0;
}

int hid_get_string(const DevState *d, unsigned short index, char *out, int out_len)
{
    int k;
    (void)index;
    if (d == NULL || out == NULL || out_len <= 0) return -1;
    for (k = 0; k < out_len - 1 && d->product_string[k]; k++)
        out[k] = d->product_string[k];
    out[k] = '\0';
    return 0;
}


/* ---- config blob (report 4) ----------------------------------------------- */

/* A real MUSG-05 returns report 4 with some bytes occasionally overwritten by
 * live mouse-movement data (00/fe/ff blips, even inside the SKC922 marker)
 * while the mouse is moving.  So take PR_READ_VOTES reads and keep, per byte,
 * the value that occurs most often.  Hold the mouse still when writing.      */
#define PR_READ_VOTES 7

int hid_read_config(DevState *dev)
{
    unsigned char r[PR_READ_VOTES][PR_CFG_LEN];
    int n = 0, i, j, k;

    if (dev == NULL || dev->h_cfg == NULL) return -1;
    for (k = 0; k < PR_READ_VOTES; k++) {
        if (chan_get(dev->h_cfg, dev->len_cfg, PR_REPID_CONFIG, r[n], PR_CFG_LEN) == 0) n++;
        Sleep(10);
    }
    if (n < 3) { dev->cfg_valid = 0; return -1; }

    for (i = 0; i < PR_CFG_LEN; i++) {
        int best = 0, bestc = 0;
        for (j = 0; j < n; j++) {
            int c = 0;
            for (k = 0; k < n; k++) if (r[k][i] == r[j][i]) c++;
            if (c > bestc) { bestc = c; best = r[j][i]; }
        }
        dev->cfg_blob[i] = (unsigned char)best;
    }
    dev->cfg_valid     = 1;
    dev->sensor_nibble = (dev->cfg_blob[PR_CFG_OFF_SENSOR] >> 4) & 0x0F;
    dev->rate_code     = (dev->cfg_blob[PR_CFG_OFF_RATE]   >> 4) & 0x0F;
    return 0;
}

/* Writes dev->cfg_blob back as report 4.  Always call hid_read_config() first
 * and change only bytes you understand: the blob is the mouse's entire
 * configuration.                                                            */
int hid_write_config(DevState *dev)
{
    if (dev == NULL || dev->found != 1 || !dev->cfg_valid) return -1;
    if (memcmp(dev->cfg_blob + PR_CFG_OFF_PSD, PR_PSD, PR_PSD_LEN) != 0) return -1;
    return chan_set(dev->h_cfg, dev->len_cfg, PR_REPID_CONFIG,
                    dev->cfg_blob, PR_CFG_LEN);
}


/* Write the whole key table (report 6, 1151 data bytes).  Refused unless the
 * trailing SKC922 marker is intact -- the table is the mouse's entire key and
 * macro memory, so callers must pass a fresh clean read with only known bytes
 * patched.                                                                  */
int hid_write_keys(DevState *dev, const unsigned char *data, int len)
{
    if (dev == NULL || dev->found != 1 || dev->h_keys == NULL || data == NULL) return -1;
    if (len != (int)dev->len_keys - 1) return -1;
    if (memcmp(data + 0x479, "SKC922", 6) != 0) return -1;
    return chan_set(dev->h_keys, dev->len_keys, PR_REPID_KEYS, data, len);
}

/* ---- polling rate --------------------------------------------------------- */

int hid_rate_to_code(int hz)
{
    switch (hz) {
    case 125:  case 0x125:  return PR_RATE_CODE_125;
    case 250:  case 0x250:  return PR_RATE_CODE_250;
    case 500:  case 0x500:  return PR_RATE_CODE_500;
    case 1000: case 0x1000: return PR_RATE_CODE_1000;
    default:                return 0;
    }
}

int hid_code_to_rate(int code)
{
    switch (code) {
    case PR_RATE_CODE_125:  return 125;
    case PR_RATE_CODE_250:  return 250;
    case PR_RATE_CODE_500:  return 500;
    case PR_RATE_CODE_1000: return 1000;
    default:                return 0;
    }
}

int hid_get_rate_report(const DevState *dev, unsigned char out8[8])
{
    if (dev == NULL || out8 == NULL || dev->h_rate == NULL) return -1;
    return chan_get(dev->h_rate, dev->len_rate, PR_REPID_RATE, out8, PR_RATE_DATA_LEN);
}

/* Set the polling rate.  The probe of a real MUSG-05 showed there is NO 9-byte
 * "rate" collection; the rate lives in the config blob: data[7] high nibble =
 * code 1..4 (blob read from the mouse showed 0x4C = 1000 Hz).  The original's
 * apply routine does exactly this (and 0xF0 nibble masking) before writing
 * report 4.  Read-modify-write: only that nibble changes.  slot is ignored.   */
int hid_set_rate(DevState *dev, int slot, int hz)
{
    int code = hid_rate_to_code(hz);
    (void)slot;

    if (dev == NULL || dev->found != 1 || code == 0) return -1;
    if (hid_read_config(dev) != 0) return -1;
    dev->cfg_blob[PR_CFG_OFF_RATE] =
        (unsigned char)((dev->cfg_blob[PR_CFG_OFF_RATE] & 0x0F) | (code << 4));
    if (hid_write_config(dev) != 0) return -1;
    return 0;
}


/* ---- LED effect (see protocol.h) ---------------------------------------- */
int hid_get_led(const DevState *dev, int *effect, int *param, int *blink)
{
    if (dev == NULL || !dev->cfg_valid) return -1;
    if (effect) *effect = dev->cfg_blob[PR_CFG_OFF_LEDMODE] & 0x0F;
    if (param)  *param  = (dev->cfg_blob[PR_CFG_OFF_LED] >> 4) & 0x0F;
    if (blink)  *blink  = ((dev->cfg_blob[PR_CFG_OFF_LEDMODE] >> 4) & 0x0F) == 4;
    return 0;
}

int hid_patch_led(DevState *dev, int effect, int param, int blink)
{
    unsigned char *c;
    int lo;
    if (dev == NULL || !dev->cfg_valid) return -1;
    if (effect == PR_LED_STEADY)      { if (param < 1 || param > 10) return -1; }
    else if (effect == PR_LED_BREATH) { if (param < 1 || param > 5)  return -1; }
    else if (effect == PR_LED_NEON)   { if (param < 4 || param > 15) return -1; }
    else return -1;
    c  = dev->cfg_blob;
    lo = (effect == PR_LED_NEON) ? 0 : 2;          /* as observed in the original app */
    c[PR_CFG_OFF_LEDMODE] = (unsigned char)((((c[PR_CFG_OFF_LEDMODE] >> 4) & 0x0F) << 4) | effect);
    if (blink != -1) {
        int was = ((c[PR_CFG_OFF_LEDMODE] >> 4) & 0x0F) == 4;
        if (blink && !was) {
            c[PR_CFG_OFF_LEDMODE] = (unsigned char)(0x40 | effect);
            if (c[PR_CFG_OFF_BLINKHZ] == 0) c[PR_CFG_OFF_BLINKHZ] = 1;
            if (c[PR_CFG_OFF_BLINKN]  == 0) c[PR_CFG_OFF_BLINKN]  = 3;
        } else if (!blink && was) {
            c[PR_CFG_OFF_LEDMODE] = (unsigned char)(0x20 | effect);
            c[PR_CFG_OFF_BLINKHZ] = 0;
            c[PR_CFG_OFF_BLINKN]  = 0;
        }
    }
    c[PR_CFG_OFF_LED] = (unsigned char)((param << 4) | lo);
    return 0;
}

/* steady brightness helper (musgtool) */
int hid_set_led_level(DevState *dev, int level)
{
    if (dev == NULL || dev->found != 1) return -1;
    if (hid_read_config(dev) != 0) return -1;
    if (hid_patch_led(dev, PR_LED_STEADY, level, -1) != 0) return -1;
    return hid_write_config(dev);
}

int hid_get_led_level(const DevState *dev)
{
    int e, p;
    if (hid_get_led(dev, &e, &p, NULL) != 0 || e != PR_LED_STEADY) return -1;
    return p;
}


/* ---- legacy entry points of the guessed protocol -------------------------- */
/* These used invented report ids/layouts.  They now send NOTHING and report
 * failure so the UI keeps working offline-style, until the real wire format of
 * DPI / RGB / key records is decoded (see README_DEV.md section 9).         */

int hid_set_key_report(DevState *dev, int key_idx, const unsigned int *fields)
{ (void)dev; (void)key_idx; (void)fields; return -1; }

int hid_get_key_report(const DevState *dev, int key_idx, unsigned int *fields)
{ (void)dev; (void)key_idx; (void)fields; return -1; }

int hid_set_dpi_stage(DevState *dev, int stage)
{ (void)dev; (void)stage; return -1; }

int hid_set_rgb_mode(DevState *dev, int mode)
{ (void)dev; (void)mode; return -1; }

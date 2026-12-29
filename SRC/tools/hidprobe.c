/* ============================================================================
 * hidprobe.c -- READ-ONLY diagnostic for the MUSG-05 (VID 258A PID 0017)
 *
 * Replaces the old path-guessing probe.  It does what the original driver's
 * Lowerdev.dll does: enumerates every HID interface of the mouse, prints its
 * capabilities, and on the vendor collections (UsagePage 0xFF00) issues
 * HidD_GetFeature only -- it never writes anything to the mouse.
 *
 * Output goes to the console AND to hidprobe_out.txt (next to where you run it).
 * Send/keep that file: it tells us whether the decoded protocol is right and
 * contains the mouse's real config blob, which is what the DPI / RGB / key
 * field maps are decoded from.
 *
 * Build:  probe.bat      (C89, MSVC 2010, Win10 SDK 17763 headers)
 * ==========================================================================*/

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <setupapi.h>
#include <initguid.h>
#include <hidsdi.h>
#include <hidpi.h>

#pragma comment(lib, "hid.lib")
#pragma comment(lib, "setupapi.lib")

#define WANT_VID 0x258A
#define WANT_PID 0x0017

static GUID HID_GUID;   /* filled from HidD_GetHidGuid() in main */

static FILE *g_out = NULL;

static void say(const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = '\0';
    fputs(buf, stdout);
    if (g_out) fputs(buf, g_out);
}

static void hexdump(const unsigned char *p, int n)
{
    int i, j;
    for (i = 0; i < n; i += 16) {
        say("      %04x: ", i);
        for (j = 0; j < 16; j++) {
            if (i + j < n) say("%02x ", p[i + j]);
            else           say("   ");
        }
        say(" |");
        for (j = 0; j < 16 && i + j < n; j++)
            say("%c", (p[i + j] >= 32 && p[i + j] < 127) ? p[i + j] : '.');
        say("|\n");
    }
}

static int wcontains_nocase(const WCHAR *path, const char *needle)
{
    size_t nlen = strlen(needle), plen = wcslen(path), i, j;
    for (i = 0; i + nlen <= plen; i++) {
        for (j = 0; j < nlen; j++) {
            WCHAR a = path[i + j];
            char  b = needle[j];
            if (a >= L'A' && a <= L'Z') a = (WCHAR)(a - L'A' + L'a');
            if (a != (WCHAR)(unsigned char)b) break;
        }
        if (j == nlen) return 1;
    }
    return 0;
}

/* GetFeature of one report id with the collection's exact feature length */
static int try_feature(HANDLE h, unsigned short flen, unsigned char id, int quiet)
{
    unsigned char *buf = (unsigned char *)malloc(flen);
    BOOL ok;
    DWORD err;
    int rc = 0;

    if (!buf) return 0;
    memset(buf, 0, flen);
    ok = FALSE; err = 0;
    {
        int tries;
        for (tries = 0; tries < 3 && !ok; tries++) {   /* original: 3 x 100 ms */
            memset(buf, 0, flen);
            buf[0] = id;
            ok = HidD_GetFeature(h, buf, flen);
            err = GetLastError();
            if (!ok) Sleep(100);
        }
    }
    if (ok) {
        say("    GetFeature(report 0x%02x, %u bytes): OK\n", id, (unsigned)flen);
        hexdump(buf, flen);
        rc = 1;
        if (id == 0x04 && flen == 0x9A) {
            /* decode what we believe we know (data offsets exclude id byte) */
            say("    -- decode of report 4 (offsets exclude the id byte) --\n");
            say("       PSD marker @0x93 : %.6s  (expect SKC922)\n", (const char *)buf + 1 + 0x93);
            say("       sensor nibble@0x47: 0x%X  (expect 0xC for 0x7350)\n", (buf[1 + 0x47] >> 4) & 0xF);
            say("       rate code    @0x07: %u  (1=125 2=250 3=500 4=1000 Hz)\n", (buf[1 + 0x07] >> 4) & 0xF);
        }
        if (id == 0x08 && flen == 9) {
            say("    -- report 8: slot=%u rateCodes(slot1..3)=%u,%u,%u --\n",
                buf[1], buf[2], buf[3], buf[4]);
        }
    } else if (!quiet) {
        say("    GetFeature(report 0x%02x, %u bytes): FAIL err=%lu\n", id, (unsigned)flen, err);
    }
    free(buf);
    return rc;
}

int main(void)
{
    HDEVINFO sp;
    DWORD idx;
    int matched = 0;
    char needle[40];

    HidD_GetHidGuid(&HID_GUID);
    g_out = fopen("hidprobe_out.txt", "w");
    sprintf(needle, "vid_%04x&pid_%04x", WANT_VID, WANT_PID);
    say("hidprobe - MUSG-05 read-only HID diagnostic\n");
    say("looking for device paths containing \"%s\"\n\n", needle);

    sp = SetupDiGetClassDevsW(&HID_GUID, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (sp == INVALID_HANDLE_VALUE) {
        say("SetupDiGetClassDevs failed, err=%lu\n", GetLastError());
        return 1;
    }

    for (idx = 0; ; idx++) {
        SP_DEVICE_INTERFACE_DATA intf;
        PSP_DEVICE_INTERFACE_DETAIL_DATA_W dtd;
        DWORD req = 0;
        HANDLE h;
        const char *how = "R/W";
        PHIDP_PREPARSED_DATA pp = NULL;
        HIDP_CAPS caps;
        HIDD_ATTRIBUTES at;
        WCHAR name[128];
        int vendor;

        memset(&intf, 0, sizeof(intf));
        intf.cbSize = sizeof(intf);
        if (!SetupDiEnumDeviceInterfaces(sp, NULL, &HID_GUID, idx, &intf)) break;

        SetupDiGetDeviceInterfaceDetailW(sp, &intf, NULL, 0, &req, NULL);
        if (!req) continue;
        dtd = (PSP_DEVICE_INTERFACE_DETAIL_DATA_W)malloc(req);
        if (!dtd) continue;
        dtd->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (!SetupDiGetDeviceInterfaceDetailW(sp, &intf, dtd, req, NULL, NULL) ||
            !wcontains_nocase(dtd->DevicePath, needle)) { free(dtd); continue; }

        matched++;
        say("== interface #%d ==\n", matched);
        say("  path: %ls\n", dtd->DevicePath);

        h = CreateFileW(dtd->DevicePath, GENERIC_READ | GENERIC_WRITE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) {
            say("  open R/W : FAIL err=%lu", GetLastError());
            h = CreateFileW(dtd->DevicePath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            NULL, OPEN_EXISTING, 0, NULL);
            how = "no-access";
            if (h == INVALID_HANDLE_VALUE) { say("   open no-access: FAIL err=%lu\n\n", GetLastError()); free(dtd); continue; }
            say("   -> opened with no-access\n");
        } else {
            say("  open R/W : OK\n");
        }

        memset(&at, 0, sizeof(at)); at.Size = sizeof(at);
        if (HidD_GetAttributes(h, &at))
            say("  VID=%04x PID=%04x VER=%04x\n", at.VendorID, at.ProductID, at.VersionNumber);
        memset(name, 0, sizeof(name));
        if (HidD_GetProductString(h, name, sizeof(name) - 2)) say("  product: %ls\n", name);

        memset(&caps, 0, sizeof(caps));
        vendor = 0;
        if (HidD_GetPreparsedData(h, &pp)) {
            if (HidP_GetCaps(pp, &caps) == HIDP_STATUS_SUCCESS) {
                say("  UsagePage=0x%04x Usage=0x%04x  InputLen=%u OutputLen=%u FeatureLen=%u\n",
                    caps.UsagePage, caps.Usage, caps.InputReportByteLength,
                    caps.OutputReportByteLength, caps.FeatureReportByteLength);
                say("  nInputBtnCaps=%u nInputValCaps=%u nFeatBtnCaps=%u nFeatValCaps=%u\n",
                    caps.NumberInputButtonCaps, caps.NumberInputValueCaps,
                    caps.NumberFeatureButtonCaps, caps.NumberFeatureValueCaps);
                vendor = (caps.UsagePage == 0xFF00 && caps.Usage == 1);
            }
            HidD_FreePreparsedData(pp);
        }

        if (vendor) {
            say("  ** vendor collection (0xFF00/1) -- the kind the original driver uses [%s]\n", how);
            if (caps.FeatureReportByteLength == 0x9A)
                say("  role: CONFIG  (report 4 = config blob)\n");
            else if (caps.FeatureReportByteLength == 9)
                say("  role: RATE    (report 8 = polling rate record)\n");
            else if (caps.FeatureReportByteLength == 0x480)
                say("  role: KEYS    (report 6 = key/macro table)\n");
            else if (caps.InputReportByteLength == 5)
                say("  role: EVENTS  (input reports, 5 bytes)\n");
            else
                say("  role: unknown vendor collection\n");

            if (caps.FeatureReportByteLength >= 2) {
                int id, n = 0;
                say("  scanning feature report ids 0..15 (read only):\n");
                for (id = 0; id <= 15; id++)
                    n += try_feature(h, caps.FeatureReportByteLength, (unsigned char)id, 1);
                if (!n) say("    (no feature report id answered)\n");
            }
        } else {
            say("  (not a vendor collection - ignored, as the original driver does)\n");
        }
        say("\n");
        CloseHandle(h);
        free(dtd);
    }
    SetupDiDestroyDeviceInfoList(sp);

    if (!matched) {
        say("NO HID interface with %s found.\n", needle);
        say("\nlisting ALL HID interfaces on this PC (names only, nothing is read from them):\n");
        sp = SetupDiGetClassDevsW(&HID_GUID, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
        if (sp != INVALID_HANDLE_VALUE) {
            for (idx = 0; ; idx++) {
                SP_DEVICE_INTERFACE_DATA intf;
                PSP_DEVICE_INTERFACE_DETAIL_DATA_W dtd;
                DWORD req = 0;
                memset(&intf, 0, sizeof(intf));
                intf.cbSize = sizeof(intf);
                if (!SetupDiEnumDeviceInterfaces(sp, NULL, &HID_GUID, idx, &intf)) break;
                SetupDiGetDeviceInterfaceDetailW(sp, &intf, NULL, 0, &req, NULL);
                if (!req) continue;
                dtd = (PSP_DEVICE_INTERFACE_DETAIL_DATA_W)malloc(req);
                if (!dtd) continue;
                dtd->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
                if (SetupDiGetDeviceInterfaceDetailW(sp, &intf, dtd, req, NULL, NULL))
                    say("  %ls\n", dtd->DevicePath);
                free(dtd);
            }
            SetupDiDestroyDeviceInfoList(sp);
        }
        say("\nIf your mouse is in this list under a different vid_/pid_, tell me which.\n");
    }
    else
        say("done: %d interface(s) of the mouse listed.\n", matched);
    say("\nresults also written to hidprobe_out.txt\n");
    if (g_out) fclose(g_out);
    return 0;
}

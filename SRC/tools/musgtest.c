/* musgtest -- READ-ONLY diagnostic for the MUSG-05 buttons (C89).
 * Nothing is ever written to the mouse.
 *
 * 1. Reads the key table from the mouse and prints what buttons 1..7 are set to.
 * 2. Watches every button for 30 seconds three independent ways:
 *      - Windows Raw Input (what the clone's status circles use)
 *      - GetAsyncKeyState (what ordinary programs see)
 *      - the mouse's own vendor / media-key reports
 * 3. Prints a verdict for button 3 (the wheel click).
 * Close the original app first.  Press the wheel button several times.      */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "oemdrv.h"
#include "protocol.h"

#define KLEN (PR_FEAT_KEYS - 1)
#define RUN_MS 30000

static int n_l, n_r, n_m, n_x1, n_x2, n_wheel, n_vendor, n_cons, n_kbd;
static int n_mid_raw_dn, n_mid_raw_up;
static int n_mid_async;
static unsigned char kt[KLEN];
static int kt_ok;

static const char *type_name(int t, int b1, char *buf)
{
    switch (t) {
    case 1:
        switch (b1) {
        case 0xf0: return "Left button";   case 0xf1: return "Right button";
        case 0xf2: return "Middle button"; case 0xf3: return "Back";
        case 0xf4: return "Forward";       default: break;
        }
        break;
    case 2: return "Fire key";
    case 3: return "Three click";
    case 4: return (b1 & 0x80) ? "DPI Lock" : (b1 == 0 ? "DPI Loop" : (b1 == 0x20 ? "DPI +" : "DPI -"));
    case 5: return b1 == 1 ? "Disable" : "RGB ON/OFF";
    case 6: return "Key combination";
    case 7: return "Multimedia / app launch";
    default: break;
    }
    sprintf(buf, "type %d", t);
    return buf;
}

static int read_keytable(DevState *dev)
{
    static unsigned char b[PR_FEAT_MAX];
    int tries, n;
    for (tries = 0; tries < 12; tries++) {
        int ok = 1;
        memset(b, 0, sizeof(b));
        if (hid_get_feature(dev, PR_REPID_KEYS, b, PR_FEAT_KEYS) != 0) { Sleep(150); continue; }
        if (memcmp(b + 1 + 0x479, "SKC922", 6) != 0) { Sleep(150); continue; }
        for (n = 1; n <= 7; n++) {
            const unsigned char *e = b + 1 + 0x401 + 4 * (n - 1);
            int t = e[0] >> 4;
            if ((e[0] & 0x0f) != n || t < 1 || t > 7) ok = 0;
        }
        if (ok) { memcpy(kt, b + 1, KLEN); return 1; }
        Sleep(150);
    }
    return 0;
}

static LRESULT CALLBACK WP(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_INPUT) {
        UINT sz = 0;
        static BYTE buf[512];
        GetRawInputData((HRAWINPUT)l, RID_INPUT, NULL, &sz, sizeof(RAWINPUTHEADER));
        if (sz && sz <= sizeof(buf) && GetRawInputData((HRAWINPUT)l, RID_INPUT, buf, &sz, sizeof(RAWINPUTHEADER)) == sz) {
            RAWINPUT *ri = (RAWINPUT *)buf;
            if (ri->header.dwType == RIM_TYPEMOUSE) {
                USHORT f = ri->data.mouse.usButtonFlags;
                if (f & 0x01) n_l++;
                if (f & 0x04) n_r++;
                if (f & 0x10) { n_m++; n_mid_raw_dn++; printf("  raw: MIDDLE down\n"); }
                if (f & 0x20) { n_mid_raw_up++; printf("  raw: MIDDLE up\n"); }
                if (f & 0x40) n_x1++;
                if (f & 0x100) n_x2++;
                if (f & 0x400) n_wheel++;
            } else if (ri->header.dwType == RIM_TYPEHID) {
                if (ri->data.hid.dwSizeHid >= 3) {
                    char name[256]; UINT nl = sizeof(name); DWORD i;
                    name[0] = 0;
                    GetRawInputDeviceInfoA(ri->header.hDevice, RIDI_DEVICENAME, name, &nl);
                    if (strstr(name, "258a") || strstr(name, "258A")) {
                        if (ri->data.hid.bRawData[0] == 0x07) { n_vendor++; }
                        else { n_cons++; }
                        printf("  hid report (%lu bytes):", (unsigned long)ri->data.hid.dwSizeHid);
                        for (i = 0; i < ri->data.hid.dwSizeHid && i < 8; i++) printf(" %02x", ri->data.hid.bRawData[i]);
                        printf("\n");
                    }
                }
            } else if (ri->header.dwType == RIM_TYPEKEYBOARD) {
                char name[256]; UINT nl = sizeof(name);
                name[0] = 0;
                GetRawInputDeviceInfoA(ri->header.hDevice, RIDI_DEVICENAME, name, &nl);
                if ((strstr(name, "258a") || strstr(name, "258A")) && !(ri->data.keyboard.Flags & 1)) {
                    n_kbd++;
                    printf("  mouse keyboard-interface key: vk=0x%02x\n", ri->data.keyboard.VKey);
                }
            }
        }
    }
    return DefWindowProc(h, m, w, l);
}

int main(void)
{
    DevState dev;
    AppCfg cfg;
    WNDCLASSA wc;
    HWND hw;
    RAWINPUTDEVICE rd[4];
    MSG msg;
    DWORD t0;
    int n, was_m = 0;
    char tb[32];

    memset(&cfg, 0, sizeof(cfg));
    cfg.vid = OEM_VID; cfg.pid = OEM_PID; cfg.sensor = OEM_SENSOR;

    printf("MUSG-05 button test (read-only)\n===============================\n\n");
    if (hid_open(&dev, &cfg) == 0) {
        printf("Reading the key table from the mouse...\n");
        kt_ok = read_keytable(&dev);
        if (kt_ok) {
            printf("Button assignments stored in the mouse right now:\n");
            for (n = 1; n <= 7; n++) {
                const unsigned char *e = kt + 0x401 + 4 * (n - 1);
                printf("  button %d : %-24s  (raw %02x %02x %02x %02x)\n", n,
                       type_name(e[0] >> 4, e[1], tb), e[0], e[1], e[2], e[3]);
            }
        } else {
            printf("  could not get a clean key-table read (move the mouse less and try again)\n");
        }
        hid_close(&dev);
    } else {
        printf("Could not open the mouse's configuration interface: %s\n", dev.status);
        printf("(Is the original app still running?  Close it and run this again.)\n");
    }

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WP;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = "musgtest";
    RegisterClassA(&wc);
    hw = CreateWindowA("musgtest", "musgtest", WS_OVERLAPPED, 0, 0, 10, 10, NULL, NULL, wc.hInstance, NULL);
    rd[0].usUsagePage = 0x01; rd[0].usUsage = 0x02; rd[0].dwFlags = RIDEV_INPUTSINK; rd[0].hwndTarget = hw;
    rd[1].usUsagePage = 0x01; rd[1].usUsage = 0x06; rd[1].dwFlags = RIDEV_INPUTSINK; rd[1].hwndTarget = hw;
    rd[2].usUsagePage = 0x0C; rd[2].usUsage = 0x01; rd[2].dwFlags = RIDEV_INPUTSINK; rd[2].hwndTarget = hw;
    rd[3].usUsagePage = 0xFF00; rd[3].usUsage = 0x01; rd[3].dwFlags = RIDEV_INPUTSINK; rd[3].hwndTarget = hw;
    RegisterRawInputDevices(rd, 4, sizeof(RAWINPUTDEVICE));

    printf("\nNOW: press the WHEEL BUTTON (button 3) about 5 times, scroll the wheel,\n");
    printf("     then click left and right once.  You have 30 seconds.\n\n");
    t0 = GetTickCount();
    while (GetTickCount() - t0 < RUN_MS) {
        int m_now;
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessage(&msg); }
        m_now = (GetAsyncKeyState(VK_MBUTTON) & 0x8000) ? 1 : 0;
        if (m_now && !was_m) { n_mid_async++; printf("  Windows: MIDDLE button down\n"); }
        was_m = m_now;
        Sleep(2);
    }

    printf("\n===== result =====\n");
    printf("left %d   right %d   back %d   forward %d   wheel notches %d\n", n_l, n_r, n_x1, n_x2, n_wheel);
    printf("middle clicks: raw input %d, Windows %d\n", n_mid_raw_dn, n_mid_async);
    printf("mouse vendor events %d, media-key reports %d, keyboard-interface keys %d\n\n", n_vendor, n_cons, n_kbd);

    if (kt_ok) {
        const unsigned char *e = kt + 0x401 + 4 * 2;
        if (!((e[0] >> 4) == 1 && e[1] == 0xf2))
            printf("VERDICT: button 3 is currently assigned to \"%s\", not Middle button.\n"
                   "         That is a settings problem, not a dead switch.\n"
                   "         Re-assign it to Middle button in the clone and press Apply.\n",
                   type_name(e[0] >> 4, e[1], tb));
    }
    if (n_mid_raw_dn || n_mid_async) {
        printf("VERDICT: the wheel click reaches Windows - button 3 works.\n");
    } else if (n_wheel) {
        printf("VERDICT: the wheel scrolls but its click never reached Windows.\n"
               "         If button 3 is assigned to Middle button above, the click switch\n"
               "         itself is probably worn or stuck (hardware).\n");
    } else {
        printf("VERDICT: nothing arrived from the wheel at all - re-run and press the wheel.\n");
    }
    printf("\nPress Enter to exit.\n");
    getchar();
    return 0;
}

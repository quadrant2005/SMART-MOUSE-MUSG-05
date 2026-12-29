/* musgui -- small Win32 GUI for the MUSG-05 (C89, MSVC 2010, plain Win32)
 *
 *   Mouse settings (stored in the mouse, report 4):  polling rate, LED brightness
 *   Windows settings (not stored in the mouse):      pointer speed, double-click time
 *
 * Only config byte 7 (high nibble) and byte 0x5F (high nibble) are ever changed;
 * writes are one read-modify-write and are verified by reading back.
 * Hold the mouse still while pressing Apply (it returns movement noise).
 *
 * build: musgui_build.bat   (links user32 gdi32 comctl32 hid setupapi)
 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>
#include "oemdrv.h"
#include "protocol.h"

#define ID_RATE   101
#define ID_LED    102
#define ID_LEDLBL 103
#define ID_SPD    104
#define ID_SPDLBL 105
#define ID_DBL    106
#define ID_DBLLBL 107
#define ID_APPLY  108
#define ID_RECON  109
#define ID_STATUS 110
#define ID_RESULT 111
#define ID_RATELBL 112
#define ID_FX     113
#define ID_BLINK  114
#define ID_LEDCAP 115
#define ID_PREC   116

static DevState g_dev;
static int      g_online = 0;
static HWND g_prec, g_fx, g_blink, g_ledcap, g_rate, g_led, g_ledlbl, g_spd, g_spdlbl, g_dbl, g_dbllbl;
static HWND g_apply, g_status, g_result;
static const int g_rates[4] = { 125, 250, 500, 1000 };

static int fx_code(int idx) { return idx == 1 ? PR_LED_BREATH : idx == 2 ? PR_LED_NEON : PR_LED_STEADY; }

static void led_text(int idx, int pos, char *b)
{
    if (idx == 1)      sprintf(b, "%d s", pos + 3);
    else if (idx == 2) sprintf(b, "%.1f s", pos / 2.0);
    else               sprintf(b, "%d%%", pos >= 10 ? 100 : 5 + (pos - 1) * 10);
}

/* range/caption of the parameter slider depends on the effect */
static void set_fx_ui(int idx, int pos)
{
    int lo = 1, hi = 10;
    const char *cap = "Brightness";
    if (idx == 1) { lo = 1; hi = 5;  cap = "Breathing period"; }
    if (idx == 2) { lo = 4; hi = 15; cap = "Neon speed"; }
    SendMessage(g_led, TBM_SETRANGE, TRUE, MAKELONG(lo, hi));
    if (pos < lo) pos = lo;
    if (pos > hi) pos = hi;
    SendMessage(g_led, TBM_SETPOS, TRUE, pos);
    SetWindowText(g_ledcap, cap);
}

static HWND mk(HWND p, const char *cls, const char *txt, DWORD st, int x, int y,
               int w, int h, int id, HFONT f)
{
    HWND c = CreateWindowEx(0, cls, txt, WS_CHILD | WS_VISIBLE | st, x, y, w, h,
                            p, (HMENU)(INT_PTR)id, GetModuleHandle(NULL), NULL);
    if (f) SendMessage(c, WM_SETFONT, (WPARAM)f, TRUE);
    return c;
}

static void set_result(const char *s) { SetWindowText(g_result, s); }

static void update_labels(void)
{
    char b[64];
    led_text((int)SendMessage(g_fx, CB_GETCURSEL, 0, 0), (int)SendMessage(g_led, TBM_GETPOS, 0, 0), b);
    SetWindowText(g_ledlbl, b);
    sprintf(b, "%d / 20", (int)SendMessage(g_spd, TBM_GETPOS, 0, 0));
    SetWindowText(g_spdlbl, b);
    sprintf(b, "%d ms", (int)SendMessage(g_dbl, TBM_GETPOS, 0, 0));
    SetWindowText(g_dbllbl, b);
}

static void load_windows_settings(void)
{
    int sp = 10;
    int mp[3] = { 0, 0, 0 };
    SystemParametersInfo(SPI_GETMOUSE, 0, mp, 0);
    SendMessage(g_prec, BM_SETCHECK, mp[2] ? BST_CHECKED : BST_UNCHECKED, 0);
    SystemParametersInfo(SPI_GETMOUSESPEED, 0, &sp, 0);
    if (sp < 1) sp = 1;
    if (sp > 20) sp = 20;
    SendMessage(g_spd, TBM_SETPOS, TRUE, sp);
    SendMessage(g_dbl, TBM_SETPOS, TRUE, (LPARAM)GetDoubleClickTime());
}

static void load_mouse_settings(void)
{
    int i, hz, e, p, bl, idx;
    if (!g_online) return;
    hz = hid_code_to_rate(g_dev.rate_code);
    for (i = 0; i < 4; i++) if (g_rates[i] == hz) SendMessage(g_rate, CB_SETCURSEL, i, 0);
    if (hid_get_led(&g_dev, &e, &p, &bl) == 0) {
        idx = (e == PR_LED_BREATH) ? 1 : (e == PR_LED_NEON) ? 2 : (e == PR_LED_STEADY) ? 0 : -1;
        SendMessage(g_fx, CB_SETCURSEL, idx, 0);
        if (idx >= 0) set_fx_ui(idx, p);
        SendMessage(g_blink, BM_SETCHECK, bl ? BST_CHECKED : BST_UNCHECKED, 0);
    }
}

static void mouse_connect(void)
{
    AppCfg cfg;
    char b[256];
    if (g_online) hid_close(&g_dev);
    memset(&cfg, 0, sizeof(cfg));
    cfg.vid = OEM_VID; cfg.pid = OEM_PID; cfg.sensor = OEM_SENSOR;
    g_online = (hid_open(&g_dev, &cfg) == 0);
    if (g_online) {
        sprintf(b, "Connected: %s (VID %04x PID %04x)", g_dev.product_string,
                g_dev.prod_vid, g_dev.prod_pid);
    } else {
        sprintf(b, "Mouse offline: %s", g_dev.status);
        hid_close(&g_dev);
    }
    SetWindowText(g_status, b);
    EnableWindow(g_rate, g_online);
    EnableWindow(g_led, g_online);
    EnableWindow(g_fx, g_online);
    EnableWindow(g_blink, g_online);
    load_mouse_settings();
    update_labels();
}

static void apply(void)
{
    char msg[512];
    int  n = 0, sel, want_hz, fxi, par, blk;
    int  spd, dbl, cur_spd = 10;
    unsigned char before[PR_CFG_LEN];

    msg[0] = 0;
    if (g_online) {
        sel = (int)SendMessage(g_rate, CB_GETCURSEL, 0, 0);
        want_hz = (sel >= 0 && sel < 4) ? g_rates[sel] : 0;
        fxi = (int)SendMessage(g_fx, CB_GETCURSEL, 0, 0);
        par = (int)SendMessage(g_led, TBM_GETPOS, 0, 0);
        blk = (SendMessage(g_blink, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
        if (hid_read_config(&g_dev) != 0) {
            strcat(msg, "Mouse: could not read config (is the original app running?). ");
        } else {
            memcpy(before, g_dev.cfg_blob, PR_CFG_LEN);
            if (want_hz != 0)
                g_dev.cfg_blob[PR_CFG_OFF_RATE] = (unsigned char)
                    ((g_dev.cfg_blob[PR_CFG_OFF_RATE] & 0x0F) | (hid_rate_to_code(want_hz) << 4));
            if (fxi >= 0 && hid_patch_led(&g_dev, fx_code(fxi), par, blk) != 0)
                strcat(msg, "LED value out of range. ");
            if (memcmp(before, g_dev.cfg_blob, PR_CFG_LEN) == 0) {
                strcat(msg, "Mouse: no change. ");
            } else {
                unsigned char want[PR_CFG_LEN];
                memcpy(want, g_dev.cfg_blob, PR_CFG_LEN);
                if (hid_write_config(&g_dev) != 0) {
                    strcat(msg, "Mouse: write FAILED. ");
                } else if (hid_read_config(&g_dev) != 0) {
                    strcat(msg, "Mouse: written, but read-back failed. ");
                } else if (memcmp(want, g_dev.cfg_blob, PR_CFG_LEN) == 0) {
                    strcat(msg, "Mouse: saved and verified. ");
                } else {
                    strcat(msg, "Mouse: read-back differs from what was written! ");
                }
            }
        }
    }
    spd = (int)SendMessage(g_spd, TBM_GETPOS, 0, 0);
    dbl = (int)SendMessage(g_dbl, TBM_GETPOS, 0, 0);
    SystemParametersInfo(SPI_GETMOUSESPEED, 0, &cur_spd, 0);
    if (spd != cur_spd) {
        SystemParametersInfo(SPI_SETMOUSESPEED, 0, (PVOID)(INT_PTR)spd,
                             SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
        n++;
    }
    if ((UINT)dbl != GetDoubleClickTime()) {
        SetDoubleClickTime((UINT)dbl);
        n++;
    }
    {
        int mp[3] = { 0, 0, 0 };
        int want = (SendMessage(g_prec, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 1 : 0;
        SystemParametersInfo(SPI_GETMOUSE, 0, mp, 0);
        if ((mp[2] != 0) != want) {
            if (want) { if (mp[0] == 0) mp[0] = 6; if (mp[1] == 0) mp[1] = 10; mp[2] = 1; }
            else      { mp[2] = 0; }
            SystemParametersInfo(SPI_SETMOUSE, 0, mp, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
            n++;
        }
    }
    if (n) strcat(msg, "Windows settings applied.");
    set_result(msg);
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_CREATE: {
        HFONT f = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        INITCOMMONCONTROLSEX ic;
        int i;
        char b[16];
        ic.dwSize = sizeof(ic); ic.dwICC = ICC_BAR_CLASSES;
        InitCommonControlsEx(&ic);

        g_status = mk(h, "STATIC", "", SS_LEFT, 12, 10, 410, 18, ID_STATUS, f);

        mk(h, "BUTTON", " Mouse (stored in the mouse) ", BS_GROUPBOX, 8, 34, 420, 170, 0, f);
        mk(h, "STATIC", "Polling rate", SS_LEFT, 20, 60, 110, 18, 0, f);
        g_rate = mk(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL,
                    140, 56, 100, 120, ID_RATE, f);
        for (i = 0; i < 4; i++) { sprintf(b, "%d Hz", g_rates[i]); SendMessage(g_rate, CB_ADDSTRING, 0, (LPARAM)b); }
        mk(h, "STATIC", "LED effect", SS_LEFT, 20, 92, 110, 18, 0, f);
        g_fx = mk(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 140, 88, 100, 100, ID_FX, f);
        SendMessage(g_fx, CB_ADDSTRING, 0, (LPARAM)"Steady");
        SendMessage(g_fx, CB_ADDSTRING, 0, (LPARAM)"Breathing");
        SendMessage(g_fx, CB_ADDSTRING, 0, (LPARAM)"Neon");
        g_blink = mk(h, "BUTTON", "Blink", BS_AUTOCHECKBOX | WS_TABSTOP, 260, 90, 100, 18, ID_BLINK, f);
        g_ledcap = mk(h, "STATIC", "Brightness", SS_LEFT, 20, 136, 110, 18, ID_LEDCAP, f);
        g_led = mk(h, TRACKBAR_CLASS, "", TBS_AUTOTICKS | WS_TABSTOP, 135, 128, 220, 34, ID_LED, f);
        SendMessage(g_led, TBM_SETRANGE, TRUE, MAKELONG(1, 10));
        g_ledlbl = mk(h, "STATIC", "", SS_LEFT, 365, 136, 55, 18, ID_LEDLBL, f);

        mk(h, "BUTTON", " Windows settings (not stored in the mouse) ", BS_GROUPBOX, 8, 212, 420, 120, 0, f);
        mk(h, "STATIC", "Pointer speed", SS_LEFT, 20, 240, 110, 18, 0, f);
        g_spd = mk(h, TRACKBAR_CLASS, "", TBS_AUTOTICKS | WS_TABSTOP, 135, 232, 220, 34, ID_SPD, f);
        SendMessage(g_spd, TBM_SETRANGE, TRUE, MAKELONG(1, 20));
        g_spdlbl = mk(h, "STATIC", "", SS_LEFT, 365, 240, 55, 18, ID_SPDLBL, f);
        mk(h, "STATIC", "Double-click time", SS_LEFT, 20, 282, 110, 18, 0, f);
        g_dbl = mk(h, TRACKBAR_CLASS, "", TBS_AUTOTICKS | WS_TABSTOP, 135, 274, 220, 34, ID_DBL, f);
        SendMessage(g_dbl, TBM_SETRANGE, TRUE, MAKELONG(200, 900));
        SendMessage(g_dbl, TBM_SETTICFREQ, 100, 0);
        SendMessage(g_dbl, TBM_SETPAGESIZE, 0, 50);
        g_dbllbl = mk(h, "STATIC", "", SS_LEFT, 365, 282, 60, 18, ID_DBLLBL, f);

        g_prec = mk(h, "BUTTON", "Enhance pointer precision (mouse acceleration)", BS_AUTOCHECKBOX | WS_TABSTOP, 20, 308, 380, 18, ID_PREC, f);
        g_apply = mk(h, "BUTTON", "Apply", BS_DEFPUSHBUTTON | WS_TABSTOP, 12, 344, 90, 26, ID_APPLY, f);
        mk(h, "BUTTON", "Reconnect", BS_PUSHBUTTON | WS_TABSTOP, 110, 344, 90, 26, ID_RECON, f);
        g_result = mk(h, "STATIC", "Hold the mouse still while applying.", SS_LEFT, 12, 380, 410, 36, ID_RESULT, f);

        load_windows_settings();
        mouse_connect();
        return 0;
    }
    case WM_HSCROLL:
        update_labels();
        return 0;
    case WM_COMMAND:
        if (LOWORD(w) == ID_FX && HIWORD(w) == CBN_SELCHANGE) {
            int idx = (int)SendMessage(g_fx, CB_GETCURSEL, 0, 0);
            set_fx_ui(idx, idx == 0 ? 9 : idx == 1 ? 1 : 8);
            update_labels();
        }
        else if (LOWORD(w) == ID_APPLY) apply();
        else if (LOWORD(w) == ID_RECON) { mouse_connect(); load_windows_settings(); update_labels(); set_result("Reloaded."); }
        return 0;
    case WM_DESTROY:
        if (g_online) hid_close(&g_dev);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cmd, int show)
{
    WNDCLASS wc;
    HWND h;
    MSG msg;
    RECT r;
    (void)hp; (void)cmd;

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hi;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = "MusgGui";
    RegisterClass(&wc);

    r.left = 0; r.top = 0; r.right = 436; r.bottom = 426;
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    h = CreateWindow("MusgGui", "MUSG-05 Settings",
                     WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                     CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                     NULL, NULL, hi, NULL);
    ShowWindow(h, show);
    UpdateWindow(h);
    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessage(h, &msg)) { TranslateMessage(&msg); DispatchMessage(&msg); }
    }
    return (int)msg.wParam;
}

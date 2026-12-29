/* ============================================================================
 * ui_adv.c -- Advanced page: polling rate, key remap (10 buttons), sensor
 *              (C89, MSVC 2010)
 *
 * Mirrors the stock "Advanced" tab of OemDrv.exe: a second panel window drawn
 * next to the main one. Sections:
 *   - polling rate switch:  [SENSOR_1] DR (stock default 0x500 = 1280 Hz);
 *     the four common rates are offered as quick-select cells and written back
 *   - key remap of the ten user buttons K6..K15 ([SENSOR_1] K*_1 reports;
 *     byte 2 of each report is the button's HID usage, e.g. 0x11 left click);
 *     clicking a row captures the next keystroke/mouse-button press and stores
 *     it in cfg.key_report[n][1], then pushes the new K*_1 to the mouse when
 *     online (offline: stored locally + Cfg.ini)
 *   - sensor block: lift-off distance (LOD), report-rate display, sensor id
 * ==========================================================================*/

#include <windows.h>
#include "oemdrv.h"
#include "protocol.h"

/* ---- static layout constants --------------------------------------------- */
#define ADV_W            460
#define ADV_H            380
#define POLL_ANCHOR_Y    20             /* poll-cell section anchor (paint==click) */
#define KEYROW_BASE_Y    132
#define KEYROW_H         22
#define SENSOR_Y         372

/* the ten user-remappable buttons: K6..K15 (index = cfg.key_report offset) */
#define ADV_FIRST_KEY    5              /* K6_1 is key_report[5]             */
#define ADV_KEY_COUNT    10

static AppState   *g_adv_st = NULL;
static int         g_capture_row = -1; /* row waiting for a keystroke       */

/* ---- captions ------------------------------------------------------------- */
static const char *lbl(const char *tag, const char *fallback)
{
    if (g_adv_st && g_adv_st->n_labels > 0) {
        const char *v = label_get((const char **)g_adv_st->labels,
                                  g_adv_st->n_labels, tag);
        if (v && v[0]) return v;
    }
    return fallback;
}

/* ---- device ops ----------------------------------------------------------- */
static int dev_set_poll_rate(AppState *st, int hz)
{
    st->cfg.report_rate = hz;
    if (st->dev.found == 0) return -1;          /* offline: local only       */
    /* real wire format: report 8 (see protocol.h); slot 0 = mouse's current */
    return hid_set_rate(&st->dev, 0, hz);
}

static int dev_apply_key(AppState *st, int key_idx)
{
    if (key_idx < ADV_FIRST_KEY || key_idx >= CFG_MAX_KEYS) return -1;
    if (st->dev.found == 0) return -1;          /* offline: local only       */
    return hid_set_key_report(&st->dev, key_idx, st->cfg.key_report[key_idx]);
}

/* ---- painting ------------------------------------------------------------- */
/* single source of truth for a polling-rate cell's rectangle, so that what is
 * painted is exactly what the click test hits. (x,y) = section anchor.       */
static void poll_cell_rect(int x, int y, RECT *rc)
{
    rc->left   = x;
    rc->top    = y + 16;
    rc->right  = x + 56;
    rc->bottom = y + 44;
}

static void paint_poll(HDC hdc, int x, int y)
{
    AppState *st = g_adv_st;
    const int rates[4] = { 125, 250, 500, 1000 };
    int i;
    char txt[64];

    SetBkMode(hdc, TRANSPARENT);
    TextOutA(hdc, x, y - 12, lbl("tc_polling", "Polling rate"),
             (int)strlen(lbl("tc_polling", "Polling rate")));

    for (i = 0; i < 4; i++) {
        RECT rc;
        HBRUSH br;
        poll_cell_rect(x + i * 62, y, &rc);
        if (st->cfg.report_rate == rates[i]) {
            br = CreateSolidBrush(RGB(70, 130, 240));
        } else {
            br = CreateSolidBrush(RGB(60, 70, 90));
        }
        FrameRect(hdc, &rc, br);
        DeleteObject(br);
        snprintf(txt, sizeof(txt), "%d Hz", rates[i]);
        DrawTextA(hdc, txt, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    snprintf(txt, sizeof(txt), "DR=%d (stock 0x%04X)", st->cfg.report_rate,
             0x500);
    TextOutA(hdc, x + 260, y + 30, txt, (int)strlen(txt));
}

static void paint_keys(HDC hdc, int x, int y)
{
    AppState *st = g_adv_st;
    int i;
    char txt[128];

    SetBkMode(hdc, TRANSPARENT);
    TextOutA(hdc, x, y, lbl("tc_keymap", "Key remap (buttons 6-15)"),
             (int)strlen(lbl("tc_keymap", "Key remap (buttons 6-15)")));

    for (i = 0; i < ADV_KEY_COUNT; i++) {
        int kidx = ADV_FIRST_KEY + i;
        RECT rc   = {x, y + 20 + i * KEYROW_H, x + ADV_W - 32,
                     y + 20 + (i + 1) * KEYROW_H};
        char name[64];

        snprintf(name, sizeof(name), "Button %d", kidx + 1);
        SetBkColor(hdc, RGB(28, 32, 40));
        FrameRect(hdc, &rc, GetSysColorBrush(COLOR_3DDKSHADOW));

        SetBkMode(hdc, TRANSPARENT);
        TextOutA(hdc, x + 6, y + 22 + i * KEYROW_H, name, (int)strlen(name));

        /* current binding: usage byte = key_report[kidx][1] */
        if (g_capture_row == i) {
            snprintf(txt, sizeof(txt), "< press any key or mouse button >");
        } else {
            DWORD usage = st->cfg.key_report[kidx][1];
            if ((usage >> 8) != 0) {
                snprintf(txt, sizeof(txt), "VK %d", (int)(usage & 0xFF));
            } else if (usage == 0x11) {
                snprintf(txt, sizeof(txt), "Left click");
            } else if (usage == 0x12) {
                snprintf(txt, sizeof(txt), "Right click");
            } else if (usage == 0x10 || usage == 0x37) {
                snprintf(txt, sizeof(txt), "Middle / side");
            } else {
                snprintf(txt, sizeof(txt), "Usage 0x%02X", (int)(usage & 0xFF));
            }
        }
        TextOutA(hdc, x + ADV_W - 320, y + 22 + i * KEYROW_H, txt,
                 (int)strlen(txt));
    }
}

static void paint_sensor(HDC hdc)
{
    AppState *st = g_adv_st;
    char txt[160];
    const char *cap = lbl("tc_sensor", "Sensor info");

    SetBkMode(hdc, TRANSPARENT);
    snprintf(txt, sizeof(txt), "Sensor 0x%04X   VID %04X PID %04X   %s",
             st->cfg.sensor, (unsigned int)st->cfg.vid,
             (unsigned int)st->cfg.pid, cap);
    TextOutA(hdc, 12, SENSOR_Y - ADV_H + 6, txt, (int)strlen(txt));

    if (st->dev.product_string[0]) {
        TextOutA(hdc, 12, SENSOR_Y - ADV_H + 24, st->dev.product_string,
                 (int)strlen(st->dev.product_string));
    } else {
        snprintf(txt, sizeof(txt), "%s", st->dev.found ? "online" : "offline");
        TextOutA(hdc, 12, SENSOR_Y - ADV_H + 24, txt, (int)strlen(txt));
    }
}

static void OnPaint(HWND h)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);

    FillRect(hdc, &rc, GetSysColorBrush(COLOR_3DFACE));
    paint_poll(hdc, 12, POLL_ANCHOR_Y);
    paint_keys(hdc, 12, KEYROW_BASE_Y - 12);
    paint_sensor(hdc);

    EndPaint(h, &ps);
}

/* ---- clicks --------------------------------------------------------------- */
static void OnClick(HWND h, int x, int y)
{
    AppState *st = g_adv_st;
    const int rates[4] = { 125, 250, 500, 1000 };
    int i;

    for (i = 0; i < 4; i++) {
        RECT rc;
        poll_cell_rect(12 + i * 62, POLL_ANCHOR_Y, &rc);
        if (x >= rc.left && x < rc.right && y >= rc.top && y < rc.bottom) {
            dev_set_poll_rate(st, rates[i]);
            cfg_save(&st->cfg, "assets\\Cfg.ini");
            InvalidateRect(h, NULL, FALSE);
            return;
        }
    }

    for (i = 0; i < ADV_KEY_COUNT; i++) {
        RECT rc = {12, KEYROW_BASE_Y + 8 + i * KEYROW_H, 12 + ADV_W - 32,
                   KEYROW_BASE_Y + 8 + (i + 1) * KEYROW_H};
        if (x >= rc.left && x < rc.right && y >= rc.top && y < rc.bottom) {
            g_capture_row = i;
            InvalidateRect(h, NULL, FALSE);
            return;
        }
    }
}

static void OnKey(HWND h, int vk)
{
    AppState *st = g_adv_st;
    if (g_capture_row < 0 || g_capture_row >= ADV_KEY_COUNT) return;
    if (vk == VK_ESCAPE) {                  /* cancel capture                */
        g_capture_row = -1;
        InvalidateRect(h, NULL, FALSE);
        return;
    }

    st->cfg.key_report[ADV_FIRST_KEY + g_capture_row][1] = vk;
    dev_apply_key(st, ADV_FIRST_KEY + g_capture_row);
    cfg_save(&st->cfg, "assets\\Cfg.ini");
    g_capture_row = -1;
    InvalidateRect(h, NULL, FALSE);
}

/* ---- window proc ---------------------------------------------------------- */
static LRESULT CALLBACK AdvWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_PAINT:
        OnPaint(h);
        return 0;
    case WM_LBUTTONDOWN:
        OnClick(h, (int)LOWORD(lp), (int)HIWORD(lp));
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        OnKey(h, (int)wp);
        return 0;
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

/* ---- public ----------------------------------------------------------------- */
void ui_adv_build(AppState *st)
{
    WNDCLASSEX wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = AdvWndProc;
    wc.hInstance     = GetModuleHandleA(NULL);
    wc.lpszClassName = "OemDrvCloneAdv";
    RegisterClassExA(&wc);

    g_adv_st      = st;
    g_capture_row = -1;

    /* positioned next to the main panel (main is 460 wide @ CW_USEDEFAULT) */
    {
        int bx, by;
        if (st->hwnd_main) {
            RECT r;
            GetWindowRect(st->hwnd_main, &r);
            bx = r.right + 12;
            by = r.top;
        } else {
            bx = CW_USEDEFAULT; by = CW_USEDEFAULT;
        }
        st->hwnd_adv = CreateWindowExA(0, "OemDrvCloneAdv",
            lbl("tc_adv_title", "Advanced"),
            WS_POPUP | WS_CAPTION | WS_SYSMENU,
            bx, by, ADV_W, ADV_H, NULL, NULL, wc.hInstance, st);
        if (st->hwnd_adv) ShowWindow(st->hwnd_adv, SW_SHOW);
    }
}

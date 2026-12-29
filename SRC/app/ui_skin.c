/* ============================================================================
 * ui_skin.c -- skinned main window, modelled on the original OemDrv.exe
 *              (C89, MSVC 2010, plain Win32 + GDI, PNG skins via skin.c)
 *
 * One 992x694 popup window.  The frame (skins\main_nr.png) is drawn first,
 * then the page background (key_nr / bk_nr / support_nr, 912x500 at 37,93),
 * then every control is drawn from the original skin pieces.  Coordinates
 * were measured from screenshots of the original app (all in window coords).
 *
 * What talks to the mouse (report 4, see protocol.h): polling rate, LED
 * effect / brightness / speed / blink, DPI stage enable + values.
 * What changes Windows settings: pointer speed, pointer precision, scroll
 * lines, double-click time.
 * Not wired yet (undecoded): button remapping (report 6), macros, profiles
 * stored in the mouse.  Profiles here are local presets (profiles.ini).
 * ==========================================================================*/
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <commdlg.h>
#include <shellapi.h>
#include "oemdrv.h"
#include "protocol.h"
#include "skin.h"

#define CLONE_VER    "1.2.0"
#define GITHUB_URL   "https://github.com/quadrant2005/SMART-MOUSE-MUSG-05"

#define WIN_W 992
#define WIN_H 694

/* ---- skins ---------------------------------------------------------------- */
enum {
    SK_FRAME, SK_BG_KEY, SK_BG_BK, SK_BG_SUP,
    SK_MIN_N, SK_MIN_O, SK_MIN_D, SK_EXIT_N, SK_EXIT_O, SK_EXIT_D,
    SK_PROF_N, SK_PROF_O, SK_PROF_D, SK_APPLY_N, SK_APPLY_O, SK_APPLY_D,
    SK_BTN_N, SK_BTN_O, SK_BTN_D, SK_COMBO_N, SK_COMBO_O, SK_COMBO_D,
    SK_RADIO_N, SK_RADIO_O, SK_RADIO_D, SK_CHECK_N, SK_CHECK_O, SK_CHECK_D,
    SK_BAR2, SK_DPIBAR, SK_DOT, SK_SLIDER, SK_SL1, SK_SL2,
    SK_NUM1, SK_NUM2, SK_NUM3, SK_NUM4, SK_NUM5, SK_NUM6, SK_NUM7,
    SK_MAC_N, SK_MAC_D, SK_REC_N, SK_REC_D,
    SK_COUNT
};
static const char *sk_name[SK_COUNT] = {
    "main_nr.png", "key_nr.png", "bk_nr.png", "support_nr.png",
    "min_nr.png", "min_ov.png", "min_dn.png", "exit_nr.png", "exit_ov.png", "exit_dn.png",
    "profilebtn_nr.png", "profilebtn_ov.png", "profilebtn_dn.png",
    "Apply_nr.png", "Apply_ov.png", "Apply_dn.png",
    "Button_nr.png", "Button_ov.png", "Button_dn.png",
    "Combo_nr.png", "Combo_ov.png", "Combo_dn.png",
    "radio_nr.png", "radio_ov.png", "radio_dn.png",
    "Check_nr.png", "Check_ov.png", "Check_dn.png",
    "bar2.png", "dpi-bar.png", "bar_dot.png", "slider.png", "slider1.png", "slider2.png",
    "number1.png", "number2.png", "number3.png", "number4.png", "number5.png",
    "number6.png", "number7.png",
    "macbtn_nr.png", "macbtn_dn.png", "recbtn_nr.png", "recbtn_dn.png"
};
static Skin sk[SK_COUNT];

/* ---- controls ------------------------------------------------------------- */
enum { P_MAIN, P_ADV, P_MACRO, P_SUP };
#define N_PROF 7
enum { K_TAB, K_SYS, K_PROF, K_FOOT, K_KEY, K_SLIDER, K_CHECK, K_RADIO, K_COMBO, K_MBTN };

enum {
    C_TAB0, C_TAB1, C_TAB2, C_TAB3, C_MIN, C_EXIT,
    C_PROF0, C_PROF1, C_PROF2, C_PROF3, C_PROF4, C_PROF5, C_PROF6,
    C_RESTORE, C_APPLY, C_CANCEL,
    C_KEY0, C_KEY1, C_KEY2, C_KEY3, C_KEY4, C_KEY5, C_KEY6,
    C_S_RATE, C_S_SENS, C_S_SCROLL, C_S_DBL, C_CK_PREC, C_CK_SPAGE,
    C_DEN0, C_DEN1, C_DEN2, C_DEN3, C_DSL0, C_DSL1, C_DSL2, C_DSL3,
    C_R0, C_R1, C_R2, C_R3,
    C_CB_BRIGHT, C_CB_BSPEED, C_CB_FREQ, C_CB_TIMES, C_CB_FX1, C_CB_FX1P,
    C_CB_TIME4, C_CB_FX2, C_CB_FX2P,
    C_M_NEW, C_M_DEL1, C_M_MOD, C_M_DEL2, C_M_REC, C_MK_AUTO,
    C_MR0, C_MR1, C_MR2, C_MCB_INS, C_MTIMES,
    C_MAX, C_CK_TOP, C_CK_START, C_SUP_GH, C_SUP_HELP, C_SUP_ABOUT,
    C_SW0, C_SW1, C_SW2, C_SW3,
    C_COUNT
};
typedef struct { short kind, page, x, y, w, h; } Ctl;
static Ctl ctl[C_COUNT];

static void def(int id, int kind, int page, int x, int y, int w, int h)
{
    ctl[id].kind = (short)kind; ctl[id].page = (short)page;
    ctl[id].x = (short)x; ctl[id].y = (short)y; ctl[id].w = (short)w; ctl[id].h = (short)h;
}

/* parameter-slider geometry (window coords) */
#define SL_X0   656
#define SL_X1   905
static const int dpi_row_y[4] = { 180, 280, 380, 480 };
#define DPI_X0  158
#define DPI_STEP 36

static void define_controls(void)
{
    int i;
    def(C_TAB0, K_TAB, -1,  41, 48, 128, 40);
    def(C_TAB1, K_TAB, -1, 169, 48, 170, 40);
    def(C_TAB2, K_TAB, -1, 645, 48, 160, 40);
    def(C_TAB3, K_TAB, -1, 805, 48, 145, 40);
    def(C_MIN,  K_SYS, -1, 889, 11, 22, 22);
    def(C_EXIT, K_SYS, -1, 916, 11, 22, 22);
    def(C_MAX,  K_SYS, -1, 862, 11, 22, 22);
    def(C_CK_TOP, K_CHECK, P_MAIN, 60, 520, 270, 20);
    def(C_CK_START, K_CHECK, P_MAIN, 60, 546, 270, 20);
    def(C_SUP_GH,    K_KEY, P_SUP, 800, 470, 134, 30);
    def(C_SUP_HELP,  K_KEY, P_SUP, 800, 508, 134, 30);
    def(C_SUP_ABOUT, K_KEY, P_SUP, 800, 546, 134, 30);
    for (i = 0; i < N_PROF; i++) def(C_PROF0 + i, K_PROF, -1, 70 + 126 * i, 599, 103, 34);
    for (i = 0; i < 3; i++) def(C_RESTORE + i, K_FOOT, -1, 715 + 77 * i, 646, 77, 40);

    for (i = 0; i < 7; i++) def(C_KEY0 + i, K_KEY, P_MAIN, 127, 208 + 40 * i, 134, 30);
    def(C_S_RATE,   K_SLIDER, P_MAIN, 640, 191, 282, 28);
    def(C_S_SENS,   K_SLIDER, P_MAIN, 640, 285, 282, 28);
    def(C_S_SCROLL, K_SLIDER, P_MAIN, 640, 393, 282, 28);
    def(C_S_DBL,    K_SLIDER, P_MAIN, 640, 501, 282, 28);
    def(C_CK_PREC,  K_CHECK,  P_MAIN, 650, 316, 280, 20);
    def(C_CK_SPAGE, K_CHECK,  P_MAIN, 650, 424, 280, 20);

    for (i = 0; i < 4; i++) {
        def(C_DEN0 + i, K_CHECK,  P_ADV, 82, dpi_row_y[i] - 10, 20, 20);
        def(C_DSL0 + i, K_SLIDER, P_ADV, 146, dpi_row_y[i] - 22, 350, 44);
        def(C_SW0 + i, K_MBTN, P_ADV, 113, dpi_row_y[i] - 11, 22, 22);
    }
    def(C_R0, K_RADIO, P_ADV, 607, 166, 100, 20);
    def(C_R1, K_RADIO, P_ADV, 607, 236, 100, 20);
    def(C_R2, K_RADIO, P_ADV, 607, 306, 100, 20);
    def(C_R3, K_RADIO, P_ADV, 607, 446, 100, 20);
    def(C_CB_BRIGHT, K_COMBO, P_ADV, 706, 167, 100, 27);
    def(C_CB_BSPEED, K_COMBO, P_ADV, 706, 237, 100, 27);
    def(C_CB_FREQ,   K_COMBO, P_ADV, 706, 307, 100, 27);
    def(C_CB_TIMES,  K_COMBO, P_ADV, 816, 307, 100, 27);
    def(C_CB_FX1,    K_COMBO, P_ADV, 706, 365, 100, 27);
    def(C_CB_FX1P,   K_COMBO, P_ADV, 816, 365, 100, 27);
    def(C_CB_TIME4,  K_COMBO, P_ADV, 706, 447, 100, 27);
    def(C_CB_FX2,    K_COMBO, P_ADV, 706, 505, 100, 27);
    def(C_CB_FX2P,   K_COMBO, P_ADV, 816, 505, 100, 27);

    def(C_M_NEW,  K_MBTN, P_MACRO, 120, 503, 83, 35);
    def(C_M_DEL1, K_MBTN, P_MACRO, 203, 503, 83, 35);
    def(C_M_MOD,  K_MBTN, P_MACRO, 362, 503, 83, 35);
    def(C_M_DEL2, K_MBTN, P_MACRO, 445, 503, 83, 35);
    def(C_M_REC,  K_MBTN, P_MACRO, 617, 169, 126, 33);
    def(C_MK_AUTO, K_CHECK, P_MACRO, 617, 222, 300, 20);
    def(C_MR0, K_RADIO, P_MACRO, 617, 249, 300, 20);
    def(C_MR1, K_RADIO, P_MACRO, 617, 277, 300, 20);
    def(C_MR2, K_RADIO, P_MACRO, 617, 305, 300, 20);
    def(C_MCB_INS, K_COMBO, P_MACRO, 618, 403, 100, 27);
    def(C_MTIMES, K_MBTN, P_MACRO, 644, 331, 80, 20);
}

/* ---- settings draft (what the UI shows) ------------------------------------ */
typedef struct {
    int rate_i;                      /* 0..3 = 125/250/500/1000 Hz          */
    int sens, prec, scroll, spage, dbl;
    int dpi_idx[4], dpi_en[4];
    int led_mode;                    /* 0 steady 1 breathe 2 blink -1 other */
    int led_bright;                  /* 1..10                               */
    int led_breath;                  /* 1..5  (4..8 s)                      */
    int blink_hz, blink_times;       /* 1..10                               */
    int blink_fx;                    /* 0 respiration 1 steady 2 neon       */
    int blink_par[3];                /* 1..5 / 1..10 / 4..15                */
    int rgb[4][3];                   /* per-stage LED colour R,G,B          */
    int rgb_dirty;
    int rate_dirty, dpi_dirty, led_dirty;
    /* macro page toggles (local only) */
    int m_auto, m_radio;
} Draft;
static Draft d;

static AppState *g = NULL;
static HWND   g_hwnd = NULL;
static HBITMAP g_back = NULL;
static HFONT  f_lbl, f_b14, f_b13, f_b12, f_val;
static char   prof_lbl[N_PROF][24];          /* user-visible profile names (default "ProfileN") */
static int    cur_page = P_MAIN, cur_prof = 0;
static int    hot = -1, down = -1, drag = -1, open_cb = -1, tracking = 0;
static char   msg[200];
static int    g_full = 0, g_top = 1;             /* full screen / always-on-top */
static RECT   g_restore;
static int    g_startup = 0;                      /* Windows startup entry present */
static HFONT mkfont(int h, int bold);
static void  about_show(void);
static void  support_show(void);
static void  open_url(const char *url);
static int   startup_get(void);
static void  hide_to_tray(void);
static void  show_main(void);
static void  tray_menu(void);
static void  tray_add(void);
static void  tray_remove(void);
static int   startup_set(int on);
static double g_sc = 1.0;                         /* client -> logical scale     */
static int    g_ox = 0, g_oy = 0, g_dw = WIN_W, g_dh = WIN_H;

static void view_update(void)
{
    RECT rc; double sx, sy;
    if (!g_hwnd) return;
    GetClientRect(g_hwnd, &rc);
    if (rc.right < 1 || rc.bottom < 1) return;
    sx = (double)rc.right / WIN_W; sy = (double)rc.bottom / WIN_H;
    g_sc = sx < sy ? sx : sy;
    g_dw = (int)(WIN_W * g_sc + 0.5); g_dh = (int)(WIN_H * g_sc + 0.5);
    g_ox = (rc.right - g_dw) / 2; g_oy = (rc.bottom - g_dh) / 2;
}

static void set_path(char *out, int n)
{
    _snprintf(out, n, "%s\\settings.ini", g->data_dir);
    out[n - 1] = '\0';
}

static void settings_load(void)
{
    char path[MAX_PATH];
    set_path(path, sizeof(path));
    g_top = GetPrivateProfileIntA("UI", "topmost", 1, path) ? 1 : 0;   /* default ON */
    g_startup = startup_get();
}

static void settings_save(void)
{
    char path[MAX_PATH];
    CreateDirectoryA(g->data_dir, NULL);
    set_path(path, sizeof(path));
    WritePrivateProfileStringA("UI", "topmost", g_top ? "1" : "0", path);
}

static void apply_topmost(void)
{
    if (!g_hwnd) return;
    SetWindowPos(g_hwnd, g_top ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

static void toggle_full(void)
{
    if (!g_full) {
        MONITORINFO mi;
        HMONITOR mon = MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST);
        mi.cbSize = sizeof(mi);
        if (!GetMonitorInfoA(mon, &mi)) return;
        GetWindowRect(g_hwnd, &g_restore);
        g_full = 1;
        SetWindowPos(g_hwnd, g_top ? HWND_TOPMOST : HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_SHOWWINDOW);
    } else {
        g_full = 0;
        SetWindowPos(g_hwnd, g_top ? HWND_TOPMOST : HWND_NOTOPMOST, g_restore.left, g_restore.top,
                     WIN_W, WIN_H, SWP_SHOWWINDOW);
    }
    view_update();
    InvalidateRect(g_hwnd, NULL, TRUE);
}

static const int dpiset_def[10] = { 600, 800, 1000, 1200, 1800, 2000, 2400, 2800, 3400, 4000 };
static const int rate_hz[4] = { 125, 250, 500, 1000 };

#define CLR_LBL  RGB(205, 205, 205)
#define CLR_VAL  RGB(235, 235, 235)
#define CLR_CYAN RGB(0, 255, 255)
#define CLR_NR   RGB(200, 200, 200)
#define CLR_OV   RGB(255, 255, 255)

static int dpi_value(int idx)
{
    if (g && g->cfg.n_dpi_stages == 10 && idx >= 0 && idx < 10) return g->cfg.dpi_ladder[idx];
    return (idx >= 0 && idx < 10) ? dpiset_def[idx] : 0;
}

static const char *lab(const char *tag, const char *fallback)
{
    const char *v = NULL;
    if (g && g->n_labels > 0) v = label_get((const char **)g->labels, g->n_labels, tag);
    return (v && v[0]) ? v : fallback;
}

static void set_msg(const char *s)
{
    strncpy(msg, s, sizeof(msg) - 1); msg[sizeof(msg) - 1] = '\0';
    if (g_hwnd) { SetTimer(g_hwnd, 1, 5000, NULL); InvalidateRect(g_hwnd, NULL, FALSE); }
}

/* ---- draft <-> device / Windows ---------------------------------------------- */
static void draft_defaults(void)
{
    memset(&d, 0, sizeof(d));
    d.rate_i = 2; d.sens = 10; d.scroll = 3; d.dbl = 500;
    d.dpi_idx[0] = 2; d.dpi_idx[1] = 4; d.dpi_idx[2] = 6; d.dpi_idx[3] = 9;
    d.dpi_en[0] = d.dpi_en[1] = d.dpi_en[2] = d.dpi_en[3] = 1;
    d.led_mode = 0; d.led_bright = 10; d.led_breath = 1;
    d.blink_hz = 1; d.blink_times = 3; d.blink_fx = 0;
    d.blink_par[0] = 1; d.blink_par[1] = 10; d.blink_par[2] = 8;
    d.m_auto = 1; d.m_radio = 2;
    {   /* stock colours red, blue, green, magenta (Cfg.ini DC=) */
        static const int defrgb[4][3] = { {255,0,0}, {0,0,255}, {0,255,0}, {255,0,255} };
        int a, b;
        for (a = 0; a < 4; a++) for (b = 0; b < 3; b++) {
            d.rgb[a][b] = (g && a < g->cfg.n_rgb_colors) ? g->cfg.rgb_palette[a][b] : defrgb[a][b];
        }
    }
}

static void draft_from_windows(void)
{
    int sp = 10, mp[3] = { 0, 0, 0 };
    UINT lines = 3;
    SystemParametersInfoA(SPI_GETMOUSESPEED, 0, &sp, 0);
    SystemParametersInfoA(SPI_GETMOUSE, 0, mp, 0);
    SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    if (sp < 1) sp = 1;
    if (sp > 20) sp = 20;
    d.sens = sp;
    d.prec = mp[2] ? 1 : 0;
    if (lines == WHEEL_PAGESCROLL) { d.spage = 1; }
    else { d.spage = 0; d.scroll = (int)lines < 1 ? 1 : ((int)lines > 10 ? 10 : (int)lines); }
    d.dbl = (int)GetDoubleClickTime();
    if (d.dbl < 200) d.dbl = 200;
    if (d.dbl > 900) d.dbl = 900;
}

static void draft_from_device(void)
{
    const unsigned char *b;
    int i, e, p, bl, rc;
    if (!g || !g->dev.found || !g->dev.cfg_valid) return;
    b = g->dev.cfg_blob;
    rc = (b[PR_CFG_OFF_RATE] >> 4) & 0x0F;
    if (rc >= 1 && rc <= 4) d.rate_i = rc - 1;
    for (i = 0; i < 4; i++) {
        unsigned char c = b[PR_CFG_OFF_DPI + i];
        d.dpi_idx[i] = (c & 0x7F) > 9 ? 9 : (c & 0x7F);
        d.dpi_en[i]  = (c & 0x80) ? 0 : 1;
    }
    for (i = 0; i < 4; i++) { d.rgb[i][0] = b[PR_CFG_OFF_RGB + 3*i]; d.rgb[i][1] = b[PR_CFG_OFF_RGB + 3*i + 1]; d.rgb[i][2] = b[PR_CFG_OFF_RGB + 3*i + 2]; }
    if (hid_get_led(&g->dev, &e, &p, &bl) == 0) {
        d.blink_hz    = b[PR_CFG_OFF_BLINKHZ] ? b[PR_CFG_OFF_BLINKHZ] : 1;
        d.blink_times = b[PR_CFG_OFF_BLINKN]  ? b[PR_CFG_OFF_BLINKN]  : 3;
        if (d.blink_hz > 10) d.blink_hz = 10;
        if (d.blink_times > 10) d.blink_times = 10;
        if (!bl) {
            if (e == PR_LED_STEADY && p >= 1 && p <= 10) { d.led_mode = 0; d.led_bright = p; }
            else if (e == PR_LED_BREATH && p >= 1 && p <= 5) { d.led_mode = 1; d.led_breath = p; }
            else d.led_mode = -1;                 /* neon without blink etc. */
        } else {
            d.led_mode = 2;
            d.blink_fx = (e == PR_LED_BREATH) ? 0 : (e == PR_LED_STEADY) ? 1 : 2;
            if (d.blink_fx == 0 && p >= 1 && p <= 5)  d.blink_par[0] = p;
            if (d.blink_fx == 1 && p >= 1 && p <= 10) d.blink_par[1] = p;
            if (d.blink_fx == 2 && p >= 4 && p <= 15) d.blink_par[2] = p;
        }
    }
    d.rate_dirty = d.dpi_dirty = d.led_dirty = d.rgb_dirty = 0;
}

static void apply_windows(void)
{
    int cur = 10, mp[3] = { 0, 0, 0 }, want;
    UINT lines = 3, wl;
    SystemParametersInfoA(SPI_GETMOUSESPEED, 0, &cur, 0);
    if (cur != d.sens)
        SystemParametersInfoA(SPI_SETMOUSESPEED, 0, (PVOID)(INT_PTR)d.sens,
                              SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
    SystemParametersInfoA(SPI_GETMOUSE, 0, mp, 0);
    want = d.prec ? 1 : 0;
    if ((mp[2] != 0) != want) {
        if (want) { if (mp[0] == 0) mp[0] = 6; if (mp[1] == 0) mp[1] = 10; mp[2] = 1; }
        else mp[2] = 0;
        SystemParametersInfoA(SPI_SETMOUSE, 0, mp, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
    }
    SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    wl = d.spage ? WHEEL_PAGESCROLL : (UINT)d.scroll;
    if (lines != wl)
        SystemParametersInfoA(SPI_SETWHEELSCROLLLINES, wl, NULL, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
    if (GetDoubleClickTime() != (UINT)d.dbl) SetDoubleClickTime((UINT)d.dbl);
}

/* patch the freshly-read blob with the dirty parts of the draft */
static void patch_blob(unsigned char *b)
{
    int i, count = 0;
    if (d.rate_dirty)
        b[PR_CFG_OFF_RATE] = (unsigned char)((b[PR_CFG_OFF_RATE] & 0x0F) | ((d.rate_i + 1) << 4));
    if (d.rgb_dirty) {
        for (i = 0; i < 4; i++) {
            b[PR_CFG_OFF_RGB + 3*i]     = (unsigned char)d.rgb[i][0];
            b[PR_CFG_OFF_RGB + 3*i + 1] = (unsigned char)d.rgb[i][1];
            b[PR_CFG_OFF_RGB + 3*i + 2] = (unsigned char)d.rgb[i][2];
        }
    }
    if (d.dpi_dirty) {
        for (i = 0; i < 4; i++) {
            b[PR_CFG_OFF_DPI + i] = (unsigned char)(d.dpi_idx[i] | (d.dpi_en[i] ? 0 : 0x80));
            if (d.dpi_en[i]) count++;
        }
        b[PR_CFG_OFF_PROFILE] = (unsigned char)((b[PR_CFG_OFF_PROFILE] & 0xF0) | count);
    }
}

static int do_apply_device(char *why, int n)
{
    DevState *dv = &g->dev;
    unsigned char before[PR_CFG_LEN], want[PR_CFG_LEN];
    int fx, par;

    if (!dv->found) {
        hid_close(dv);
        if (hid_open(dv, &g->cfg) != 0) { _snprintf(why, n, "Mouse offline: %s", dv->status); return -1; }
    }
    if (hid_read_config(dv) != 0) { _snprintf(why, n, "Could not read the mouse config (is another program using it?)"); return -1; }
    memcpy(before, dv->cfg_blob, PR_CFG_LEN);
    patch_blob(dv->cfg_blob);
    if (d.led_dirty && d.led_mode >= 0) {
        int bl = 0;
        if (d.led_mode == 0)      { fx = PR_LED_STEADY; par = d.led_bright; }
        else if (d.led_mode == 1) { fx = PR_LED_BREATH; par = d.led_breath; }
        else {
            fx = (d.blink_fx == 0) ? PR_LED_BREATH : (d.blink_fx == 1) ? PR_LED_STEADY : PR_LED_NEON;
            par = d.blink_par[d.blink_fx];
            bl = 1;
        }
        if (hid_patch_led(dv, fx, par, bl) != 0) { _snprintf(why, n, "LED value out of range"); return -1; }
        if (bl) {
            dv->cfg_blob[PR_CFG_OFF_BLINKHZ] = (unsigned char)d.blink_hz;
            dv->cfg_blob[PR_CFG_OFF_BLINKN]  = (unsigned char)d.blink_times;
        }
    }
    if (memcmp(before, dv->cfg_blob, PR_CFG_LEN) == 0) { _snprintf(why, n, "Mouse already up to date"); return 0; }
    memcpy(want, dv->cfg_blob, PR_CFG_LEN);
    if (hid_write_config(dv) != 0) { _snprintf(why, n, "Writing to the mouse FAILED"); return -1; }
    if (hid_read_config(dv) != 0)  { _snprintf(why, n, "Written, but read-back failed"); return -1; }
    if (memcmp(want, dv->cfg_blob, PR_CFG_LEN) != 0) { _snprintf(why, n, "Read-back differs from what was written"); return -1; }
    _snprintf(why, n, "Saved to the mouse and verified");
    d.rate_dirty = d.dpi_dirty = d.led_dirty = d.rgb_dirty = 0;
    return 0;
}

/* ---- local profile presets (profiles.ini in %LOCALAPPDATA%\BY8801) ----- */
static void prof_path(char *out, int n)
{
    _snprintf(out, n, "%s\\profiles.ini", g->data_dir);
    out[n - 1] = '\0';
}


/* The label lives on the first line under the [ProfileN] header:
       [Profile1]
       label="Coding"
       saved=1 ...                                                        */
static void prof_default_labels(void)
{
    int i;
    for (i = 0; i < N_PROF; i++) sprintf(prof_lbl[i], "Profile%d", i + 1);
}

static void prof_labels_load(void)
{
    char path[MAX_PATH], sec[32], v[40]; int i;
    prof_default_labels();
    prof_path(path, sizeof(path));
    for (i = 0; i < N_PROF; i++) {
        sprintf(sec, "Profile%d", i + 1);
        GetPrivateProfileStringA(sec, "label", "", v, sizeof(v), path);      /* surrounding quotes are removed */
        if (v[0]) { v[sizeof(prof_lbl[0]) - 1] = '\0'; strcpy(prof_lbl[i], v); }
    }
}

/* write label="..." as the first entry of [ProfileN]: replace the line if present,
   otherwise insert it right under the header (create the section if missing) */
static void prof_label_write(int p)
{
    char path[MAX_PATH], hdr[32], line[64];
    char *buf, *out, *hp, *eol; DWORD n = 0, rd = 0; HANDLE f; size_t hl;
    prof_path(path, sizeof(path));
    CreateDirectoryA(g->data_dir, NULL);
    sprintf(hdr, "[Profile%d]", p + 1);
    sprintf(line, "label=\"%s\"", prof_lbl[p]);
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) { n = GetFileSize(f, NULL); if (n == INVALID_FILE_SIZE || n > 1000000) n = 0; }
    buf = (char *)malloc(n + 256);
    out = (char *)malloc(n + 256);
    if (!buf || !out) { free(buf); free(out); if (f != INVALID_HANDLE_VALUE) CloseHandle(f); return; }
    if (f != INVALID_HANDLE_VALUE) { if (n) ReadFile(f, buf, n, &rd, NULL); CloseHandle(f); }
    n = rd; buf[n] = '\0';
    hl = strlen(hdr);
    hp = buf;
    while ((hp = strstr(hp, hdr)) != NULL) { if (hp == buf || hp[-1] == '\n') break; hp += hl; }
    if (!hp) {                                       /* no such section yet: append it */
        size_t k = n;
        memcpy(out, buf, n);
        if (k && out[k - 1] != '\n') { out[k++] = '\r'; out[k++] = '\n'; }
        k += sprintf(out + k, "%s\r\n%s\r\n", hdr, line);
        out[k] = '\0';
        n = (DWORD)k;
    } else {
        size_t head, k;
        eol = strchr(hp, '\n'); eol = eol ? eol + 1 : buf + n;      /* start of the line after the header */
        head = (size_t)(eol - buf);
        memcpy(out, buf, head); k = head;
        if (head && out[head - 1] != '\n') { out[k++] = '\r'; out[k++] = '\n'; }
        k += sprintf(out + k, "%s\r\n", line);
        {   /* copy the rest, dropping an old label= line that sits directly under the header or anywhere in this section */
            char *q = eol;
            while (*q) {
                char *e = strchr(q, '\n'); size_t ll = e ? (size_t)(e - q) + 1 : strlen(q);
                if (q[0] == '[') { memcpy(out + k, q, strlen(q)); k += strlen(q); break; }          /* next section: keep everything */
                if (!_strnicmp(q, "label=", 6)) { q += ll; continue; }
                memcpy(out + k, q, ll); k += ll; q += ll;
            }
        }
        out[k] = '\0'; n = (DWORD)k;
    }
    f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) { DWORD wr; WriteFile(f, out, n, &wr, NULL); CloseHandle(f); }
    free(buf); free(out);
}

static void prof_save(int p)
{
    char path[MAX_PATH], sec[32], key[32], val[48];
    int i;
    CreateDirectoryA(g->data_dir, NULL);
    prof_path(path, sizeof(path));
    sprintf(sec, "Profile%d", p + 1);
    prof_label_write(p);                         /* keeps label= as the first line of the section */
#define WI(k, v) do { sprintf(key, "%s", k); sprintf(val, "%d", (int)(v)); WritePrivateProfileStringA(sec, key, val, path); } while (0)
    WI("saved", 1); WI("rate", d.rate_i); WI("sens", d.sens); WI("prec", d.prec);
    WI("scroll", d.scroll); WI("spage", d.spage); WI("dbl", d.dbl);
    for (i = 0; i < 4; i++) {
        sprintf(key, "dpi%d", i); sprintf(val, "%d,%d", d.dpi_idx[i], d.dpi_en[i]);
        WritePrivateProfileStringA(sec, key, val, path);
    }
    for (i = 0; i < 4; i++) {
        sprintf(key, "rgb%d", i); sprintf(val, "%d,%d,%d", d.rgb[i][0], d.rgb[i][1], d.rgb[i][2]);
        WritePrivateProfileStringA(sec, key, val, path);
    }
    WI("mode", d.led_mode); WI("bright", d.led_bright); WI("breath", d.led_breath);
    WI("hz", d.blink_hz); WI("times", d.blink_times); WI("fx", d.blink_fx);
    WI("p0", d.blink_par[0]); WI("p1", d.blink_par[1]); WI("p2", d.blink_par[2]);
#undef WI
}

static int prof_load(int p)
{
    char path[MAX_PATH], sec[32], key[32], val[48];
    int i, a, b;
    prof_path(path, sizeof(path));
    sprintf(sec, "Profile%d", p + 1);
    if (!GetPrivateProfileIntA(sec, "saved", 0, path)) return 0;
#define RI(k, def) (int)GetPrivateProfileIntA(sec, k, def, path)
    d.rate_i = RI("rate", d.rate_i); d.sens = RI("sens", d.sens); d.prec = RI("prec", d.prec);
    d.scroll = RI("scroll", d.scroll); d.spage = RI("spage", d.spage); d.dbl = RI("dbl", d.dbl);
    for (i = 0; i < 4; i++) {
        sprintf(key, "dpi%d", i);
        GetPrivateProfileStringA(sec, key, "", val, sizeof(val), path);
        if (sscanf(val, "%d,%d", &a, &b) == 2 && a >= 0 && a <= 9) { d.dpi_idx[i] = a; d.dpi_en[i] = b ? 1 : 0; }
    }
    for (i = 0; i < 4; i++) {
        int r3, g3, b3;
        sprintf(key, "rgb%d", i);
        GetPrivateProfileStringA(sec, key, "", val, sizeof(val), path);
        if (sscanf(val, "%d,%d,%d", &r3, &g3, &b3) == 3) { d.rgb[i][0] = r3 & 255; d.rgb[i][1] = g3 & 255; d.rgb[i][2] = b3 & 255; }
    }
    d.led_mode = RI("mode", d.led_mode); d.led_bright = RI("bright", d.led_bright);
    d.led_breath = RI("breath", d.led_breath); d.blink_hz = RI("hz", d.blink_hz);
    d.blink_times = RI("times", d.blink_times); d.blink_fx = RI("fx", d.blink_fx);
    d.blink_par[0] = RI("p0", d.blink_par[0]); d.blink_par[1] = RI("p1", d.blink_par[1]);
    d.blink_par[2] = RI("p2", d.blink_par[2]);
#undef RI
    if (d.rate_i < 0 || d.rate_i > 3) d.rate_i = 2;
    d.rate_dirty = d.dpi_dirty = d.led_dirty = d.rgb_dirty = 1;
    return 1;
}

/* ---- text / drawing helpers ---------------------------------------------- */
static void T(HDC dc, HFONT f, COLORREF c, int x, int y, int al, const char *s)
{
    RECT r; HGDIOBJ old; UINT fl;
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, c);
    old = SelectObject(dc, f);
    r.top = y - 12; r.bottom = y + 12;
    if (al == 0)      { r.left = x;       r.right = x + 700; fl = DT_LEFT; }
    else if (al == 1) { r.left = x - 350; r.right = x + 350; fl = DT_CENTER; }
    else              { r.left = x - 700; r.right = x;       fl = DT_RIGHT; }
    DrawTextA(dc, s, -1, &r, fl | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
    SelectObject(dc, old);
}

static void skin_ctr(HDC dc, int s, int cx, int cy)
{
    skin_draw(dc, &sk[s], cx - sk[s].w / 2, cy - sk[s].h / 2);
}

static void group_box(HDC dc, int x0, int y0, int x1, int y1, const char *title, int tcx)
{
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(53, 52, 60));
    HGDIOBJ old = SelectObject(dc, pen);
    SIZE sz;
    HGDIOBJ of = SelectObject(dc, f_lbl);
    GetTextExtentPoint32A(dc, title, (int)strlen(title), &sz);
    SelectObject(dc, of);
    MoveToEx(dc, x0, y0, NULL); LineTo(dc, tcx - sz.cx / 2 - 8, y0);
    MoveToEx(dc, tcx + sz.cx / 2 + 8, y0, NULL); LineTo(dc, x1, y0);
    MoveToEx(dc, x0, y0, NULL); LineTo(dc, x0, y1);
    LineTo(dc, x1, y1); LineTo(dc, x1, y0);
    SelectObject(dc, old); DeleteObject(pen);
    T(dc, f_lbl, RGB(212, 212, 212), tcx, y0, 1, title);
}

static void fill(HDC dc, int x, int y, int w, int h, COLORREF c)
{
    RECT r; HBRUSH b = CreateSolidBrush(c);
    r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
    FillRect(dc, &r, b); DeleteObject(b);
}

/* ---- slider helpers ------------------------------------------------------- */
static double slider_frac(int id)
{
    double f = 0.0;
    switch (id) {
    case C_S_RATE:   f = d.rate_i / 3.0; break;
    case C_S_SENS:   f = d.sens / 20.0; break;
    case C_S_SCROLL: f = (d.scroll - 1) / 9.0; break;
    case C_S_DBL:    f = (d.dbl - 100) / 800.0; break;
    }
    if (f < 0.0) f = 0.0;
    if (f > 1.0) f = 1.0;
    return f;
}

static void slider_from_x(int id, int x)
{
    double f = (double)(x - SL_X0) / (double)(SL_X1 - SL_X0);
    int v;
    if (f < 0.0) f = 0.0;
    if (f > 1.0) f = 1.0;
    switch (id) {
    case C_S_RATE:
        v = (int)(f * 3.0 + 0.5); if (v != d.rate_i) { d.rate_i = v; d.rate_dirty = 1; } break;
    case C_S_SENS:
        v = (int)(f * 20.0 + 0.5); if (v < 1) v = 1; d.sens = v; break;
    case C_S_SCROLL:
        v = 1 + (int)(f * 9.0 + 0.5); d.scroll = v; break;
    case C_S_DBL:
        v = 100 + (int)(f * 800.0 + 0.5); v = ((v + 5) / 10) * 10;
        if (v < 200) v = 200;
        if (v > 900) v = 900;
        d.dbl = v; break;
    default:
        if (id >= C_DSL0 && id <= C_DSL3) {
            int r = id - C_DSL0;
            v = (int)((double)(x - DPI_X0) / DPI_STEP + 0.5);
            if (v < 0) v = 0;
            if (v > 9) v = 9;
            if (v != d.dpi_idx[r]) { d.dpi_idx[r] = v; d.dpi_dirty = 1; }
        }
    }
}

/* ---- combos ------------------------------------------------------------------- */
static int cb_group(int id)      /* which led_mode the combo belongs to, or -9 */
{
    switch (id) {
    case C_CB_BRIGHT: return 0;
    case C_CB_BSPEED: return 1;
    case C_CB_FREQ: case C_CB_TIMES: case C_CB_FX1: case C_CB_FX1P: return 2;
    }
    return -9;
}

static int cb_count(int id)
{
    switch (id) {
    case C_CB_BRIGHT: return 10;
    case C_CB_BSPEED: return 5;
    case C_CB_FREQ: case C_CB_TIMES: return 10;
    case C_CB_FX1: return 3;
    case C_CB_FX1P: return d.blink_fx == 0 ? 5 : d.blink_fx == 1 ? 10 : 12;
    case C_MCB_INS: return 6;
    }
    return 0;
}

static void cb_item(int id, int i, char *o)
{
    static const char *fxn[3] = { "Respiration", "Steady", "Neon" };
    static const char *insn[6] = { "Key down", "Key up", "Delay", "Left button", "Right button", "Middle button" };
    switch (id) {
    case C_MCB_INS: strcpy(o, insn[i]); break;
    case C_CB_BRIGHT: sprintf(o, "%d%%", i >= 9 ? 100 : 5 + i * 10); break;
    case C_CB_BSPEED: sprintf(o, "%d S", i + 4); break;
    case C_CB_FREQ:   sprintf(o, "%d Hz", i + 1); break;
    case C_CB_TIMES:  sprintf(o, "%d", i + 1); break;
    case C_CB_FX1:    strcpy(o, fxn[i]); break;
    case C_CB_FX1P:
        if (d.blink_fx == 0)      sprintf(o, "%d S", i + 4);
        else if (d.blink_fx == 1) sprintf(o, "%d%%", i >= 9 ? 100 : 5 + i * 10);
        else                      sprintf(o, "%.1f S", (i + 4) / 2.0);
        break;
    default: o[0] = '\0';
    }
}

static int cb_cur(int id)
{
    int gr = cb_group(id);
    if (gr == -9 || d.led_mode != gr) return -1;
    switch (id) {
    case C_CB_BRIGHT: return d.led_bright - 1;
    case C_CB_BSPEED: return d.led_breath - 1;
    case C_CB_FREQ:   return d.blink_hz - 1;
    case C_CB_TIMES:  return d.blink_times - 1;
    case C_CB_FX1:    return d.blink_fx;
    case C_CB_FX1P:
        if (d.blink_fx == 0) return d.blink_par[0] - 1;
        if (d.blink_fx == 1) return d.blink_par[1] - 1;
        return d.blink_par[2] - 4;
    }
    return -1;
}

static void macro_insert(int i);
static void cb_pick(int id, int i)
{
    int gr = cb_group(id);
    if (id == C_MCB_INS) { macro_insert(i); return; }
    if (gr == -9) return;
    d.led_mode = gr; d.led_dirty = 1;
    switch (id) {
    case C_CB_BRIGHT: d.led_bright = i + 1; break;
    case C_CB_BSPEED: d.led_breath = i + 1; break;
    case C_CB_FREQ:   d.blink_hz = i + 1; break;
    case C_CB_TIMES:  d.blink_times = i + 1; break;
    case C_CB_FX1:    d.blink_fx = i; break;
    case C_CB_FX1P:
        if (d.blink_fx == 0) d.blink_par[0] = i + 1;
        else if (d.blink_fx == 1) d.blink_par[1] = i + 1;
        else d.blink_par[2] = i + 4;
        break;
    }
}

/* ---- drop-down popup ---------------------------------------------------------- */
#define DROP_ITEM_H 20
static HWND g_drop = NULL;
static int  drop_n = 0, drop_hot = -1, drop_id = -1;

static void drop_close(void)
{
    if (g_drop) { HWND h = g_drop; g_drop = NULL; ReleaseCapture(); DestroyWindow(h); }
    open_cb = -1; drop_id = -1;
    if (g_hwnd) InvalidateRect(g_hwnd, NULL, FALSE);
}

static LRESULT CALLBACK DropProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; int i; char t[40];
        GetClientRect(h, &rc);
        fill(dc, 0, 0, rc.right, rc.bottom, RGB(75, 77, 86));
        for (i = 0; i < drop_n; i++) {
            if (i == drop_hot) fill(dc, 1, 1 + i * DROP_ITEM_H, rc.right - 2, DROP_ITEM_H, RGB(130, 28, 28));
            cb_item(drop_id, i, t);
            T(dc, f_b12, RGB(225, 225, 225), rc.right / 2, 1 + i * DROP_ITEM_H + DROP_ITEM_H / 2, 1, t);
        }
        { HBRUSH b = CreateSolidBrush(RGB(30, 30, 34)); FrameRect(dc, &rc, b); DeleteObject(b); }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int y = (short)HIWORD(l), i = (y - 1) / DROP_ITEM_H;
        if (i < 0 || i >= drop_n) i = -1;
        if (i != drop_hot) { drop_hot = i; InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        RECT rc; POINT p; int i, id = drop_id;
        GetClientRect(h, &rc);
        p.x = (short)LOWORD(l); p.y = (short)HIWORD(l);
        i = (p.y - 1) / DROP_ITEM_H;
        if (PtInRect(&rc, p) && i >= 0 && i < drop_n) {
            drop_close();
            PostMessage(g_hwnd, WM_APP + 1, (WPARAM)id, (LPARAM)i);
        } else {
            drop_close();
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (w == VK_ESCAPE) drop_close();
        return 0;
    case WM_KILLFOCUS:
        if (g_drop == h) drop_close();
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

static void open_combo(int id)
{
    POINT p; int n = cb_count(id), vis;
    if (n <= 0) { set_msg("This lighting mode is not decoded yet."); return; }
    drop_close();
    open_cb = id; drop_id = id; drop_n = n; drop_hot = cb_cur(id);
    p.x = g_ox + (int)(ctl[id].x * g_sc); p.y = g_oy + (int)((ctl[id].y + ctl[id].h - 1) * g_sc);
    ClientToScreen(g_hwnd, &p);
    vis = n * DROP_ITEM_H + 2;
    g_drop = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, "OemDrvDrop", "", WS_POPUP,
                             p.x + 1, p.y, (int)(ctl[id].w * g_sc) - 2, vis, g_hwnd, NULL,
                             GetModuleHandleA(NULL), NULL);
    ShowWindow(g_drop, SW_SHOW);
    SetFocus(g_drop);
    SetCapture(g_drop);
    InvalidateRect(g_hwnd, NULL, FALSE);
}

/* ---- on-screen DPI pop-up (like the original's Pop=1) ------------------------ */
static HWND g_pop = NULL;
static char pop_l1[24], pop_l2[24];
static int  stage_last = -1, stage_pend = -1;
static int  cur_stage = -1;                     /* mouse's active DPI stage 0..3, -1 unknown */
static HFONT f_pop1 = NULL, f_pop2 = NULL;

static LRESULT CALLBACK PopProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        fill(dc, 0, 0, rc.right, rc.bottom, RGB(24, 24, 28));
        T(dc, f_pop1, RGB(235, 235, 235), rc.right / 2, 30, 1, pop_l1);
        T(dc, f_pop2, RGB(0, 170, 215), rc.right / 2, 72, 1, pop_l2);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_TIMER:
        KillTimer(h, 1);
        ShowWindow(h, SW_HIDE);
        return 0;
    case WM_ERASEBKGND: return 1;
    }
    return DefWindowProcA(h, m, w, l);
}

static void show_pop(int stage, int dpi)
{
    if (!g_pop) {
        g_pop = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT,
                                "OemDrvPop", "", WS_POPUP, 0, 56, 190, 110, NULL, NULL,
                                GetModuleHandleA(NULL), NULL);
        if (!g_pop) return;
        SetLayeredWindowAttributes(g_pop, 0, 215, LWA_ALPHA);
    }
    sprintf(pop_l1, "DPI-%d", stage + 1);
    sprintf(pop_l2, "%d", dpi);
    SetWindowPos(g_pop, HWND_TOPMOST, 0, 56, 190, 110, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_pop, NULL, FALSE);
    SetTimer(g_pop, 1, 1600, NULL);
}

/* poll the mouse's current-stage nibble (config byte 0x46, high nibble);
 * a change that holds for two polls in a row means the DPI button was pressed */
static void poll_stage(void)
{
    unsigned char b[PR_CFG_LEN + 1];
    int cur, idx;
    if (!g || !g->dev.found) return;
    if (drag >= 0 || g_drop) return;
    memset(b, 0, sizeof(b));
    if (hid_get_feature(&g->dev, PR_REPID_CONFIG, b, PR_CFG_LEN + 1) != 0) return;
    if (memcmp(b + 1 + PR_CFG_OFF_PSD, PR_PSD, PR_PSD_LEN) != 0) return;     /* noisy read */
    cur = (b[1 + PR_CFG_OFF_PROFILE] >> 4) & 0x0F;      /* 1..4 = stage 1..4 (musgwatch 04:27) */
    if (cur < 1 || cur > 4) return;
    cur--;
    if (stage_last < 0) { stage_last = cur; stage_pend = -1; cur_stage = cur; InvalidateRect(g_hwnd, NULL, FALSE); return; }
    if (cur == stage_last) { stage_pend = -1; return; }
    if (cur != stage_pend) { stage_pend = cur; return; }
    stage_last = cur; stage_pend = -1; cur_stage = cur;
    InvalidateRect(g_hwnd, NULL, FALSE);
    idx = b[1 + PR_CFG_OFF_DPI + cur] & 0x7F;
    app_log("stage nibble now %d (dpi code %d)", cur, idx);
    if (g->cfg.pop) show_pop(cur, dpi_value(idx > 9 ? 9 : idx));
}

/* ---- painting ------------------------------------------------------------------ */
static const char *km_label(int i);
static const char *key_name(int i)
{
    static const char *def[7] = { "tc_click", "tc_menu", "tc_middle", "tc_back", "tc_forward", "tc_fire", "tc_dpiloop" };
    static const char *fb[7] = { "Left button", "Right button", "Middle button", "Back", "Forward", "Fire key", "DPI Loop" };
    const char *k = km_label(i);
    if (k) return k;
    return lab(def[i], fb[i]);
}

static COLORREF btn_color(int id)
{
    if (down == id && hot == id) return CLR_CYAN;
    if (hot == id) return CLR_OV;
    return CLR_NR;
}

static void draw_checkbox(HDC dc, int id, int checked, int cx, int cy)
{
    skin_ctr(dc, checked ? SK_CHECK_D : (hot == id ? SK_CHECK_O : SK_CHECK_N), cx, cy);
}

static void draw_combo(HDC dc, int id, const char *text)
{
    int s = (open_cb == id) ? SK_COMBO_D : (hot == id ? SK_COMBO_O : SK_COMBO_N);
    skin_draw(dc, &sk[s], ctl[id].x, ctl[id].y);
    if (text && text[0]) T(dc, f_b12, RGB(225, 225, 225), ctl[id].x + 12, ctl[id].y + 14, 0, text);
}

static void draw_combo_state(HDC dc, int id)
{
    char t[40]; int c = cb_cur(id);
    t[0] = '\0';
    if (c >= 0) cb_item(id, c, t);
    draw_combo(dc, id, t);
}

static void draw_radio(HDC dc, int id, int sel, int cx, int cy)
{
    skin_ctr(dc, sel ? SK_RADIO_D : (hot == id ? SK_RADIO_O : SK_RADIO_N), cx, cy);
}

static void draw_hslider(HDC dc, int id, int y, int n)
{
    int i, tx;
    skin_draw(dc, &sk[SK_BAR2], SL_X0 - 9, y - 6);
    for (i = 0; i < n; i++)
        skin_ctr(dc, SK_DOT, SL_X0 + (int)((SL_X1 - SL_X0) * (double)i / (n - 1) + 0.5), y);
    tx = SL_X0 + (int)((SL_X1 - SL_X0) * slider_frac(id) + 0.5);
    skin_ctr(dc, SK_SLIDER, tx, y);
}

/* "Build 20261229.1442" -- from the compile date/time */
static const char *build_stamp(void)
{
    static char bn[40];
    if (!bn[0]) {
        static const char *mo = "JanFebMarAprMayJunJulAugSepOctNovDec";
        const char *dt = __DATE__, *tm = __TIME__;
        int mi = 0, k;
        for (k = 0; k < 12; k++) if (strncmp(dt, mo + k * 3, 3) == 0) mi = k + 1;
        sprintf(bn, "Build %.4s%02d%02d.%.2s%.2s", dt + 7, mi,
                (dt[4] == ' ' ? dt[5] - '0' : (dt[4] - '0') * 10 + dt[5] - '0'), tm, tm + 3);
    }
    return bn;
}

static void paint_common(HDC dc)
{
    static const char *tabtag[4] = { "tc_page1", "tc_page2", "tc_page3", "tc_page4" };
    static const char *tabfb[4]  = { "Main", "Advanced", "Macro", "Support" };
    static const int   tabx[4]   = { 101, 251, 736, 888 };
    int i;

    skin_draw(dc, &sk[SK_FRAME], 0, 0);
    T(dc, f_b12, RGB(214, 150, 125), 56, 25, 0, "Version " CLONE_VER);      /* right of the top-left screw */
    skin_draw(dc, &sk[cur_page == P_MAIN ? SK_BG_KEY : (cur_page == P_SUP ? SK_BG_SUP : SK_BG_BK)], 37, 93);

    skin_ctr(dc, down == C_MIN && hot == C_MIN ? SK_MIN_D : (hot == C_MIN ? SK_MIN_O : SK_MIN_N), 900, 22);
    skin_ctr(dc, down == C_EXIT && hot == C_EXIT ? SK_EXIT_D : (hot == C_EXIT ? SK_EXIT_O : SK_EXIT_N), 927, 22);

    {
        int mx = ctl[C_MAX].x, my = ctl[C_MAX].y, s_;
        COLORREF bgc; HBRUSH bb; HPEN wp; HGDIOBJ op, ob; RECT gr;
        s_ = (down == C_MAX && hot == C_MAX) ? SK_MIN_D : (hot == C_MAX ? SK_MIN_O : SK_MIN_N);
        skin_draw(dc, &sk[s_], mx, my);
        bgc = GetPixel(dc, mx + 3, my + 3);
        bb = CreateSolidBrush(bgc);
        gr.left = mx + 3; gr.right = mx + 19; gr.top = my + 3; gr.bottom = my + 19;
        FillRect(dc, &gr, bb); DeleteObject(bb);
        wp = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
        op = SelectObject(dc, wp); ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        if (!g_full) Rectangle(dc, mx + 6, my + 6, mx + 16, my + 16);
        else { Rectangle(dc, mx + 5, my + 8, mx + 14, my + 17); MoveToEx(dc, mx + 8, my + 7, NULL); LineTo(dc, mx + 17, my + 7); LineTo(dc, mx + 17, my + 14); MoveToEx(dc, mx + 8, my + 6, NULL); LineTo(dc, mx + 17, my + 6); }
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(wp);
    }

    for (i = 0; i < 4; i++) {
        COLORREF c = (i == cur_page) ? CLR_CYAN : (hot == C_TAB0 + i ? CLR_OV : CLR_NR);
        T(dc, f_b14, c, tabx[i], 67, 1, lab(tabtag[i], tabfb[i]));
    }

    for (i = 0; i < N_PROF; i++) {
        int id = C_PROF0 + i, s;
        COLORREF c;
        if (i == cur_prof) { s = SK_PROF_D; c = CLR_CYAN; }
        else if (hot == id) { s = SK_PROF_O; c = CLR_OV; }
        else { s = SK_PROF_N; c = RGB(235, 235, 235); }
        skin_draw(dc, &sk[s], ctl[id].x, ctl[id].y);
        {   /* caption: the profile's label, clipped with an ellipsis if it is too wide */
            RECT tr; HGDIOBJ of = SelectObject(dc, f_b12);
            tr.left = ctl[id].x + 6; tr.right = ctl[id].x + ctl[id].w - 6; tr.top = ctl[id].y; tr.bottom = ctl[id].y + ctl[id].h;
            SetBkMode(dc, TRANSPARENT); SetTextColor(dc, c);
            DrawTextA(dc, prof_lbl[i], -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
            SelectObject(dc, of);
        }
    }

    skin_draw(dc, &sk[SK_APPLY_N], 715, 646);
    for (i = 0; i < 3; i++) {
        int id = C_RESTORE + i;
        if (hot == id || down == id)
            skin_draw_part(dc, &sk[(down == id && hot == id) ? SK_APPLY_D : SK_APPLY_O],
                           ctl[id].x, 646, i * 77, 77);
        T(dc, f_b12, btn_color(id), 754 + i * 77, 666, 1,
          lab(i == 0 ? "tc_restore" : i == 1 ? "tc_apply" : "tc_cancel",
              i == 0 ? "Restore" : i == 1 ? "Apply" : "Cancel"));
    }

    {
        RECT r; HGDIOBJ old;
        r.left = 52; r.top = 660; r.right = 349; r.bottom = 682;
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(200, 200, 205));
        old = SelectObject(dc, f_lbl);
        DrawTextA(dc, msg[0] ? msg : "MUSG-05 Gaming Mouse settings utility", -1, &r,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        /* build stamp, right-aligned in the footer, dimmer than the version */
        r.left = 440; r.right = 700;
        SetTextColor(dc, RGB(120, 124, 132));
        DrawTextA(dc, build_stamp(), -1, &r, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, old);
    }
}

/* ---- live button status (Raw Input from the mouse's own HID interfaces) -----
 * What each physical button sends depends on its assignment, which lives in the
 * mouse's key table (report 6): entry n at data[0x401+4*(n-1)] = { type<<4|n, b1, b2, b3 }.
 * type 1 mouse button (b1: f0 L, f1 R, f2 M, f3 back, f4 forward)   -> mouse flags
 * type 3 three click, type 4 DPI (b1: 00 loop, 20 +, 40 -)          -> burst / vendor event
 * type 7 multimedia / app launch (b1..b3 = consumer bitmap)         -> consumer HID report
 * (log offsets from musgwatch are +1 because they count the report id.)             */
static unsigned g_btn = 0;          /* bit n = mouse button n+1 is down */
static DWORD    g_pulse[7];         /* tick when a momentary press ends (0 = none) */
static DWORD    g_ldn[3];           /* last three left-button press times */
static int      g_rawlog = 0;       /* lines written to oemdrv_log.txt  */
static HANDLE   g_rdev = NULL; static int g_rdev_ok = 0;
static int      km_ok = 0;
static unsigned char km_t[7] = { 1, 1, 1, 1, 1, 3, 4 };
static unsigned char km_a[7] = { 0xf0, 0xf1, 0xf2, 0xf4, 0xf3, 0, 0 };
static unsigned char km_b[7], km_c[7];
static unsigned char kd_t[7] = { 1, 1, 1, 1, 1, 3, 4 };   /* draft assignment per button */
static unsigned char kd_a[7] = { 0xf0, 0xf1, 0xf2, 0xf4, 0xf3, 0, 0 };
static unsigned char kd_b[7], kd_c[7];
static int keys_dirty = 0;

/* ---- macros: clone-side definitions, compiled into the mouse's 8 macro slots ----
 * Mouse format (decoded from the original app's writes):
 *   key table data[0x001..0x3FF] = 8 slots of 128 bytes (slot k at 0x001 + 0x80*(k-1)).
 *   slot byte 0 = cycle count; then pairs [v,key]: v bit7 = key release, v&0x7f = delay
 *   AFTER the event in 10 ms units (min 1).  A delay over 1270 ms is written as
 *   v&0x7f = ms%100 followed by an extra pair [ms/100, 0x03].
 *   Mouse buttons are the same pairs with key 0xf0/0xf1/0xf2.
 *   button entry = [0x90|button, (slot<<4)|mode, 0, 0], mode 1 = N times,
 *   4 = until key released, 2 = until any key pressed.                          */
#define MC_MAX 16
#define ME_MAX 200
#define MS_SLOT_BYTES 128
#define MS_SLOT_USE 127
enum { MK_DN, MK_UP, MK_DELAY, MK_MDN, MK_MUP };
typedef struct { unsigned char kind, code; unsigned short ms; } MEv;
typedef struct { char name[24]; int mode, times, n; MEv ev[ME_MAX]; } Mac;   /* mode 0 until released, 1 until any key, 2 times */
static Mac macs[MC_MAX];
static int n_mac = 0;
static int kd_mac[7] = { -1, -1, -1, -1, -1, -1, -1 };   /* draft: clone macro on each button */
static int km_mac[7] = { -1, -1, -1, -1, -1, -1, -1 };   /* as found on the mouse             */
static const char *hid_key_name(int u, char *tmp);
static int m_sel = -1, e_sel = -1, m_top = 0, e_top = 0;

static const char *hid_name_ex(int c, char *tmp)
{
    static const char *mn[8] = { "L-Ctrl", "L-Shift", "L-Alt", "L-Win", "R-Ctrl", "R-Shift", "R-Alt", "R-Win" };
    if (c >= 0xe0 && c <= 0xe7) return mn[c - 0xe0];
    return hid_key_name(c, tmp);
}

static void mac_path(char *o, int n) { _snprintf(o, n, "%s\\macros.ini", g->data_dir); o[n - 1] = '\0'; }

static void mac_ev_str(const Mac *m, char *o, int n)
{
    int i, l = 0; o[0] = '\0';
    for (i = 0; i < m->n; i++) {
        char t[16]; const MEv *e = &m->ev[i];
        if (e->kind == MK_DELAY) sprintf(t, "W%u", (unsigned)e->ms);
        else sprintf(t, "%c%02X", "KkWBb"[e->kind], (unsigned)e->code);
        if (l + (int)strlen(t) + 2 >= n) break;
        if (l) o[l++] = ',';
        strcpy(o + l, t); l += (int)strlen(t);
    }
}

static void mac_save(void)
{
    char f[MAX_PATH], k[24], buf[4096]; int i;
    CreateDirectoryA(g->data_dir, NULL);
    mac_path(f, sizeof(f));
    sprintf(buf, "%d", n_mac);
    WritePrivateProfileStringA("Macros", "Count", buf, f);
    for (i = 0; i < MC_MAX; i++) {
        sprintf(k, "Macro%d", i + 1);
        if (i >= n_mac) { WritePrivateProfileStringA(k, NULL, NULL, f); continue; }
        WritePrivateProfileStringA(k, "name", macs[i].name, f);
        sprintf(buf, "%d", macs[i].mode);  WritePrivateProfileStringA(k, "mode", buf, f);
        sprintf(buf, "%d", macs[i].times); WritePrivateProfileStringA(k, "times", buf, f);
        mac_ev_str(&macs[i], buf, sizeof(buf));
        WritePrivateProfileStringA(k, "events", buf, f);
    }
}

static void mac_load(void)
{
    char f[MAX_PATH], k[24], buf[4096], *p; int i, c;
    mac_path(f, sizeof(f));
    n_mac = 0;
    c = GetPrivateProfileIntA("Macros", "Count", 0, f);
    if (c > MC_MAX) c = MC_MAX;
    for (i = 0; i < c; i++) {
        Mac *m = &macs[n_mac];
        sprintf(k, "Macro%d", i + 1);
        memset(m, 0, sizeof(*m));
        GetPrivateProfileStringA(k, "name", "", m->name, sizeof(m->name), f);
        if (!m->name[0]) continue;
        m->mode = GetPrivateProfileIntA(k, "mode", 2, f);
        if (m->mode < 0 || m->mode > 2) m->mode = 2;
        m->times = GetPrivateProfileIntA(k, "times", 1, f);
        if (m->times < 1) m->times = 1;
        if (m->times > 255) m->times = 255;
        GetPrivateProfileStringA(k, "events", "", buf, sizeof(buf), f);
        p = buf;
        while (*p && m->n < ME_MAX) {
            MEv *e = &m->ev[m->n]; char c0 = *p; unsigned v = 0;
            if (c0 == 'W') { v = (unsigned)atoi(p + 1); e->kind = MK_DELAY; e->ms = (unsigned short)(v > 65535 ? 65535 : v); m->n++; }
            else if (c0 == 'K' || c0 == 'k' || c0 == 'B' || c0 == 'b') {
                sscanf(p + 1, "%x", &v);
                e->kind = (unsigned char)(c0 == 'K' ? MK_DN : c0 == 'k' ? MK_UP : c0 == 'B' ? MK_MDN : MK_MUP);
                e->code = (unsigned char)v; m->n++;
            }
            while (*p && *p != ',') p++;
            if (*p == ',') p++;
        }
        n_mac++;
    }
}

static int mac_find(const char *nm)
{
    int i;
    if (!nm[0]) return -1;
    for (i = 0; i < n_mac; i++) if (lstrcmpiA(macs[i].name, nm) == 0) return i;
    return -1;
}

static int mac_modebits(const Mac *m) { return m->mode == 0 ? 4 : (m->mode == 1 ? 2 : 1); }

/* compile into one 128-byte slot image; *used = bytes needed (limit MS_SLOT_USE) */
static int mac_compile(const Mac *m, unsigned char *slot, int *used, char *why, int wn)
{
    unsigned char buf[1100]; int i, j, n = 1, total, up, hi, lo;
    memset(buf, 0, sizeof(buf));
    buf[0] = (unsigned char)(m->mode == 2 ? m->times : 1);
    if (!buf[0]) buf[0] = 1;
    for (i = 0; i < m->n; i++) {
        const MEv *e = &m->ev[i];
        if (e->kind == MK_DELAY) continue;
        total = 0;
        for (j = i + 1; j < m->n && m->ev[j].kind == MK_DELAY; j++) total += m->ev[j].ms;
        up = (e->kind == MK_UP || e->kind == MK_MUP);
        if (total < 10) total = 10;
        hi = 0;
        if (total <= 1270) lo = total / 10;
        else { hi = total / 100; if (hi > 127) { hi = 127; lo = 99; } else lo = total % 100; }
        buf[n++] = (unsigned char)((up ? 0x80 : 0) | lo);
        buf[n++] = e->code;
        if (hi) { buf[n++] = (unsigned char)hi; buf[n++] = 0x03; }
    }
    if (used) *used = n;
    if (n == 1) { if (why) { _snprintf(why, wn, "Macro \"%s\" has no key events", m->name); why[wn - 1] = '\0'; } return -1; }
    if (n > MS_SLOT_USE) {
        if (why) { _snprintf(why, wn, "Macro \"%s\" is too long for the mouse (%d of %d bytes)", m->name, n, MS_SLOT_USE); why[wn - 1] = '\0'; }
        return -1;
    }
    if (slot) { memset(slot, 0, MS_SLOT_BYTES); memcpy(slot, buf, n); }
    return 0;
}

static void assign_save(const int *mm)
{
    char f[MAX_PATH], k[24]; int i;
    CreateDirectoryA(g->data_dir, NULL);
    mac_path(f, sizeof(f));
    for (i = 0; i < 7; i++) {
        sprintf(k, "Button%d", i + 1);
        WritePrivateProfileStringA("Assign", k, (mm[i] >= 0 && mm[i] < n_mac) ? macs[mm[i]].name : "", f);
    }
}

/* tbl = key table data bytes (report id removed): which buttons run a macro we know? */
static void mac_match(const unsigned char *tbl)
{
    char f[MAX_PATH], k[24], nm[24]; unsigned char sl[MS_SLOT_BYTES]; int i;
    mac_path(f, sizeof(f));
    for (i = 0; i < 7; i++) {
        const unsigned char *e = tbl + 0x401 + 4 * i; int s, idx;
        km_mac[i] = -1;
        if ((e[0] >> 4) != 9) continue;
        s = e[1] >> 4;
        if (s < 1 || s > 8) continue;
        sprintf(k, "Button%d", i + 1);
        GetPrivateProfileStringA("Assign", k, "", nm, sizeof(nm), f);
        idx = mac_find(nm);
        if (idx < 0) continue;
        if (mac_compile(&macs[idx], sl, NULL, NULL, 0) != 0) continue;
        if (memcmp(sl, tbl + 1 + MS_SLOT_BYTES * (s - 1), MS_SLOT_USE) != 0) continue;
        if ((e[1] & 15) != mac_modebits(&macs[idx])) continue;
        km_mac[i] = idx;
    }
}

/* macro recording (filled by the record dialog) */
static MEv rec_ev[ME_MAX + 8];
static int rec_n = 0;
static DWORD rec_last = 0;
static unsigned char rec_held[256];

static void rec_key(int kind, int code)
{
    DWORD now = GetTickCount();
    if (code < 1 || code > 255) return;
    if (kind == MK_UP && !rec_held[code]) return;
    if (kind == MK_DN && rec_held[code]) return;
    if (rec_n + 3 >= ME_MAX) return;
    if (rec_n > 0 && d.m_auto) {
        DWORD diff = now - rec_last;
        if (diff >= 10) {
            if (diff > 12700) diff = 12700;
            rec_ev[rec_n].kind = MK_DELAY; rec_ev[rec_n].code = 0; rec_ev[rec_n].ms = (unsigned short)diff; rec_n++;
        }
    }
    rec_ev[rec_n].kind = (unsigned char)kind; rec_ev[rec_n].code = (unsigned char)code; rec_ev[rec_n].ms = 0; rec_n++;
    rec_held[code] = (unsigned char)(kind == MK_DN);
    rec_last = now;
}

/* "Run program": the mouse is set to send a spare key (F13..F19, one per button)
   and this app catches it as a global hot key and starts the program.  The
   program paths live in Data\runprogram.ini.  The app must be running.      */
#define RP_KEY0 0x68                       /* HID usage of F13; button n sends F13+n */
#define RP_HOTID 100
#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif
static char rp_path[7][MAX_PATH];
static void rp_register(void);
static int      ev_stage = -1;

static void btn_pulse(int i, DWORD ms)
{
    g_pulse[i] = GetTickCount() + ms; if (!g_pulse[i]) g_pulse[i] = 1;
    SetTimer(g_hwnd, 3, 40, NULL);
    InvalidateRect(g_hwnd, NULL, FALSE);
}
static unsigned btn_shown(void)
{
    unsigned m = g_btn; int i; DWORD now = GetTickCount();
    for (i = 0; i < 7; i++) if (g_pulse[i] && (long)(g_pulse[i] - now) > 0) m |= 1u << i;
    return m;
}
static void btn_set(int i, int down)
{
    if (down) g_btn |= (1u << i); else g_btn &= ~(1u << i);
}

static void km_load(void)
{
    static unsigned char b[1200]; int tr, i, ok;
    if (!g->dev.found) return;
    for (tr = 0; tr < 8; tr++) {
        memset(b, 0, sizeof(b)); b[0] = PR_REPID_KEYS;
        if (hid_get_feature(&g->dev, PR_REPID_KEYS, b, PR_FEAT_KEYS) != 0) continue;
        ok = 1;
        for (i = 0; i < 7; i++) {
            unsigned char t = b[1 + 0x401 + 4 * i];
            if ((t & 0x0F) != i + 1 || (t >> 4) < 1 || (t >> 4) > 9) ok = 0;
        }
        if (!ok) continue;
        for (i = 0; i < 7; i++) {
            const unsigned char *e = b + 1 + 0x401 + 4 * i;
            km_t[i] = e[0] >> 4; km_a[i] = e[1]; km_b[i] = e[2]; km_c[i] = e[3];
            app_log("key table: button %d = type %d  %02x %02x %02x", i + 1, km_t[i], e[1], e[2], e[3]);
        }
        km_ok = 1;
        mac_match(b + 1);
        if (!keys_dirty) { memcpy(kd_t, km_t, 7); memcpy(kd_a, km_a, 7); memcpy(kd_b, km_b, 7); memcpy(kd_c, km_c, 7); memcpy(kd_mac, km_mac, sizeof(kd_mac)); }
        rp_register();
        return;
    }
    app_log("key table: could not read a clean copy, using defaults");
}

static void rp_file(char *o, int n) { _snprintf(o, n, "%s\\runprogram.ini", g->data_dir); o[n - 1] = '\0'; }
static void rp_load(void)
{
    char f[MAX_PATH], k[24]; int i;
    rp_file(f, sizeof(f));
    for (i = 0; i < 7; i++) { sprintf(k, "Button%d", i + 1); GetPrivateProfileStringA("Run", k, "", rp_path[i], MAX_PATH, f); }
}
static void rp_save(int i)
{
    char f[MAX_PATH], k[24];
    CreateDirectoryA(g->data_dir, NULL);
    rp_file(f, sizeof(f)); sprintf(k, "Button%d", i + 1);
    WritePrivateProfileStringA("Run", k, rp_path[i], f);
}
/* (re)register a global hot key for every button the mouse is set to "Run program" */
static void rp_register(void)
{
    int i;
    if (!g_hwnd) return;
    for (i = 0; i < 7; i++) {
        UnregisterHotKey(g_hwnd, RP_HOTID + i);
        if (km_t[i] == 6 && km_a[i] == 0 && km_b[i] == RP_KEY0 + i && km_c[i] == 0 && rp_path[i][0]) {
            if (!RegisterHotKey(g_hwnd, RP_HOTID + i, MOD_NOREPEAT, VK_F13 + i))
                app_log("run program: could not register F%d for button %d (already used by another program?)", 13 + i, i + 1);
        }
    }
}
static void rp_run(int i)
{
    char dir[MAX_PATH], *sl; char m[160];
    lstrcpynA(dir, rp_path[i], MAX_PATH); sl = strrchr(dir, '\\'); if (sl) *sl = '\0'; else dir[0] = '\0';
    app_log("run program: button %d -> %s", i + 1, rp_path[i]);
    btn_pulse(i, 350);
    if ((INT_PTR)ShellExecuteA(NULL, "open", rp_path[i], NULL, dir[0] ? dir : NULL, SW_SHOWNORMAL) <= 32) {
        _snprintf(m, sizeof(m), "Button %d: could not start %s", i + 1, rp_path[i]); m[sizeof(m) - 1] = '\0'; set_msg(m);
    }
}

static int raw_is_musg(HANDLE hd)
{
    char nm[260]; UINT n = sizeof(nm); int i;
    if (hd == g_rdev) return g_rdev_ok;
    g_rdev = hd; g_rdev_ok = 0;
    if (GetRawInputDeviceInfoA(hd, RIDI_DEVICENAME, nm, &n) == (UINT)-1) return 0;
    for (i = 0; nm[i]; i++) if (nm[i] >= 'A' && nm[i] <= 'Z') nm[i] += 32;
    g_rdev_ok = strstr(nm, "vid_258a&pid_0017") != NULL;
    return g_rdev_ok;
}

static const char *hid_key_name(int u, char *tmp);
static void combo_text(unsigned mod, int k1, int k2, char *o);
static const char *km_label(int i)
{
    unsigned long mk; static char lb[7][96]; char t[16], u[64];
    if (!km_ok) return NULL;
    switch (kd_t[i]) {
    case 1: switch (kd_a[i]) { case 0xf0: return "Left button"; case 0xf1: return "Right button";
            case 0xf2: return "Middle button"; case 0xf3: return "Back"; case 0xf4: return "Forward"; } return NULL;
    case 2: sprintf(lb[i], "Fire key - %s", kd_a[i] >= 0xf0 ? (kd_a[i] == 0xf0 ? "Left button" : kd_a[i] == 0xf1 ? "Right button" : "Middle button") : hid_key_name(kd_a[i], t)); return lb[i];
    case 3: return "Three click";
    case 4:
        if (kd_a[i] & 0x80) { static const int dv[8] = { 600, 800, 1000, 1200, 1800, 2000, 2400, 2800 }; int k = kd_a[i] & 0x7f;
            sprintf(lb[i], "DPI Lock - %d", k < 8 ? dv[k] : 0); return lb[i]; }
        return kd_a[i] == 0x20 ? "DPI +" : (kd_a[i] == 0x40 ? "DPI -" : "DPI Loop");
    case 5: return kd_a[i] == 0x01 ? "Disable" : "RGB ON/OFF";
    case 9:
        if (kd_mac[i] >= 0 && kd_mac[i] < n_mac) sprintf(lb[i], "Macro - %.14s", macs[kd_mac[i]].name);
        else sprintf(lb[i], "Macro (slot %d)", kd_a[i] >> 4);
        return lb[i];
    case 6:
        if (kd_a[i] == 0 && kd_b[i] == RP_KEY0 + i && kd_c[i] == 0 && rp_path[i][0]) {
            const char *fn = strrchr(rp_path[i], '\\');
            sprintf(lb[i], "Run program - %.56s", fn ? fn + 1 : rp_path[i]); return lb[i];
        }
        combo_text(kd_a[i], kd_b[i], kd_c[i], u); sprintf(lb[i], "Key combination - %s", u); return lb[i];
    case 7:
        mk = kd_a[i] | ((unsigned long)kd_b[i] << 8) | ((unsigned long)kd_c[i] << 16);
        switch (mk) { case 0x000008: return "Play/Pause"; case 0x000001: return "Next"; case 0x000002: return "Previous";
            case 0x000004: return "Stop"; case 0x000010: return "Mute"; case 0x000040: return "Volume up";
            case 0x000080: return "Volume down"; case 0x000100: return "Media Player"; case 0x001000: return "Email";
            case 0x002000: return "Calculator"; case 0x000200: return "Explorer"; case 0x020000: return "Home page"; }
        return NULL;
    }
    return NULL;
}

static void raw_register(HWND h)
{
    RAWINPUTDEVICE rd[4];
    rd[0].usUsagePage = 0x01;   rd[0].usUsage = 0x02; /* mouse    */
    rd[1].usUsagePage = 0x01;   rd[1].usUsage = 0x06; /* keyboard */
    rd[2].usUsagePage = 0x0C;   rd[2].usUsage = 0x01; /* consumer */
    rd[3].usUsagePage = 0xFF00; rd[3].usUsage = 0x01; /* vendor   */
    rd[0].dwFlags = rd[1].dwFlags = rd[2].dwFlags = rd[3].dwFlags = RIDEV_INPUTSINK;
    rd[0].hwndTarget = rd[1].hwndTarget = rd[2].hwndTarget = rd[3].hwndTarget = h;
    if (!RegisterRawInputDevices(rd, 4, sizeof(RAWINPUTDEVICE)))
        app_log("RegisterRawInputDevices failed %lu", (unsigned long)GetLastError());
}

/* a mouse-button signal: code = f0 left .. f4 forward */
static void sig_mouse(int code, int down)
{
    int i;
    for (i = 0; i < 7; i++) if (km_t[i] == 1 && km_a[i] == code) btn_set(i, down);
}

static void raw_input(HRAWINPUT hr)
{
    unsigned char buf[512]; UINT n = sizeof(buf); RAWINPUT *ri = (RAWINPUT *)buf;
    unsigned old = g_btn; int i;
    if (GetRawInputData(hr, RID_INPUT, buf, &n, sizeof(RAWINPUTHEADER)) == (UINT)-1) return;
    if (!raw_is_musg(ri->header.hDevice)) return;
    if (ri->header.dwType == RIM_TYPEMOUSE) {
        USHORT f = ri->data.mouse.usButtonFlags;
        static const USHORT fl[5] = { 0x01, 0x04, 0x10, 0x40, 0x100 };   /* L R M X1(back) X2(forward) */
        static const int    cd[5] = { 0xf0, 0xf1, 0xf2, 0xf3, 0xf4 };
        for (i = 0; i < 5; i++) {
            if (f & fl[i])        sig_mouse(cd[i], 1);
            if (f & (fl[i] << 1)) sig_mouse(cd[i], 0);
        }
        if (f & 0x01) {   /* three fast left presses in a row: a "three click" button */
            DWORD now = GetTickCount();
            g_ldn[0] = g_ldn[1]; g_ldn[1] = g_ldn[2]; g_ldn[2] = now;
            if (g_ldn[0] && now - g_ldn[0] < 260 && g_ldn[1] - g_ldn[0] < 130 && now - g_ldn[1] < 130) {
                for (i = 0; i < 7; i++) if (km_t[i] == 3) {
                    int j; btn_pulse(i, 450);
                    for (j = 0; j < 7; j++) if (km_t[j] == 1 && km_a[j] == 0xf0) btn_set(j, 0);
                }
            }
        }
        if (f && g_rawlog < 400) { g_rawlog++; app_log("raw mouse flags=%04x", f); }
    } else if (ri->header.dwType == RIM_TYPEKEYBOARD) {
        if (g_rawlog < 400) { g_rawlog++; app_log("raw kbd vk=%02x make=%02x flags=%x", ri->data.keyboard.VKey, ri->data.keyboard.MakeCode, ri->data.keyboard.Flags); }
    } else if (ri->header.dwType == RIM_TYPEHID) {
        char t[200]; DWORD k, sz = ri->data.hid.dwSizeHid, cnt = ri->data.hid.dwCount, p = 0;
        const unsigned char *r = ri->data.hid.bRawData;
        for (k = 0; k < sz * cnt && k < 24 && p < 190; k++) p += sprintf(t + p, "%02x ", r[k]);
        t[p] = '\0';
        if (sz == 5 && r[0] == 0x07) {                      /* DPI stage changed */
            int st = (r[2] & 0x0F) - 1;
            for (i = 0; i < 7; i++) if (km_t[i] == 4) {
                if (km_a[i] == 0x20 && ev_stage >= 0 && st < ev_stage) continue;   /* DPI+  */
                if (km_a[i] == 0x40 && ev_stage >= 0 && st > ev_stage) continue;   /* DPI-  */
                btn_pulse(i, 350);
            }
            ev_stage = st;
        } else if (sz >= 3 && sz <= 4) {                    /* consumer (multimedia / app launch) */
            const unsigned char *q = r + (sz == 4 ? 1 : 0);
            unsigned long bm = q[0] | ((unsigned long)q[1] << 8) | ((unsigned long)q[2] << 16);
            for (i = 0; i < 7; i++) if (km_t[i] == 7) {
                unsigned long mk = km_a[i] | ((unsigned long)km_b[i] << 8) | ((unsigned long)km_c[i] << 16);
                btn_set(i, mk && (bm & mk) == mk);
            }
        }
        if (g_rawlog < 400) { g_rawlog++; app_log("raw hid size=%lu: %s", (unsigned long)sz, t); }
    }
    if (g_btn != old) InvalidateRect(g_hwnd, NULL, FALSE);
}

/* ---- key assignment draft, key-table write, and the button menu ------------- */

static int keytable_read(unsigned char *out /* 1151 data bytes */)
{
    static unsigned char x[1200], y[1200]; int tr, i, ok;
    for (tr = 0; tr < 10; tr++) {
        memset(x, 0, sizeof(x)); x[0] = PR_REPID_KEYS;
        if (hid_get_feature(&g->dev, PR_REPID_KEYS, x, PR_FEAT_KEYS) != 0) continue;
        memset(y, 0, sizeof(y)); y[0] = PR_REPID_KEYS;
        if (hid_get_feature(&g->dev, PR_REPID_KEYS, y, PR_FEAT_KEYS) != 0) continue;
        if (memcmp(x, y, PR_FEAT_KEYS) != 0) continue;           /* two identical reads */
        if (memcmp(x + 1 + 0x479, "SKC922", 6) != 0) continue;
        ok = 1;
        for (i = 0; i < 7; i++) { unsigned char t = x[1 + 0x401 + 4 * i]; if ((t & 15) != i + 1) ok = 0; }
        if (!ok) continue;
        memcpy(out, x + 1, PR_FEAT_KEYS - 1);
        return 0;
    }
    return -1;
}

static void kd_from_km(void)
{
    memcpy(kd_t, km_t, 7); memcpy(kd_a, km_a, 7); memcpy(kd_b, km_b, 7); memcpy(kd_c, km_c, 7); memcpy(kd_mac, km_mac, sizeof(kd_mac));
    keys_dirty = 0;
}

static int keys_apply(char *why, int n)
{
    static unsigned char t1[1200], t2[1200]; int i; char path[MAX_PATH]; FILE *f;
    DevState *dv = &g->dev;
    if (!keys_dirty) return 0;
    if (!dv->found) { _snprintf(why, n, "Mouse offline"); return -1; }
    if (keytable_read(t1) != 0) { _snprintf(why, n, "Could not get a clean copy of the key table - not written"); return -1; }
    {   /* macro slots: foreign macros (made elsewhere) keep their slot, ours get a free one */
        unsigned char old[MS_SLOT_BYTES * 8], tmp[MS_SLOT_BYTES]; int used[10], s, has_left = 0, any9 = 0;
        unsigned char *area = t1 + 1;
        memcpy(old, area, sizeof(old)); memset(used, 0, sizeof(used));
        for (i = 0; i < 7; i++) { if (kd_t[i] == 9) any9 = 1; if (kd_t[i] == 1 && kd_a[i] == 0xf0) has_left = 1; }
        if (any9 && !has_left) { _snprintf(why, n, "At least one button must stay a Left button when macros are used"); return -1; }
        memset(area, 0, MS_SLOT_BYTES * 8 - 1);              /* data[0x001..0x3FF]; 0x400 is the table header */
        for (i = 0; i < 7; i++) if (kd_t[i] == 9 && kd_mac[i] < 0) {
            s = kd_a[i] >> 4;
            if (s < 1 || s > 8 || used[s]) { _snprintf(why, n, "Button %d: its macro slot is unknown - choose its macro again", i + 1); return -1; }
            memcpy(area + MS_SLOT_BYTES * (s - 1), old + MS_SLOT_BYTES * (s - 1), MS_SLOT_USE); used[s] = 1;
        }
        for (i = 0; i < 7; i++) if (kd_t[i] == 9 && kd_mac[i] >= 0) {
            if (kd_mac[i] >= n_mac) { _snprintf(why, n, "Button %d: macro no longer exists", i + 1); return -1; }
            for (s = 1; s <= 8 && used[s]; s++) ;
            if (s > 8) { _snprintf(why, n, "No free macro slot (the mouse holds 8 macros)"); return -1; }
            if (mac_compile(&macs[kd_mac[i]], tmp, NULL, why, n) != 0) return -1;
            memcpy(area + MS_SLOT_BYTES * (s - 1), tmp, MS_SLOT_USE); used[s] = 1;
            kd_a[i] = (unsigned char)((s << 4) | mac_modebits(&macs[kd_mac[i]])); kd_b[i] = kd_c[i] = 0;
        }
    }
    _snprintf(path, sizeof(path), "%s\\keytable_before_apply.bin", g->data_dir); path[sizeof(path) - 1] = '\0';
    f = fopen(path, "wb"); if (f) { fwrite(t1, 1, PR_FEAT_KEYS - 1, f); fclose(f); }
    for (i = 0; i < 7; i++) {
        unsigned char *e = t1 + 0x401 + 4 * i;
        e[0] = (unsigned char)((kd_t[i] << 4) | (i + 1)); e[1] = kd_a[i]; e[2] = kd_b[i]; e[3] = kd_c[i];
    }
    memcpy(t2, t1, PR_FEAT_KEYS - 1);
    if (hid_write_keys(dv, t1, PR_FEAT_KEYS - 1) != 0) { _snprintf(why, n, "Writing the key table FAILED"); return -1; }
    if (keytable_read(t1) != 0) { _snprintf(why, n, "Key table written, but read-back failed"); return -1; }
    if (memcmp(t1, t2, PR_FEAT_KEYS - 1) != 0) { _snprintf(why, n, "Key table read-back differs from what was written"); return -1; }
    memcpy(km_t, kd_t, 7); memcpy(km_a, kd_a, 7); memcpy(km_b, kd_b, 7); memcpy(km_c, kd_c, 7); memcpy(km_mac, kd_mac, sizeof(km_mac));
    assign_save(kd_mac);
    km_ok = 1; keys_dirty = 0; rp_register();
    _snprintf(why, n, "Button assignments saved to the mouse and verified");
    return 0;
}

/* menu description */
typedef struct { const char *name; int sub; int ty, a, b, c; } MItem;
#define MS_FIRE (-1)
#define MS_COMBO (-2)
#define MS_MACRO (-3)
#define MS_OFF (-4)
#define MS_LOCK (-5)
#define MS_RUN (-6)
#define MN_NMAIN 15
static const MItem mn_main[MN_NMAIN] = {
    { "Left button", 0, 1, 0xf0, 0, 0 }, { "Right button", 0, 1, 0xf1, 0, 0 },
    { "Middle button", 0, 1, 0xf2, 0, 0 }, { "Forward", 0, 1, 0xf4, 0, 0 }, { "Back", 0, 1, 0xf3, 0, 0 },
    { "DPI", 1, 0, 0, 0, 0 }, { "Three click", 0, 3, 0x01, 0, 0 }, { "RGB ON/OFF", 0, 5, 0x02, 0, 0 },
    { "Multimedia", 2, 0, 0, 0, 0 }, { "Fire key", 0, MS_FIRE, 0, 0, 0 },
    { "Key combination", 0, MS_COMBO, 0, 0, 0 }, { "Macro", 0, MS_MACRO, 0, 0, 0 },
    { "DPI Lock", 3, 0, 0, 0, 0 }, { "Disable", 0, 5, 0x01, 0, 0 },
    { "Run program", 0, MS_RUN, 0, 0, 0 }
};
static const MItem mn_dpi[3] = {
    { "DPI +", 0, 4, 0x20, 0, 0 }, { "DPI -", 0, 4, 0x40, 0, 0 }, { "DPI Loop", 0, 4, 0x00, 0, 0 }
};
static const MItem mn_media[12] = {
    { "Media Player", 0, 7, 0x00, 0x01, 0 }, { "Play/Pause", 0, 7, 0x08, 0, 0 }, { "Next", 0, 7, 0x01, 0, 0 },
    { "Previous", 0, 7, 0x02, 0, 0 }, { "Stop", 0, 7, 0x04, 0, 0 }, { "Mute", 0, 7, 0x10, 0, 0 },
    { "Volume up", 0, 7, 0x40, 0, 0 }, { "Volume down", 0, 7, 0x80, 0, 0 }, { "Email", 0, 7, 0x00, 0x10, 0 },
    { "Calculator", 0, 7, 0x00, 0x20, 0 }, { "Explorer", 0, 7, 0x00, 0x02, 0 }, { "Home page", 0, 7, 0x00, 0x00, 0x02 }
};
static const MItem mn_lock[8] = {
    { "600", 0, 4, 0x80, 0, 0 }, { "800", 0, 4, 0x81, 0, 0 }, { "1000", 0, 4, 0x82, 0, 0 },
    { "1200", 0, 4, 0x83, 0, 0 }, { "1800", 0, 4, 0x84, 0, 0 }, { "2000", 0, 4, 0x85, 0, 0 },
    { "2400", 0, 4, 0x86, 0, 0 }, { "2800", 0, 4, 0x87, 0, 0 }
};

#define MN_W 134
#define MN_IH 20
static HWND g_mn = NULL, g_mnsub = NULL;
static int  mn_btn = -1, mn_hot = -1, mn_subof = -1, mn_subhot = -1;
static POINT mn_org, mn_sub_org;

static const MItem *mn_sublist(int s, int *n)
{
    if (s == 1) { *n = 3; return mn_dpi; }
    if (s == 2) { *n = 12; return mn_media; }
    *n = 8; return mn_lock;
}

static void menu_close(void)
{
    HWND a = g_mn, b = g_mnsub;
    g_mn = g_mnsub = NULL; mn_subof = -1; mn_hot = mn_subhot = -1;
    ReleaseCapture();
    if (b) DestroyWindow(b);
    if (a) DestroyWindow(a);
    if (g_hwnd) InvalidateRect(g_hwnd, NULL, FALSE);
}

static void menu_arrow(HDC dc, int x, int y, COLORREF c)
{
    POINT pt[3]; HBRUSH b = CreateSolidBrush(c); HPEN p = CreatePen(PS_SOLID, 1, c);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, p);
    pt[0].x = x; pt[0].y = y - 5; pt[1].x = x; pt[1].y = y + 5; pt[2].x = x + 6; pt[2].y = y;
    Polygon(dc, pt, 3);
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
}

static void menu_paint_list(HDC dc, int w, const MItem *it, int n, int hot, int cur)
{
    int i; RECT rc; HBRUSH fb = CreateSolidBrush(RGB(30, 30, 34));
    rc.left = 0; rc.top = 0; rc.right = w; rc.bottom = n * MN_IH + 2;
    fill(dc, 0, 0, w, n * MN_IH + 2, RGB(75, 77, 86));
    for (i = 0; i < n; i++) {
        int y = 1 + i * MN_IH; COLORREF tc = RGB(235, 235, 235);
        if (i == hot) { fill(dc, 1, y, w - 2, MN_IH, RGB(0, 230, 235)); tc = RGB(0, 0, 0); }
        else if (i == cur) tc = RGB(0, 205, 235);
        T(dc, f_val, tc, w / 2, y + MN_IH / 2, 1, it[i].name);
        if (it[i].sub) menu_arrow(dc, w - 16, y + MN_IH / 2, tc);
    }
    FrameRect(dc, &rc, fb); DeleteObject(fb);
}

static LRESULT CALLBACK MenuProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        if (h == g_mnsub) { int n; const MItem *it = mn_sublist(mn_subof, &n); menu_paint_list(dc, MN_W, it, n, mn_subhot, -1); }
        else menu_paint_list(dc, MN_W, mn_main, MN_NMAIN, mn_hot, -1);
        EndPaint(h, &ps);
        return 0;
    }
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcA(h, m, w, l);
}

static void menu_sub_open(int row, int s)
{
    int n; POINT p; const MItem *it = mn_sublist(s, &n);
    if (g_mnsub) { DestroyWindow(g_mnsub); g_mnsub = NULL; }
    mn_subof = s; mn_subhot = -1;
    p.x = mn_org.x + MN_W - 1; p.y = mn_org.y + row * MN_IH;
    { int sh = GetSystemMetrics(SM_CYSCREEN); if (p.y + n * MN_IH + 2 > sh) p.y = sh - n * MN_IH - 2; }
    mn_sub_org = p;
    g_mnsub = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, "OemDrvMenu", "", WS_POPUP,
                              p.x, p.y, MN_W, n * MN_IH + 2, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
    (void)it;
    ShowWindow(g_mnsub, SW_SHOWNOACTIVATE);
}

/* ---- Fire key / Key combination dialogs ------------------------------------ */
static const struct { const char *name; unsigned char code; } fire_keys[] = {
    { "Left button", 0xf0 }, { "Right button", 0xf1 }, { "Middle button", 0xf2 },
    { "A", 0x04 }, { "B", 0x05 }, { "C", 0x06 }, { "D", 0x07 }, { "E", 0x08 }, { "F", 0x09 }, { "G", 0x0a },
    { "H", 0x0b }, { "I", 0x0c }, { "J", 0x0d }, { "K", 0x0e }, { "L", 0x0f }, { "M", 0x10 }, { "N", 0x11 },
    { "O", 0x12 }, { "P", 0x13 }, { "Q", 0x14 }, { "R", 0x15 }, { "S", 0x16 }, { "T", 0x17 }, { "U", 0x18 },
    { "V", 0x19 }, { "W", 0x1a }, { "X", 0x1b }, { "Y", 0x1c }, { "Z", 0x1d },
    { "1", 0x1e }, { "2", 0x1f }, { "3", 0x20 }, { "4", 0x21 }, { "5", 0x22 }, { "6", 0x23 }, { "7", 0x24 },
    { "8", 0x25 }, { "9", 0x26 }, { "0", 0x27 }, { "Enter", 0x28 }, { "Space", 0x2c },
    { "F1", 0x3a }, { "F2", 0x3b }, { "F3", 0x3c }, { "F4", 0x3d }, { "F5", 0x3e }, { "F6", 0x3f },
    { "F7", 0x40 }, { "F8", 0x41 }, { "F9", 0x42 }, { "F10", 0x43 }, { "F11", 0x44 }, { "F12", 0x45 },
    { "Right", 0x4f }, { "Left", 0x50 }, { "Down", 0x51 }, { "Up", 0x52 }
};
#define N_FIRE ((int)(sizeof(fire_keys) / sizeof(fire_keys[0])))

static const char *hid_key_name(int u, char *tmp)
{
    int i;
    for (i = 0; i < N_FIRE; i++) if (fire_keys[i].code == u) return fire_keys[i].name;
    switch (u) {
    case 0x2a: return "Backspace"; case 0x2b: return "Tab"; case 0x29: return "Esc";
    case 0x49: return "Insert"; case 0x4a: return "Home"; case 0x4b: return "PgUp"; case 0x4c: return "Delete";
    case 0x4d: return "End"; case 0x4e: return "PgDn"; case 0x2d: return "-"; case 0x2e: return "="; case 0x2f: return "[";
    case 0x30: return "]"; case 0x31: return "\\"; case 0x33: return ";"; case 0x34: return "'"; case 0x35: return "`";
    case 0x36: return ","; case 0x37: return "."; case 0x38: return "/";
    }
    sprintf(tmp, "Key %02X", u); return tmp;
}

static int vk_to_hid(int vk)
{
    int i;
    if (vk >= 'A' && vk <= 'Z') return 0x04 + vk - 'A';
    if (vk >= '1' && vk <= '9') return 0x1e + vk - '1';
    if (vk == '0') return 0x27;
    if (vk >= VK_F1 && vk <= VK_F12) return 0x3a + vk - VK_F1;
    switch (vk) {
    case VK_RETURN: return 0x28; case VK_BACK: return 0x2a; case VK_TAB: return 0x2b; case VK_SPACE: return 0x2c;
    case VK_RIGHT: return 0x4f; case VK_LEFT: return 0x50; case VK_DOWN: return 0x51; case VK_UP: return 0x52;
    case VK_INSERT: return 0x49; case VK_HOME: return 0x4a; case VK_PRIOR: return 0x4b; case VK_DELETE: return 0x4c;
    case VK_END: return 0x4d; case VK_NEXT: return 0x4e;
    case VK_OEM_MINUS: return 0x2d; case VK_OEM_PLUS: return 0x2e; case VK_OEM_4: return 0x2f; case VK_OEM_6: return 0x30;
    case VK_OEM_5: return 0x31; case VK_OEM_1: return 0x33; case VK_OEM_7: return 0x34; case VK_OEM_3: return 0x35;
    case VK_OEM_COMMA: return 0x36; case VK_OEM_PERIOD: return 0x37; case VK_OEM_2: return 0x38;
    }
    (void)i; return 0;
}

static int key_hid_ex(int vk, LPARAM l)
{
    int sc = (int)((l >> 16) & 0xff), ext = (int)((l >> 24) & 1);
    switch (vk) {
    case VK_CONTROL: return ext ? 0xe4 : 0xe0;
    case VK_SHIFT:   return sc == 0x36 ? 0xe5 : 0xe1;
    case VK_MENU:    return ext ? 0xe6 : 0xe2;
    case VK_LCONTROL: return 0xe0; case VK_LSHIFT: return 0xe1; case VK_LMENU: return 0xe2; case VK_LWIN: return 0xe3;
    case VK_RCONTROL: return 0xe4; case VK_RSHIFT: return 0xe5; case VK_RMENU: return 0xe6; case VK_RWIN: return 0xe7;
    }
    return vk_to_hid(vk);
}

static void combo_text(unsigned mod, int k1, int k2, char *o)
{
    static const char *mn[8] = { "L-Ctrl", "L-Shift", "L-Alt", "L-Win", "R-Ctrl", "R-Shift", "R-Alt", "R-Win" };
    char tmp[16]; int i; o[0] = '\0';
    for (i = 0; i < 8; i++) if (mod & (1u << i)) { if (o[0]) strcat(o, " + "); strcat(o, mn[i]); }
    if (k1) { if (o[0]) strcat(o, " + "); strcat(o, hid_key_name(k1, tmp)); }
    if (k2) { if (o[0]) strcat(o, " + "); strcat(o, hid_key_name(k2, tmp)); }
}

static int dlg_done = 0, dlg_ok = 0;
static HWND dlg_ed, dlg_lb; static char dlg_text[40];
static char dlg_label[96] = "Name for this profile button (max 16 characters):"; static int dlg_limit = 16;
static HWND dlg_c1, dlg_c2, dlg_c3, dlg_st;
static unsigned dlg_mod; static int dlg_k1, dlg_k2, dlg_mode;   /* mode 0 fire, 1 combo */

static LRESULT CALLBACK DlgProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_COMMAND:
        if (LOWORD(w) == IDOK) { dlg_ok = 1; dlg_done = 1; return 0; }
        if (LOWORD(w) == IDCANCEL) { dlg_done = 1; return 0; }
        if (LOWORD(w) == 77) { dlg_mod = 0; dlg_k1 = dlg_k2 = 0; SetFocus(h); goto refresh; }
        if (LOWORD(w) == 88 && HIWORD(w) == LBN_DBLCLK) { dlg_ok = 1; dlg_done = 1; return 0; }
        return 0;
    case WM_CLOSE: dlg_done = 1; return 0;
    case WM_KEYUP: case WM_SYSKEYUP:
        if (dlg_mode == 4) { int u = key_hid_ex((int)w, l); if (u) { rec_key(MK_UP, u); goto refresh; } }
        return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
        if (dlg_mode == 4) {
            int u = key_hid_ex((int)w, l);
            if (u && !(l & (1 << 30))) { rec_key(MK_DN, u); goto refresh; }
            return 0;
        }
        if (dlg_mode == 7) {
            int u = key_hid_ex((int)w, l);
            if (u) { dlg_k1 = u; goto refresh; }
            return 0;
        }
        if (dlg_mode == 1) {
            int vk = (int)w, u;
            if (vk == VK_ESCAPE) { dlg_done = 1; return 0; }
            if (vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN ||
                vk == VK_LCONTROL || vk == VK_RCONTROL || vk == VK_LSHIFT || vk == VK_RSHIFT || vk == VK_LMENU || vk == VK_RMENU) {
                if (GetKeyState(VK_LCONTROL) & 0x8000) dlg_mod |= 0x01;
                if (GetKeyState(VK_LSHIFT) & 0x8000)   dlg_mod |= 0x02;
                if (GetKeyState(VK_LMENU) & 0x8000)    dlg_mod |= 0x04;
                if (GetKeyState(VK_LWIN) & 0x8000)     dlg_mod |= 0x08;
                if (GetKeyState(VK_RCONTROL) & 0x8000) dlg_mod |= 0x10;
                if (GetKeyState(VK_RSHIFT) & 0x8000)   dlg_mod |= 0x20;
                if (GetKeyState(VK_RMENU) & 0x8000)    dlg_mod |= 0x40;
                if (GetKeyState(VK_RWIN) & 0x8000)     dlg_mod |= 0x80;
            } else if ((u = vk_to_hid(vk)) != 0) {
                if (!dlg_k1) dlg_k1 = u; else if (u != dlg_k1 && !dlg_k2) dlg_k2 = u;
            }
            goto refresh;
        }
        return 0;
    case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
    }
    return DefWindowProcA(h, m, w, l);
refresh:
    if (dlg_mode == 1) { char t[120]; combo_text(dlg_mod, dlg_k1, dlg_k2, t); SetWindowTextA(dlg_st, t); }
    else if (dlg_mode == 4) { char t[100]; sprintf(t, "%d events recorded - click Stop when finished", rec_n); SetWindowTextA(dlg_st, t); }
    else if (dlg_mode == 7) { char t[40], u[16]; sprintf(t, "%s", hid_name_ex(dlg_k1, u)); SetWindowTextA(dlg_st, t); }
    return 0;
}

static int dlg_run(const char *title, int mode, int w, int hgt)
{
    MSG ms; HWND dw; RECT pr; int x, y, i;
    HFONT fnt = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    dlg_done = dlg_ok = 0; dlg_mode = mode;
    GetWindowRect(g_hwnd, &pr);
    x = pr.left + ((pr.right - pr.left) - w) / 2; y = pr.top + ((pr.bottom - pr.top) - hgt) / 2;
    dw = CreateWindowExA(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, "OemDrvDlg", title, WS_POPUP | WS_CAPTION | WS_SYSMENU,
                         x, y, w, hgt, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
    EnableWindow(g_hwnd, FALSE);
    if (mode == 0) {
        CreateWindowA("STATIC", "Key / button", WS_CHILD | WS_VISIBLE, 12, 12, 110, 16, dw, NULL, NULL, NULL);
        dlg_c1 = CreateWindowA("COMBOBOX", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 12, 30, 120, 200, dw, NULL, NULL, NULL);
        for (i = 0; i < N_FIRE; i++) SendMessageA(dlg_c1, CB_ADDSTRING, 0, (LPARAM)fire_keys[i].name);
        SendMessageA(dlg_c1, CB_SETCURSEL, 3, 0);
        CreateWindowA("STATIC", "Speed (5-255)", WS_CHILD | WS_VISIBLE, 150, 12, 100, 16, dw, NULL, NULL, NULL);
        dlg_c2 = CreateWindowA("EDIT", "5", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER, 150, 30, 80, 22, dw, NULL, NULL, NULL);
        CreateWindowA("STATIC", "Times (1-255)", WS_CHILD | WS_VISIBLE, 245, 12, 100, 16, dw, NULL, NULL, NULL);
        dlg_c3 = CreateWindowA("EDIT", "1", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER, 245, 30, 80, 22, dw, NULL, NULL, NULL);
        CreateWindowA("STATIC", "The smaller the speed value, the faster the speed.", WS_CHILD | WS_VISIBLE, 12, 62, 330, 16, dw, NULL, NULL, NULL);
    } else if (mode == 2) {
        CreateWindowA("STATIC", dlg_label, WS_CHILD | WS_VISIBLE, 12, 12, w - 30, 16, dw, NULL, NULL, NULL);
        dlg_ed = CreateWindowA("EDIT", dlg_text, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, 12, 34, 250, 22, dw, NULL, NULL, NULL);
        SendMessageA(dlg_ed, EM_LIMITTEXT, dlg_limit, 0);
    } else if (mode == 4) {
        CreateWindowA("STATIC", "Press the keys of the macro now. The delays between them are recorded.", WS_CHILD | WS_VISIBLE, 12, 12, w - 30, 16, dw, NULL, NULL, NULL);
        dlg_st = CreateWindowA("STATIC", "0 events recorded - click Stop when finished", WS_CHILD | WS_VISIBLE | WS_BORDER | SS_CENTER, 12, 38, w - 36, 22, dw, NULL, NULL, NULL);
        rec_n = 0; memset(rec_held, 0, sizeof(rec_held)); rec_last = GetTickCount();
    } else if (mode == 5) {
        CreateWindowA("STATIC", "Choose the macro for this button (double-click to pick):", WS_CHILD | WS_VISIBLE, 12, 10, w - 30, 16, dw, NULL, NULL, NULL);
        dlg_lb = CreateWindowA("LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY, 12, 32, w - 36, hgt - 120, dw, (HMENU)88, NULL, NULL);
        for (i = 0; i < n_mac; i++) SendMessageA(dlg_lb, LB_ADDSTRING, 0, (LPARAM)macs[i].name);
        SendMessageA(dlg_lb, LB_SETCURSEL, m_sel >= 0 ? m_sel : 0, 0);
    } else if (mode == 7) {
        dlg_k1 = 0;
        CreateWindowA("STATIC", "Press the key (modifiers such as Shift and Ctrl count too):", WS_CHILD | WS_VISIBLE, 12, 12, w - 30, 16, dw, NULL, NULL, NULL);
        dlg_st = CreateWindowA("STATIC", "", WS_CHILD | WS_VISIBLE | WS_BORDER | SS_CENTER, 12, 38, w - 36, 22, dw, NULL, NULL, NULL);
    } else {
        dlg_mod = 0; dlg_k1 = dlg_k2 = 0;
        CreateWindowA("STATIC", "Please press the key combination (modifiers + up to two keys):", WS_CHILD | WS_VISIBLE, 12, 12, 360, 16, dw, NULL, NULL, NULL);
        dlg_st = CreateWindowA("STATIC", "", WS_CHILD | WS_VISIBLE | WS_BORDER | SS_CENTER, 12, 34, 340, 22, dw, NULL, NULL, NULL);
        CreateWindowA("BUTTON", "Clear", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP, 12, 66, 70, 24, dw, (HMENU)77, NULL, NULL);
    }
    CreateWindowA("BUTTON", "OK", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, w - 190, hgt - 70, 80, 26, dw, (HMENU)IDOK, NULL, NULL);
    CreateWindowA("BUTTON", "Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, w - 100, hgt - 70, 80, 26, dw, (HMENU)IDCANCEL, NULL, NULL);
    { HWND c = GetWindow(dw, GW_CHILD); while (c) { SendMessageA(c, WM_SETFONT, (WPARAM)fnt, TRUE); c = GetWindow(c, GW_HWNDNEXT); } }
    if (mode == 4) SetWindowTextA(GetDlgItem(dw, IDOK), "Stop");
    ShowWindow(dw, SW_SHOW); SetFocus(mode == 2 ? dlg_ed : (mode == 5 ? dlg_lb : dw));
    if (mode == 2) SendMessageA(dlg_ed, EM_SETSEL, 0, -1);
    while (!dlg_done && GetMessageA(&ms, NULL, 0, 0) > 0) {
        if (mode == 2 && ms.message == WM_KEYDOWN && (ms.wParam == VK_RETURN || ms.wParam == VK_ESCAPE)) {
            if (ms.wParam == VK_RETURN) dlg_ok = 1;
            dlg_done = 1; continue;
        }
        TranslateMessage(&ms); DispatchMessageA(&ms);
    }
    if (dlg_ok && mode == 2) GetWindowTextA(dlg_ed, dlg_text, sizeof(dlg_text));
    if (dlg_ok && mode == 5) { dlg_k1 = (int)SendMessageA(dlg_lb, LB_GETCURSEL, 0, 0); if (dlg_k1 < 0) dlg_ok = 0; }
    if (dlg_ok && mode == 7 && !dlg_k1) dlg_ok = 0;
    if (dlg_ok && mode == 0) {
        char t[16]; int sp, tm;
        GetWindowTextA(dlg_c2, t, 15); sp = atoi(t); GetWindowTextA(dlg_c3, t, 15); tm = atoi(t);
        dlg_k1 = (int)SendMessageA(dlg_c1, CB_GETCURSEL, 0, 0); if (dlg_k1 < 0) dlg_k1 = 3;
        dlg_k1 = fire_keys[dlg_k1].code;
        if (sp < 5) sp = 5; if (sp > 255) sp = 255; if (tm < 1) tm = 1; if (tm > 255) tm = 255;
        dlg_mod = (unsigned)sp; dlg_k2 = tm;
    }
    EnableWindow(g_hwnd, TRUE);
    DestroyWindow(dw);
    SetForegroundWindow(g_hwnd);
    return dlg_ok;
}

static void prof_rename(int p)
{
    char *s, *e; int i; char m[120];
    lstrcpynA(dlg_text, prof_lbl[p], sizeof(dlg_text));
    lstrcpyA(dlg_label, "Name for this profile button (max 16 characters):"); dlg_limit = 16;
    if (!dlg_run("Rename profile", 2, 290, 150)) return;
    for (i = 0; dlg_text[i]; i++) if (dlg_text[i] == '"' || dlg_text[i] == '\r' || dlg_text[i] == '\n') dlg_text[i] = ' ';
    s = dlg_text; while (*s == ' ') s++;
    e = s + strlen(s); while (e > s && e[-1] == ' ') e--; *e = '\0';
    if (!*s) sprintf(prof_lbl[p], "Profile%d", p + 1);                       /* empty = back to the default name */
    else { lstrcpynA(prof_lbl[p], s, 17); }
    prof_label_write(p);
    _snprintf(m, sizeof(m), "Profile %d is now called \"%s\"", p + 1, prof_lbl[p]); m[sizeof(m) - 1] = '\0';
    set_msg(m);
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void key_choose_in(int btn, const MItem *it)
{
    char t[120];
    if (it->ty == MS_FIRE) {
        if (dlg_run("Fire key", 0, 350, 150)) {
            kd_t[btn] = 2; kd_a[btn] = (unsigned char)dlg_k1; kd_b[btn] = (unsigned char)dlg_mod; kd_c[btn] = (unsigned char)dlg_k2;
            keys_dirty = 1; _snprintf(t, sizeof(t), "Button %d set to Fire key - press Apply to send it to the mouse", btn + 1);
            t[sizeof(t) - 1] = '\0'; set_msg(t);
        }
        return;
    }
    if (it->ty == MS_COMBO) {
        if (dlg_run("Tips", 1, 380, 170) && (dlg_mod || dlg_k1)) {
            kd_t[btn] = 6; kd_a[btn] = (unsigned char)dlg_mod; kd_b[btn] = (unsigned char)dlg_k1; kd_c[btn] = (unsigned char)dlg_k2;
            keys_dirty = 1; _snprintf(t, sizeof(t), "Button %d set to a key combination - press Apply to send it to the mouse", btn + 1);
            t[sizeof(t) - 1] = '\0'; set_msg(t);
        }
        return;
    }
    if (it->ty == MS_RUN) {
        OPENFILENAMEA of; char fn[MAX_PATH]; fn[0] = '\0';
        memset(&of, 0, sizeof(of));
        of.lStructSize = sizeof(of); of.hwndOwner = g_hwnd;
        of.lpstrFilter = "Programs and shortcuts\0*.exe;*.bat;*.cmd;*.lnk\0All files\0*.*\0";
        of.lpstrFile = fn; of.nMaxFile = MAX_PATH; of.lpstrTitle = "Choose the program this button should start";
        of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
        if (GetOpenFileNameA(&of)) {
            lstrcpynA(rp_path[btn], fn, MAX_PATH); rp_save(btn);
            kd_t[btn] = 6; kd_a[btn] = 0; kd_b[btn] = (unsigned char)(RP_KEY0 + btn); kd_c[btn] = 0;
            keys_dirty = 1;
            _snprintf(t, sizeof(t), "Button %d set to run a program - press Apply (the app must stay running)", btn + 1);
            t[sizeof(t) - 1] = '\0'; set_msg(t);
        }
        return;
    }
    if (it->ty == MS_MACRO) {
        char w[200]; unsigned char tmp[MS_SLOT_BYTES];
        if (n_mac == 0) { set_msg("No macros yet - create one on the Macro tab first"); return; }
        if (dlg_run("Choose a macro", 5, 320, 300)) {
            int sel = dlg_k1;
            if (sel >= 0 && sel < n_mac) {
                if (mac_compile(&macs[sel], tmp, NULL, w, sizeof(w)) != 0) { set_msg(w); return; }
                kd_t[btn] = 9; kd_mac[btn] = sel; kd_a[btn] = kd_b[btn] = kd_c[btn] = 0; keys_dirty = 1;
                _snprintf(t, sizeof(t), "Button %d set to macro \"%.30s\" - press Apply to send it to the mouse", btn + 1, macs[sel].name);
                t[sizeof(t) - 1] = '\0'; set_msg(t);
            }
        }
        return;
    }
    if (it->ty < 0) {
        _snprintf(t, sizeof(t), "\"%s\" is not decoded yet - button %d unchanged", it->name, btn + 1);
        t[sizeof(t) - 1] = '\0'; set_msg(t); return;
    }
    kd_t[btn] = (unsigned char)it->ty; kd_a[btn] = (unsigned char)it->a;
    kd_b[btn] = (unsigned char)it->b;  kd_c[btn] = (unsigned char)it->c;
    keys_dirty = 1;
    _snprintf(t, sizeof(t), "Button %d set to %s - press Apply to send it to the mouse", btn + 1, it->name);
    t[sizeof(t) - 1] = '\0'; set_msg(t);
}

static void key_choose(int btn, const MItem *it)
{
    key_choose_in(btn, it);
    if (kd_t[btn] != 9) kd_mac[btn] = -1;
}

static LRESULT CALLBACK MenuCapProc(HWND h, UINT m, WPARAM w, LPARAM l)   /* main menu: owns capture */
{
    if (m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN || m == WM_LBUTTONUP) {
        POINT p; int i = -1, j = -1, n = 0; const MItem *sl = NULL;
        p.x = (short)LOWORD(l); p.y = (short)HIWORD(l); ClientToScreen(h, &p);
        if (p.x >= mn_org.x && p.x < mn_org.x + MN_W && p.y >= mn_org.y + 1 && p.y < mn_org.y + 1 + MN_NMAIN * MN_IH)
            i = (p.y - mn_org.y - 1) / MN_IH;
        if (g_mnsub) {
            sl = mn_sublist(mn_subof, &n);
            if (p.x >= mn_sub_org.x && p.x < mn_sub_org.x + MN_W && p.y >= mn_sub_org.y + 1 && p.y < mn_sub_org.y + 1 + n * MN_IH)
                j = (p.y - mn_sub_org.y - 1) / MN_IH;
        }
        if (m == WM_MOUSEMOVE) {
            if (j >= 0) { if (j != mn_subhot) { mn_subhot = j; InvalidateRect(g_mnsub, NULL, FALSE); } return 0; }
            if (i != mn_hot) {
                mn_hot = i; InvalidateRect(g_mn, NULL, FALSE);
                if (i >= 0 && mn_main[i].sub) menu_sub_open(i, mn_main[i].sub);
                else if (g_mnsub) { DestroyWindow(g_mnsub); g_mnsub = NULL; mn_subof = -1; }
            }
            return 0;
        }
        if (m == WM_LBUTTONDOWN) {
            int b = mn_btn;
            if (j >= 0) { const MItem *it = &sl[j]; menu_close(); key_choose(b, it); }
            else if (i >= 0 && !mn_main[i].sub) { const MItem *it = &mn_main[i]; menu_close(); key_choose(b, it); }
            else if (i < 0) menu_close();
            return 0;
        }
        return 0;
    }
    if (m == WM_KEYDOWN && w == VK_ESCAPE) { menu_close(); return 0; }
    return MenuProc(h, m, w, l);
}

static void menu_open(int btn)
{
    POINT p; RECT wa; int hgt = MN_NMAIN * MN_IH + 2, bb;
    menu_close(); drop_close();
    mn_btn = btn; mn_hot = -1; mn_subof = -1;
    /* the original anchors the list to the clicked button: just below it, or flipped
       upwards when there is no room underneath */
    p.x = g_ox + (int)(ctl[C_KEY0 + btn].x * g_sc);
    p.y = g_oy + (int)((ctl[C_KEY0 + btn].y + ctl[C_KEY0 + btn].h) * g_sc);
    ClientToScreen(g_hwnd, &p);
    bb = p.y;
    SystemParametersInfo(SPI_GETWORKAREA, 0, &wa, 0);
    if (p.y + hgt > wa.bottom) p.y = bb - hgt - 9;
    if (p.y < wa.top) p.y = wa.top;
    if (p.x + MN_W > wa.right) p.x = wa.right - MN_W;
    mn_org = p;
    g_mn = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, "OemDrvMenuMain", "", WS_POPUP,
                           p.x, p.y, MN_W, hgt, g_hwnd, NULL, GetModuleHandleA(NULL), NULL);
    ShowWindow(g_mn, SW_SHOW);
    SetFocus(g_mn);
    SetCapture(g_mn);
}

/* ---- Macro page logic ---------------------------------------------------------- */
#define ML_X 122
#define ML_Y 169
#define ML_W 203
#define ML_H 319
#define EL_X 364
#define EL_W 173
#define ROW_H 20
#define ROWS_VIS 15

static int ask_text(const char *title, const char *label, const char *init, int lim, char *out, int outn)
{
    lstrcpynA(dlg_label, label, sizeof(dlg_label)); dlg_limit = lim;
    lstrcpynA(dlg_text, init, sizeof(dlg_text));
    if (!dlg_run(title, 2, 360, 150)) return 0;
    lstrcpynA(out, dlg_text, outn);
    return 1;
}

static void mac_clean_name(char *s)
{
    char *a = s, *e; int i;
    for (i = 0; s[i]; i++)
        if (s[i] == '"' || s[i] == '\r' || s[i] == '\n' || s[i] == '=' || s[i] == ';' || s[i] == '[' || s[i] == ']') s[i] = ' ';
    while (*a == ' ') a++;
    memmove(s, a, strlen(a) + 1);
    e = s + strlen(s); while (e > s && e[-1] == ' ') e--; *e = '\0';
}

static int mac_name_taken(const char *nm, int skip)
{
    int i;
    for (i = 0; i < n_mac; i++) if (i != skip && lstrcmpiA(macs[i].name, nm) == 0) return 1;
    return 0;
}

static void mac_unique(char *nm, int skip)       /* nm: 24-byte buffer */
{
    char base[24]; int k = 2;
    lstrcpynA(base, nm, 20);
    while (mac_name_taken(nm, skip)) sprintf(nm, "%s %d", base, k++);
}

static void macro_fix_view(void)
{
    if (n_mac == 0) m_sel = -1;
    if (m_sel >= n_mac) m_sel = n_mac - 1;
    if (m_sel >= 0) {
        if (m_sel < m_top) m_top = m_sel;
        if (m_sel >= m_top + ROWS_VIS) m_top = m_sel - ROWS_VIS + 1;
    }
    if (m_top < 0) m_top = 0;
    if (m_sel < 0) { e_sel = -1; e_top = 0; return; }
    if (e_sel >= macs[m_sel].n) e_sel = macs[m_sel].n - 1;
    if (e_sel >= 0) {
        if (e_sel < e_top) e_top = e_sel;
        if (e_sel >= e_top + ROWS_VIS) e_top = e_sel - ROWS_VIS + 1;
    }
    if (e_top < 0) e_top = 0;
    d.m_radio = macs[m_sel].mode;
}

/* the macro in m_sel changed: save it, and mark buttons that use it as needing Apply */
static void macro_changed(void)
{
    int i, first = -1;
    mac_save();
    for (i = 0; i < 7; i++) if (kd_t[i] == 9 && kd_mac[i] == m_sel) { keys_dirty = 1; if (first < 0) first = i; }
    if (first >= 0) {
        char t[120];
        _snprintf(t, sizeof(t), "Button %d uses this macro - press Apply to send the change to the mouse", first + 1);
        t[sizeof(t) - 1] = '\0'; set_msg(t);
    }
    macro_fix_view();
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void ev_text(const MEv *e, char *o)
{
    char t[16];
    switch (e->kind) {
    case MK_DELAY: sprintf(o, "Delay  %u ms", (unsigned)e->ms); break;
    case MK_MDN: case MK_MUP:
        sprintf(o, "%s button %s", e->code == 0xf0 ? "Left" : e->code == 0xf1 ? "Right" : "Middle", e->kind == MK_MDN ? "down" : "up");
        break;
    default:
        sprintf(o, "Key %s  %s", e->kind == MK_DN ? "down" : "up", hid_name_ex(e->code, t));
    }
}

static void macro_new(void)
{
    char nm[40], def[24]; Mac *m;
    if (n_mac >= MC_MAX) { set_msg("The macro list is full"); return; }
    sprintf(def, "Macro%d", n_mac + 1);
    if (!ask_text("New macro", "Name for the new macro (max 20 characters):", def, 20, nm, sizeof(nm))) return;
    mac_clean_name(nm);
    if (!nm[0]) lstrcpyA(nm, def);
    nm[20] = '\0';
    mac_unique(nm, -1);
    m = &macs[n_mac];
    memset(m, 0, sizeof(*m));
    lstrcpynA(m->name, nm, sizeof(m->name));
    m->mode = 2; m->times = 1;
    m_sel = n_mac; n_mac++; e_sel = -1; e_top = 0;
    mac_save();
    macro_fix_view();
    set_msg("Macro created - click Start record, or use Insert event");
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void macro_rename(void)
{
    char nm[40]; int i;
    if (m_sel < 0) return;
    if (!ask_text("Rename macro", "Macro name (max 20 characters):", macs[m_sel].name, 20, nm, sizeof(nm))) return;
    mac_clean_name(nm);
    if (!nm[0]) return;
    nm[20] = '\0';
    mac_unique(nm, m_sel);
    lstrcpynA(macs[m_sel].name, nm, sizeof(macs[m_sel].name));
    mac_save();
    for (i = 0; i < 7; i++) if (km_mac[i] == m_sel) { assign_save(km_mac); break; }
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void macro_del(void)
{
    int i; char t[160];
    if (m_sel < 0) { set_msg("Select a macro first"); return; }
    for (i = 0; i < 7; i++)
        if ((kd_t[i] == 9 && kd_mac[i] == m_sel) || (km_t[i] == 9 && km_mac[i] == m_sel)) {
            _snprintf(t, sizeof(t), "Macro \"%s\" is used by button %d - change that button first", macs[m_sel].name, i + 1);
            t[sizeof(t) - 1] = '\0'; set_msg(t); return;
        }
    _snprintf(t, sizeof(t), "Delete the macro \"%s\"?", macs[m_sel].name); t[sizeof(t) - 1] = '\0';
    if (MessageBoxA(g_hwnd, t, APP_TITLE, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    for (i = m_sel; i < n_mac - 1; i++) macs[i] = macs[i + 1];
    n_mac--;
    for (i = 0; i < 7; i++) {
        if (kd_mac[i] > m_sel) kd_mac[i]--;
        if (km_mac[i] > m_sel) km_mac[i]--;
    }
    e_sel = -1; e_top = 0;
    mac_save();
    macro_fix_view();
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void ev_insert_at(int pos, const MEv *src, int cnt)
{
    Mac *m = &macs[m_sel];
    if (cnt <= 0) return;
    if (m->n + cnt > ME_MAX) { set_msg("This macro has reached the event limit"); return; }
    if (pos < 0 || pos > m->n) pos = m->n;
    memmove(&m->ev[pos + cnt], &m->ev[pos], (m->n - pos) * sizeof(MEv));
    memcpy(&m->ev[pos], src, cnt * sizeof(MEv));
    m->n += cnt;
    e_sel = pos + cnt - 1;
    macro_changed();
}

static void macro_insert(int i)
{
    int pos; MEv ev[3]; char t[24]; int v;
    if (m_sel < 0) { set_msg("Select or create a macro first"); return; }
    pos = (e_sel >= 0) ? e_sel + 1 : macs[m_sel].n;
    memset(ev, 0, sizeof(ev));
    if (i == 0 || i == 1) {
        dlg_k1 = 0;
        if (!dlg_run(i == 0 ? "Insert: key down" : "Insert: key up", 7, 340, 150) || !dlg_k1) return;
        ev[0].kind = (unsigned char)(i == 0 ? MK_DN : MK_UP); ev[0].code = (unsigned char)dlg_k1;
        ev_insert_at(pos, ev, 1);
    } else if (i == 2) {
        if (!ask_text("Insert: delay", "Delay in milliseconds (10 - 12700):", "100", 5, t, sizeof(t))) return;
        v = atoi(t); if (v < 10) v = 10; if (v > 12700) v = 12700;
        ev[0].kind = MK_DELAY; ev[0].ms = (unsigned short)v;
        ev_insert_at(pos, ev, 1);
    } else {
        ev[0].kind = MK_MDN; ev[0].code = (unsigned char)(0xf0 + (i - 3));
        ev[1].kind = MK_DELAY; ev[1].ms = 50;
        ev[2].kind = MK_MUP; ev[2].code = ev[0].code;
        ev_insert_at(pos, ev, 3);
    }
}

static void ev_modify(void)
{
    Mac *m; MEv *e; char t[24]; int v;
    if (m_sel < 0 || e_sel < 0) { set_msg("Select an event in the key list first"); return; }
    m = &macs[m_sel]; e = &m->ev[e_sel];
    if (e->kind == MK_DELAY) {
        sprintf(t, "%u", (unsigned)e->ms);
        if (!ask_text("Modify delay", "Delay in milliseconds (10 - 12700):", t, 5, t, sizeof(t))) return;
        v = atoi(t); if (v < 10) v = 10; if (v > 12700) v = 12700;
        e->ms = (unsigned short)v;
    } else if (e->kind == MK_DN || e->kind == MK_UP) {
        dlg_k1 = 0;
        if (!dlg_run("Modify: press the new key", 7, 340, 150) || !dlg_k1) return;
        e->code = (unsigned char)dlg_k1;
    } else {
        set_msg("Mouse button events can't be modified - delete them and insert again");
        return;
    }
    macro_changed();
}

static void ev_delete(void)
{
    Mac *m;
    if (m_sel < 0 || e_sel < 0) { set_msg("Select an event in the key list first"); return; }
    m = &macs[m_sel];
    memmove(&m->ev[e_sel], &m->ev[e_sel + 1], (m->n - e_sel - 1) * sizeof(MEv));
    m->n--;
    if (e_sel >= m->n) e_sel = m->n - 1;
    macro_changed();
}

static void macro_record(void)
{
    Mac *m; int pos, i, room;
    if (m_sel < 0) { set_msg("Select or create a macro first"); return; }
    m = &macs[m_sel];
    rec_n = 0; memset(rec_held, 0, sizeof(rec_held));
    if (!dlg_run("Record macro", 4, 390, 170)) return;
    for (i = 1; i < 256; i++)
        if (rec_held[i] && rec_n < ME_MAX) { rec_ev[rec_n].kind = MK_UP; rec_ev[rec_n].code = (unsigned char)i; rec_ev[rec_n].ms = 0; rec_n++; }
    memset(rec_held, 0, sizeof(rec_held));
    if (rec_n <= 0) { set_msg("Nothing was recorded"); return; }
    room = ME_MAX - m->n;
    if (rec_n > room) { rec_n = room; set_msg("Recording cut short: the macro reached the event limit"); }
    if (rec_n <= 0) return;
    pos = (e_sel >= 0) ? e_sel + 1 : m->n;
    ev_insert_at(pos, rec_ev, rec_n);
}

static void macro_times(void)
{
    char t[24]; int v;
    if (m_sel < 0) { set_msg("Select a macro first"); return; }
    sprintf(t, "%d", macs[m_sel].times);
    if (!ask_text("Cycle times", "Number of cycles (1 - 255):", t, 3, t, sizeof(t))) return;
    v = atoi(t); if (v < 1) v = 1; if (v > 255) v = 255;
    macs[m_sel].times = v; macs[m_sel].mode = 2;
    macro_changed();
}

static void macro_mode(int md)
{
    d.m_radio = md;
    if (m_sel < 0) return;
    macs[m_sel].mode = md;
    macro_changed();
}

static int macro_click(int x, int y, int dbl)
{
    int row;
    if (x >= ML_X && x < ML_X + ML_W && y >= ML_Y && y < ML_Y + ML_H) {
        row = (y - ML_Y) / ROW_H + m_top;
        if (row < n_mac && (y - ML_Y) / ROW_H < ROWS_VIS) {
            if (row != m_sel) { m_sel = row; e_sel = -1; e_top = 0; macro_fix_view(); }
            if (dbl) macro_rename();
        }
        return 1;
    }
    if (x >= EL_X && x < EL_X + EL_W && y >= ML_Y && y < ML_Y + ML_H) {
        if (m_sel >= 0) {
            row = (y - ML_Y) / ROW_H + e_top;
            if ((y - ML_Y) / ROW_H < ROWS_VIS && row < macs[m_sel].n) {
                e_sel = row;
                if (dbl) ev_modify();
            }
        }
        return 1;
    }
    return 0;
}

static void macro_wheel(int x, int y, int delta)
{
    int mx;
    if (cur_page != P_MACRO) return;
    if (x >= ML_X && x < ML_X + ML_W && y >= ML_Y && y < ML_Y + ML_H) {
        mx = n_mac - ROWS_VIS; if (mx < 0) mx = 0;
        m_top += delta; if (m_top < 0) m_top = 0; if (m_top > mx) m_top = mx;
    } else if (x >= EL_X && x < EL_X + EL_W && y >= ML_Y && y < ML_Y + ML_H && m_sel >= 0) {
        mx = macs[m_sel].n - ROWS_VIS; if (mx < 0) mx = 0;
        e_top += delta; if (e_top < 0) e_top = 0; if (e_top > mx) e_top = mx;
    }
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void paint_scroll(HDC dc, int x, int top, int n)
{
    int th, ty;
    if (n <= ROWS_VIS) return;
    th = ML_H * ROWS_VIS / n; if (th < 16) th = 16;
    ty = ML_Y + (ML_H - th) * top / (n - ROWS_VIS);
    fill(dc, x, ty, 4, th, RGB(210, 120, 120));
}

static void paint_macro_lists(HDC dc)
{
    int r, i, b; char t[80], u[40], tag[24];
    IntersectClipRect(dc, ML_X, ML_Y, ML_X + ML_W, ML_Y + ML_H);
    for (r = 0; r < ROWS_VIS; r++) {
        int y = ML_Y + 1 + r * ROW_H;
        i = m_top + r;
        if (i >= n_mac) break;
        if (i == m_sel) fill(dc, ML_X + 1, y, ML_W - 7, ROW_H, RGB(176, 58, 58));
        tag[0] = '\0';
        for (b = 0; b < 7; b++) if (kd_t[b] == 9 && kd_mac[b] == i) { char c[8]; sprintf(c, "%s%d", tag[0] ? "," : "", b + 1); strcat(tag, c); }
        if (tag[0]) sprintf(t, "%s  [btn %s]", macs[i].name, tag); else sprintf(t, "%s", macs[i].name);
        T(dc, f_val, CLR_VAL, ML_X + 8, y + ROW_H / 2, 0, t);
    }
    paint_scroll(dc, ML_X + ML_W - 6, m_top, n_mac);
    SelectClipRgn(dc, NULL);
    IntersectClipRect(dc, EL_X, ML_Y, EL_X + EL_W, ML_Y + ML_H);
    if (m_sel >= 0) {
        for (r = 0; r < ROWS_VIS; r++) {
            int y = ML_Y + 1 + r * ROW_H;
            i = e_top + r;
            if (i >= macs[m_sel].n) break;
            if (i == e_sel) fill(dc, EL_X + 1, y, EL_W - 7, ROW_H, RGB(176, 58, 58));
            ev_text(&macs[m_sel].ev[i], t);
            T(dc, f_val, macs[m_sel].ev[i].kind == MK_DELAY ? RGB(255, 220, 140) : CLR_VAL, EL_X + 8, y + ROW_H / 2, 0, t);
        }
        paint_scroll(dc, EL_X + EL_W - 6, e_top, macs[m_sel].n);
    }
    SelectClipRgn(dc, NULL);
    if (m_sel >= 0) {
        int used = 0, rc = mac_compile(&macs[m_sel], NULL, &used, NULL, 0);
        sprintf(u, "Size in mouse: %d of %d bytes", used, MS_SLOT_USE);
        T(dc, f_lbl, (rc != 0 && used > MS_SLOT_USE) ? RGB(255, 110, 110) : RGB(175, 150, 150), 619, 452, 0, u);
        sprintf(u, "%d events", macs[m_sel].n);
        T(dc, f_lbl, RGB(175, 150, 150), 619, 472, 0, u);
    } else {
        T(dc, f_lbl, RGB(175, 150, 150), 619, 452, 0, n_mac ? "Select a macro in the list" : "Click New macro to start");
    }
}

static void status_dot(HDC dc, int on, int cx, int cy)
{
    HBRUSH b; HPEN p; HGDIOBJ ob, op;
    COLORREF fill = on ? RGB(40, 220, 90) : RGB(38, 40, 46);
    COLORREF edge = on ? RGB(150, 255, 180) : RGB(95, 100, 110);
    if (on) {   /* soft glow */
        HBRUSH gb = CreateSolidBrush(RGB(22, 90, 48)); HPEN gp = CreatePen(PS_SOLID, 1, RGB(22, 90, 48));
        ob = SelectObject(dc, gb); op = SelectObject(dc, gp);
        Ellipse(dc, cx - 9, cy - 9, cx + 10, cy + 10);
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(gb); DeleteObject(gp);
    }
    b = CreateSolidBrush(fill); p = CreatePen(PS_SOLID, 1, edge);
    ob = SelectObject(dc, b); op = SelectObject(dc, p);
    Ellipse(dc, cx - 6, cy - 6, cx + 7, cy + 7);
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
}

static void paint_main(HDC dc)
{
    int i; char t[40];
    group_box(dc, 48, 128, 345, 573, lab("tc_msg20", "Key setting"), 120);
    group_box(dc, 621, 128, 941, 573, lab("tc_msg21", "Parameter"), 688);
    for (i = 0; i < 7; i++) {
        int id = C_KEY0 + i, y = ctl[id].y + 15, s;
        status_dot(dc, (btn_shown() >> i) & 1, 69, y);
        skin_ctr(dc, SK_NUM1 + i, 99, y);
        s = (down == id && hot == id) ? SK_BTN_D : (hot == id ? SK_BTN_O : SK_BTN_N);
        skin_draw(dc, &sk[s], ctl[id].x, ctl[id].y);
        T(dc, f_b12, btn_color(id), ctl[id].x + 67, y, 1, key_name(i));
    }

    draw_checkbox(dc, C_CK_TOP, g_top, 70, 530);
    T(dc, f_val, CLR_VAL, 87, 530, 0, "Always on top (over taskbar)");
    draw_checkbox(dc, C_CK_START, g_startup, 70, 556);
    T(dc, f_val, CLR_VAL, 87, 556, 0, "Start with Windows (in the tray)");
    T(dc, f_lbl, CLR_LBL, 646, 177, 0, lab("tc_adv_str6", "Report rate"));
    draw_hslider(dc, C_S_RATE, 205, 4);
    sprintf(t, "%d Hz", rate_hz[d.rate_i]);
    T(dc, f_val, CLR_VAL, 909, 230, 2, t);

    T(dc, f_lbl, CLR_LBL, 646, 273, 0, lab("tc_adv_str2", "Mouse sensitivity"));
    draw_hslider(dc, C_S_SENS, 299, 11);
    draw_checkbox(dc, C_CK_PREC, d.prec, 659, 326);
    T(dc, f_val, CLR_VAL, 676, 326, 0, lab("tc_adv_str5", "Improve pointer precision"));
    sprintf(t, "%d", d.sens);
    T(dc, f_val, CLR_VAL, 909, 323, 2, t);

    T(dc, f_lbl, CLR_LBL, 646, 381, 0, lab("tc_adv_str3", "Scrolling speed"));
    draw_hslider(dc, C_S_SCROLL, 407, 10);
    draw_checkbox(dc, C_CK_SPAGE, d.spage, 659, 434);
    T(dc, f_val, CLR_VAL, 676, 434, 0, lab("tc_adv_str4", "Scroll one page"));
    sprintf(t, "%d", d.scroll);
    T(dc, f_val, CLR_VAL, 909, 431, 2, t);

    T(dc, f_lbl, CLR_LBL, 646, 489, 0, lab("tc_adv_str1", "Double-click speed"));
    draw_hslider(dc, C_S_DBL, 515, 10);
    sprintf(t, "%d", d.dbl);
    T(dc, f_val, CLR_VAL, 909, 539, 2, t);
}

static void paint_adv(HDC dc)
{
    static const COLORREF defc[4] = { RGB(255, 0, 0), RGB(0, 0, 255), RGB(0, 255, 0), RGB(255, 0, 255) };
    int i, y; char t[40];
    group_box(dc, 48, 128, 568, 573, "DPI Stages", 120);
    group_box(dc, 576, 128, 941, 573, lab("tc_msg23", "LED"), 646);

    for (i = 0; i < 4; i++) {
        int tx, k; COLORREF c = defc[i];
        y = dpi_row_y[i];
        c = RGB(d.rgb[i][0], d.rgb[i][1], d.rgb[i][2]);
        (void)defc;
        skin_ctr(dc, cur_stage == i ? SK_RADIO_D : SK_RADIO_N, 66, y);
        draw_checkbox(dc, C_DEN0 + i, d.dpi_en[i], 92, y);
        fill(dc, 113, y - 11, 22, 22, hot == C_SW0 + i ? RGB(230, 230, 230) : RGB(70, 70, 76));
        fill(dc, 115, y - 9, 18, 18, c);
        skin_draw(dc, &sk[SK_DPIBAR], 150, y - 7);
        for (k = 0; k < 10; k++) skin_ctr(dc, SK_DOT, DPI_X0 + DPI_STEP * k, y);
        tx = DPI_X0 + DPI_STEP * d.dpi_idx[i];
        skin_ctr(dc, SK_SL1, tx, y - 13);
        skin_ctr(dc, SK_SL2, tx, y + 12);
        sprintf(t, "%d", dpi_value(d.dpi_idx[i]));
        T(dc, f_b13, d.dpi_en[i] ? CLR_VAL : RGB(120, 120, 120), 503, y, 0, t);
    }

    {
        static const int ry[4] = { 176, 246, 316, 456 };
        const char *rl[4];
        rl[0] = lab("tc_adv_str8", "Steady"); rl[1] = lab("tc_adv_str9", "Breathe");
        rl[2] = lab("tc_adv_str10", "Blink");  rl[3] = lab("tc_adv_str17", "Steady");
        for (i = 0; i < 4; i++) {
            draw_radio(dc, C_R0 + i, i < 3 && d.led_mode == i, 617, ry[i]);
            T(dc, f_lbl, CLR_LBL, 634, ry[i], 0, rl[i]);
        }
    }
    T(dc, f_lbl, CLR_LBL, 706, 155, 0, lab("tc_adv_str7", "Brightness"));
    draw_combo_state(dc, C_CB_BRIGHT);
    T(dc, f_lbl, CLR_LBL, 706, 225, 0, lab("tc_adv_str19", "Speed"));
    draw_combo_state(dc, C_CB_BSPEED);
    T(dc, f_lbl, CLR_LBL, 706, 295, 0, lab("tc_adv_str14", "Frequency"));
    T(dc, f_lbl, CLR_LBL, 816, 295, 0, lab("tc_adv_str15", "Times"));
    draw_combo_state(dc, C_CB_FREQ);
    draw_combo_state(dc, C_CB_TIMES);
    T(dc, f_lbl, CLR_LBL, 658, 352, 1, "+");
    T(dc, f_lbl, CLR_LBL, 706, 353, 0, lab("tc_adv_str13", "Lighting effect"));
    if (d.led_mode == 2)
        T(dc, f_lbl, CLR_LBL, 816, 353, 0,
          d.blink_fx == 1 ? lab("tc_adv_str7", "Brightness") : lab("tc_adv_str19", "Speed"));
    T(dc, f_lbl, CLR_LBL, 649, 378, 0, lab("tc_adv_str11", "Effect"));
    draw_combo_state(dc, C_CB_FX1);
    draw_combo_state(dc, C_CB_FX1P);

    T(dc, f_lbl, CLR_LBL, 706, 435, 0, lab("tc_adv_str12", "Time"));
    draw_combo(dc, C_CB_TIME4, NULL);
    T(dc, f_lbl, CLR_LBL, 658, 492, 1, "+");
    T(dc, f_lbl, CLR_LBL, 706, 493, 0, lab("tc_adv_str13", "Lighting effect"));
    T(dc, f_lbl, CLR_LBL, 649, 518, 0, lab("tc_adv_str11", "Effect"));
    draw_combo(dc, C_CB_FX2, NULL);
    draw_combo(dc, C_CB_FX2P, NULL);
}

static void paint_macro(HDC dc)
{
    int i;
    T(dc, f_b14, RGB(235, 235, 235), 124, 157, 0, lab("tc_macro_list", "Macro list"));
    T(dc, f_b14, RGB(235, 235, 235), 366, 157, 0, lab("tc_macro_key_list", "Key list"));
    fill(dc, 122, 169, 203, 319, RGB(122, 44, 44));
    fill(dc, 364, 169, 173, 319, RGB(122, 44, 44));
    paint_macro_lists(dc);
    for (i = 0; i < 2; i++) {
        int x = (i == 0) ? 120 : 362, sx;
        int a = (i == 0) ? C_M_NEW : C_M_MOD, b = (i == 0) ? C_M_DEL1 : C_M_DEL2;
        skin_draw(dc, &sk[SK_MAC_N], x + 83 - sk[SK_MAC_N].w / 2, 503);
        if (down == a && hot == a) { sx = 0; skin_draw_part(dc, &sk[SK_MAC_D], x, 503, sx, 83); }
        if (down == b && hot == b) { sx = 83; skin_draw_part(dc, &sk[SK_MAC_D], x + 83, 503, sx, 83); }
    }
    T(dc, f_b12, CLR_VAL, 164, 520, 1, lab("tc_macro_msg5", "New macro"));
    T(dc, f_b12, CLR_VAL, 247, 520, 1, lab("tc_macro_msg10", "Delete"));
    T(dc, f_b12, CLR_VAL, 406, 520, 1, lab("tc_macro_msg7", "Modify"));
    T(dc, f_b12, CLR_VAL, 489, 520, 1, lab("tc_macro_msg10", "Delete"));
    skin_draw(dc, &sk[(down == C_M_REC && hot == C_M_REC) ? SK_REC_D : SK_REC_N], 617, 168);
    T(dc, f_b12, CLR_VAL, 682, 185, 1, lab("tc_macro_start", "Start record"));
    draw_checkbox(dc, C_MK_AUTO, d.m_auto, 627, 232);
    T(dc, f_val, CLR_VAL, 643, 232, 0, lab("tc_macro_auto", "Automatic recording time delay"));
    {
        static const int ry[3] = { 259, 287, 315 };
        const char *rl[3];
        rl[0] = lab("tc_macro_loop2", "Cycle until the key released");
        rl[1] = lab("tc_macro_loop3", "Cycle until any key pressed");
        rl[2] = lab("tc_macro_loop1", "Specified cycle times");
        for (i = 0; i < 3; i++) {
            draw_radio(dc, C_MR0 + i, (m_sel >= 0 ? macs[m_sel].mode : d.m_radio) == i, 627, ry[i]);
            T(dc, f_val, CLR_VAL, 644, ry[i], 0, rl[i]);
        }
    }
    fill(dc, 644, 331, 80, 20, RGB(90, 90, 92));
    fill(dc, 645, 332, 78, 18, RGB(14, 14, 14));
    if (m_sel >= 0) { char tt[8]; sprintf(tt, "%d", macs[m_sel].times); T(dc, f_val, CLR_VAL, 684, 341, 1, tt); }
    T(dc, f_lbl, RGB(175, 150, 150), 619, 391, 0, lab("tc_macro_loop", "Insert event"));
    draw_combo(dc, C_MCB_INS, "Insert...");
}

static void paint_support(HDC dc)
{
    static const char *cap[3] = { "GitHub", "Support", "About" };
    int i;
    T(dc, f_b14, CLR_VAL, 934, 392, 2, APP_TITLE);
    T(dc, f_lbl, RGB(214, 150, 125), 934, 414, 2, "Settings utility  -  Version " CLONE_VER);
    T(dc, f_lbl, RGB(170, 170, 176), 934, 433, 2, build_stamp());
    T(dc, f_lbl, RGB(170, 170, 176), 934, 452, 2, "Free and open source");
    for (i = 0; i < 3; i++) {
        int id = C_SUP_GH + i, s = (down == id && hot == id) ? SK_BTN_D : (hot == id ? SK_BTN_O : SK_BTN_N);
        skin_draw(dc, &sk[s], ctl[id].x, ctl[id].y);
        T(dc, f_b12, btn_color(id), ctl[id].x + 67, ctl[id].y + 15, 1, cap[i]);
    }
}

static void paint_all(HDC dc)
{
    paint_common(dc);
    if (cur_page == P_MAIN)       paint_main(dc);
    else if (cur_page == P_ADV)   paint_adv(dc);
    else if (cur_page == P_MACRO) paint_macro(dc);
    else if (cur_page == P_SUP)   paint_support(dc);
}

/* ---- interaction ------------------------------------------------------------------ */
static int hit_test(int x, int y)
{
    int i;
    for (i = 0; i < C_COUNT; i++) {
        if (ctl[i].page != -1 && ctl[i].page != cur_page) continue;
        if (x >= ctl[i].x && x < ctl[i].x + ctl[i].w && y >= ctl[i].y && y < ctl[i].y + ctl[i].h) return i;
    }
    return -1;
}

static void do_load_from_device(void)
{
    char m[200];
    draft_from_windows();
    kd_from_km();
    if (g->dev.found && hid_read_config(&g->dev) == 0) draft_from_device();
    _snprintf(m, sizeof(m), g->dev.found ? "Settings reloaded from the mouse" : "Mouse offline - showing defaults");
    set_msg(m);
}

static void do_apply(void)
{
    char why[200], kw[200];
    int rc, krc = 0, had_keys = keys_dirty;
    apply_windows();
    kw[0] = '\0';
    if (keys_dirty) krc = keys_apply(kw, sizeof(kw));
    rc = do_apply_device(why, sizeof(why));
    why[sizeof(why) - 1] = '\0'; kw[sizeof(kw) - 1] = '\0';
    prof_save(cur_prof);
    if (had_keys && (krc != 0 || rc == 0)) set_msg(kw);
    else set_msg(why);
}

/* ==== system tray icon, "start with Windows", About box =====================
 * The tray icon is always present while the program runs.  The window's close
 * button hides the window to the tray; "Exit" in the tray menu quits for real.
 * Started with the /tray argument (what the Windows startup entry uses) the
 * program starts hidden in the tray.                                          */
#define WM_TRAY          (WM_APP + 10)
#define WM_SHOWME        (WM_APP + 11)
#define IDM_TRAY_CONFIG  9001
#define IDM_TRAY_ABOUT   9002
#define IDM_TRAY_EXIT    9003
#define RUN_KEY          "Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define RUN_VALUE        "MUSG-05 Gaming Mouse"

static NOTIFYICONDATAA g_nid;
static int   g_tray_on = 0, g_quit = 0, g_start_tray = 0, g_tray_try = 0;
static UINT  g_wm_taskbar = 0;
static HICON g_ico_tray = NULL;
static char  g_icon_path[MAX_PATH];

static void startup_expect(char *out, int n)
{
    char exe[MAX_PATH];
    GetModuleFileNameA(NULL, exe, MAX_PATH);
    _snprintf(out, n, "\"%s\" /tray", exe);
    out[n - 1] = '\0';
}

static int startup_get(void)
{
    HKEY k; char have[MAX_PATH + 16], want[MAX_PATH + 16]; DWORD n = sizeof(have), ty = 0; int ok = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    if (RegQueryValueExA(k, RUN_VALUE, NULL, &ty, (LPBYTE)have, &n) == ERROR_SUCCESS && ty == REG_SZ) {
        have[sizeof(have) - 1] = '\0';
        startup_expect(want, sizeof(want));
        ok = (lstrcmpiA(have, want) == 0);
    }
    RegCloseKey(k);
    return ok;
}

static int startup_set(int on)
{
    HKEY k; int ok = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_SET_VALUE, &k) != ERROR_SUCCESS) return 0;
    if (on) {
        char v[MAX_PATH + 16];
        startup_expect(v, sizeof(v));
        ok = (RegSetValueExA(k, RUN_VALUE, 0, REG_SZ, (const BYTE *)v, (DWORD)lstrlenA(v) + 1) == ERROR_SUCCESS);
    } else {
        LONG r = RegDeleteValueA(k, RUN_VALUE);
        ok = (r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND);
    }
    RegCloseKey(k);
    return ok;
}

static void tray_add(void)
{
    memset(&g_nid, 0, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAY;
    g_nid.hIcon = g_ico_tray ? g_ico_tray : LoadIcon(NULL, IDI_APPLICATION);
    lstrcpynA(g_nid.szTip, APP_TITLE, sizeof(g_nid.szTip));
    g_tray_on = Shell_NotifyIconA(NIM_ADD, &g_nid) ? 1 : 0;
}

static void tray_remove(void)
{
    if (g_tray_on) { Shell_NotifyIconA(NIM_DELETE, &g_nid); g_tray_on = 0; }
}

static void tray_balloon_once(void)
{
    char path[MAX_PATH];
    set_path(path, sizeof(path));
    if (!g_tray_on || GetPrivateProfileIntA("UI", "trayhint", 0, path)) return;
    g_nid.uFlags = NIF_INFO;
    lstrcpynA(g_nid.szInfoTitle, APP_TITLE, sizeof(g_nid.szInfoTitle));
    lstrcpynA(g_nid.szInfo, "Still running in the system tray. Double-click the icon to open it again, "
                            "or right-click it and choose Exit to close the program.", sizeof(g_nid.szInfo));
    g_nid.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconA(NIM_MODIFY, &g_nid);
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    CreateDirectoryA(g->data_dir, NULL);
    WritePrivateProfileStringA("UI", "trayhint", "1", path);
}

static void show_main(void)
{
    if (!g_hwnd) return;
    if (IsIconic(g_hwnd)) ShowWindow(g_hwnd, SW_RESTORE); else ShowWindow(g_hwnd, SW_SHOW);
    apply_topmost();
    SetForegroundWindow(g_hwnd);
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void hide_to_tray(void)
{
    if (!g_tray_on) { g_quit = 1; DestroyWindow(g_hwnd); return; }   /* no tray: close really exits */
    ShowWindow(g_hwnd, SW_HIDE);
    tray_balloon_once();
}

static void quit_app(void)
{
    if (!IsWindowEnabled(g_hwnd)) { show_main(); return; }           /* a dialog is open: finish it first */
    g_quit = 1;
    DestroyWindow(g_hwnd);
}

/* ---- About box ---------------------------------------------------------- */
#define AB_W        560
static int ab_h = 520, ab_kind = 0;              /* kind 0 = About, 1 = Support */
static RECT ab_link[3];
static int ab_lhot = -1;
static const char *ab_link_txt[3] = { "github.com/quadrant2005/SMART-MOUSE-MUSG-05", "github.com/quadrant2005/SMART-MOUSE-MUSG-05/issues", "github.com/quadrant2005/SMART-MOUSE-MUSG-05/releases" };
static const char *ab_link_url[3] = { GITHUB_URL, GITHUB_URL "/issues", GITHUB_URL "/releases" };
static const char *ab_link_lbl[3] = { "Project page", "Report a problem", "Downloads" };
static const char *ab_lbl[8] = { "Version", "Build", "Compiler", "Architecture", "Mouse", "Running on", "Compatible with", "Settings folder" };
static char   ab_val[8][MAX_PATH + 8];
static int    ab_done = 0, ab_hot = 0, ab_mouse_ok = 0;
static HICON  ab_icon = NULL;
static HFONT  ab_f_t, ab_f_s, ab_f_l, ab_f_v, ab_f_n;
static RECT   ab_btn;

static void ab_os(char *out, int n)
{
    typedef LONG (WINAPI *RtlGetVersion_t)(OSVERSIONINFOEXW *);
    typedef BOOL (WINAPI *IsWow64_t)(HANDLE, PBOOL);
    OSVERSIONINFOEXW vi; RtlGetVersion_t rv; IsWow64_t w64; BOOL wow = FALSE;
    const char *name; char nm[40], bits[16];
    HMODULE nt = GetModuleHandleA("ntdll.dll"), k32 = GetModuleHandleA("kernel32.dll");
    memset(&vi, 0, sizeof(vi)); vi.dwOSVersionInfoSize = sizeof(vi);
    rv = nt ? (RtlGetVersion_t)GetProcAddress(nt, "RtlGetVersion") : NULL;
    if (!rv || rv(&vi) != 0) { _snprintf(out, n, "Windows (version unknown)"); out[n - 1] = '\0'; return; }
    if (vi.dwMajorVersion == 10 && vi.dwBuildNumber >= 22000) name = "Windows 11";
    else if (vi.dwMajorVersion == 10) name = "Windows 10";
    else if (vi.dwMajorVersion == 6 && vi.dwMinorVersion == 3) name = "Windows 8.1";
    else if (vi.dwMajorVersion == 6 && vi.dwMinorVersion == 2) name = "Windows 8";
    else if (vi.dwMajorVersion == 6 && vi.dwMinorVersion == 1) name = "Windows 7";
    else { _snprintf(nm, sizeof(nm), "Windows %lu.%lu", (unsigned long)vi.dwMajorVersion, (unsigned long)vi.dwMinorVersion); nm[sizeof(nm) - 1] = '\0'; name = nm; }
    w64 = k32 ? (IsWow64_t)GetProcAddress(k32, "IsWow64Process") : NULL;
    if (w64) w64(GetCurrentProcess(), &wow);
    strcpy(bits, wow ? "64-bit" : "32-bit");
    _snprintf(out, n, "%s %s (build %lu)", name, bits, (unsigned long)vi.dwBuildNumber);
    out[n - 1] = '\0';
}

static void ab_fill(void)
{
    static const char *mo = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *dt = __DATE__, *tm = __TIME__;
    int mi = 0, k, day;
    for (k = 0; k < 12; k++) if (strncmp(dt, mo + k * 3, 3) == 0) mi = k + 1;
    day = (dt[4] == ' ') ? dt[5] - '0' : (dt[4] - '0') * 10 + dt[5] - '0';
    sprintf(ab_val[0], "%s", CLONE_VER);
    sprintf(ab_val[1], "%.4s%02d%02d.%.2s%.2s   (%d %.3s %.4s, %.5s)", dt + 7, mi, day, tm, tm + 3, day, dt, dt + 7, tm);
#ifdef _MSC_VER
    sprintf(ab_val[2], "Microsoft Visual C++ (MSC %d), plain C89", _MSC_VER);
#else
    sprintf(ab_val[2], "GCC %s (MinGW), plain C89", __VERSION__);
#endif
    sprintf(ab_val[3], "32-bit (x86) native Win32 program");
    ab_mouse_ok = (g && g->dev.found) ? 1 : 0;
    if (ab_mouse_ok) sprintf(ab_val[4], "Connected  (USB VID %04X, PID %04X)", OEM_VID, OEM_PID);
    else             sprintf(ab_val[4], "Not connected");
    ab_os(ab_val[5], sizeof(ab_val[5]));
    sprintf(ab_val[6], "Windows 7, 8, 8.1, 10 and 11 (32-bit and 64-bit)");
    _snprintf(ab_val[7], sizeof(ab_val[7]), "%s", (g && g->data_dir[0]) ? g->data_dir : "-");
    ab_val[7][sizeof(ab_val[7]) - 1] = '\0';
}

static void ab_text(HDC dc, HFONT f, COLORREF c, int x, int y, int w, int h, UINT fl, const char *s)
{
    RECT r; HGDIOBJ old;
    r.left = x; r.top = y; r.right = x + w; r.bottom = y + h;
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, c);
    old = SelectObject(dc, f);
    DrawTextA(dc, s, -1, &r, fl | DT_NOPREFIX);
    SelectObject(dc, old);
}

static void ab_paint(HDC dc)
{
    TRIVERTEX tv[2]; GRADIENT_RECT gr; RECT r; HBRUSH br; int i, y;
    const COLORREF BG = RGB(14, 14, 16), ACC = RGB(255, 96, 32);

    r.left = 0; r.top = 0; r.right = AB_W; r.bottom = ab_h;
    br = CreateSolidBrush(BG); FillRect(dc, &r, br); DeleteObject(br);

    /* header band: deep red fading to the window colour */
    tv[0].x = 0;    tv[0].y = 0;  tv[0].Red = 0x5A00; tv[0].Green = 0x0E00; tv[0].Blue = 0x0A00; tv[0].Alpha = 0;
    tv[1].x = AB_W; tv[1].y = 96; tv[1].Red = 0x0E00; tv[1].Green = 0x0E00; tv[1].Blue = 0x1000; tv[1].Alpha = 0;
    gr.UpperLeft = 0; gr.LowerRight = 1;
    GradientFill(dc, tv, 2, &gr, 1, GRADIENT_FILL_RECT_H);
    r.left = 0; r.top = 96; r.right = AB_W; r.bottom = 98;
    br = CreateSolidBrush(ACC); FillRect(dc, &r, br); DeleteObject(br);

    if (ab_icon) DrawIconEx(dc, 26, 24, ab_icon, 48, 48, 0, NULL, DI_NORMAL);
    ab_text(dc, ab_f_t, RGB(255, 255, 255), 92, 22, AB_W - 110, 32, DT_LEFT | DT_SINGLELINE | DT_VCENTER, APP_TITLE);
    ab_text(dc, ab_f_s, RGB(255, 170, 130), 92, 56, AB_W - 110, 20, DT_LEFT | DT_SINGLELINE | DT_VCENTER,
            ab_kind ? "Help, bug reports and project links" : "Settings utility for the Gembird MUSG-05 gaming mouse");

    if (ab_kind) {
        y = 122;
        for (i = 0; i < 3; i++, y += 30) {
            ab_text(dc, ab_f_l, RGB(150, 150, 158), 28, y, 130, 22, DT_LEFT | DT_SINGLELINE | DT_VCENTER, ab_link_lbl[i]);
            ab_link[i].left = 168; ab_link[i].top = y; ab_link[i].right = AB_W - 24; ab_link[i].bottom = y + 22;
            ab_text(dc, ab_f_v, ab_lhot == i ? RGB(255, 190, 150) : ACC, 168, y, AB_W - 168 - 24, 22,
                    DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, ab_link_txt[i]);
        }
        r.left = 28; r.right = AB_W - 28; r.top = y + 14; r.bottom = y + 15;
        br = CreateSolidBrush(RGB(60, 28, 24)); FillRect(dc, &r, br); DeleteObject(br);
        ab_text(dc, ab_f_n, RGB(190, 190, 196), 28, y + 28, AB_W - 56, 70, DT_LEFT | DT_WORDBREAK,
                "More support information will be added here. Until then, please use the project page for questions, "
                "bug reports and updates.");
    } else {
    y = 118;
    for (i = 0; i < 8; i++, y += 26) {
        COLORREF vc = RGB(235, 235, 235);
        if (i == 4) vc = ab_mouse_ok ? RGB(120, 225, 130) : RGB(255, 150, 110);
        ab_text(dc, ab_f_l, RGB(150, 150, 158), 28, y, 130, 22, DT_LEFT | DT_SINGLELINE | DT_VCENTER, ab_lbl[i]);
        ab_text(dc, ab_f_v, vc, 168, y, AB_W - 168 - 24, 22,
                DT_LEFT | DT_SINGLELINE | DT_VCENTER | (i == 7 ? DT_PATH_ELLIPSIS : DT_END_ELLIPSIS), ab_val[i]);
    }
    /* compatibility note, separator, description */
    ab_text(dc, ab_f_n, RGB(165, 165, 172), 168, y - 2, AB_W - 168 - 24, 40, DT_LEFT | DT_WORDBREAK,
            "Tested on the developer's own PC only. Other Windows versions are expected to work but have not been tested.");
    r.left = 28; r.right = AB_W - 28; r.top = y + 50; r.bottom = y + 51;
    br = CreateSolidBrush(RGB(60, 28, 24)); FillRect(dc, &r, br); DeleteObject(br);
    ab_text(dc, ab_f_n, RGB(190, 190, 196), 28, y + 62, AB_W - 56, 66, DT_LEFT | DT_WORDBREAK,
            "An independent, community-made replacement for the discontinued MUSG-05 Gaming Mouse settings program. "
            "It talks to the mouse directly over its USB HID interface. "
            "Not affiliated with or endorsed by Gembird or the original manufacturer.");

    }

    /* OK button */
    ab_btn.left = AB_W - 24 - 120; ab_btn.right = AB_W - 24; ab_btn.top = ab_h - 24 - 32; ab_btn.bottom = ab_h - 24;
    br = CreateSolidBrush(ab_hot ? RGB(176, 40, 22) : RGB(120, 24, 16)); FillRect(dc, &ab_btn, br); DeleteObject(br);
    br = CreateSolidBrush(ACC); FrameRect(dc, &ab_btn, br); DeleteObject(br);
    ab_text(dc, ab_f_l, RGB(255, 255, 255), ab_btn.left, ab_btn.top, 120, 32, DT_CENTER | DT_SINGLELINE | DT_VCENTER, "OK");
}

static LRESULT CALLBACK AboutProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, AB_W, ab_h);
        HGDIOBJ old = SelectObject(mem, bmp);
        ab_paint(mem);
        BitBlt(dc, 0, 0, AB_W, ab_h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT p; int hot; p.x = (short)LOWORD(l); p.y = (short)HIWORD(l);
        hot = PtInRect(&ab_btn, p) ? 1 : 0;
        if (hot != ab_hot) { ab_hot = hot; InvalidateRect(h, &ab_btn, FALSE); }
        if (ab_kind) {
            int k, lh = -1;
            for (k = 0; k < 3; k++) if (PtInRect(&ab_link[k], p)) lh = k;
            if (lh != ab_lhot) { ab_lhot = lh; InvalidateRect(h, NULL, FALSE); }
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT p; p.x = (short)LOWORD(l); p.y = (short)HIWORD(l);
        if (PtInRect(&ab_btn, p)) ab_done = 1;
        else if (ab_kind && ab_lhot >= 0) open_url(ab_link_url[ab_lhot]);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(l) == HTCLIENT) { SetCursor(LoadCursor(NULL, (ab_hot || ab_lhot >= 0) ? IDC_HAND : IDC_ARROW)); return TRUE; }
        break;
    case WM_KEYDOWN:
        if (w == VK_RETURN || w == VK_ESCAPE || w == VK_SPACE) ab_done = 1;
        return 0;
    case WM_CLOSE: ab_done = 1; return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

static void info_show(int kind)
{
    static int busy = 0;
    MSG ms; HWND aw, owner; RECT rc, wa; int ow, oh, x, y, parent_vis;
    if (busy) return;
    if (!IsWindowEnabled(g_hwnd)) { show_main(); return; }
    busy = 1;
    ab_kind = kind; ab_h = kind ? 350 : 520;
    ab_fill(); ab_done = 0; ab_hot = 0; ab_lhot = -1;
    ab_f_t = mkfont(26, 1); ab_f_s = mkfont(14, 0); ab_f_l = mkfont(14, 1); ab_f_v = mkfont(14, 0); ab_f_n = mkfont(13, 0);
    ab_icon = g_icon_path[0] ? (HICON)LoadImageA(NULL, g_icon_path, IMAGE_ICON, 48, 48, LR_LOADFROMFILE) : NULL;

    rc.left = 0; rc.top = 0; rc.right = AB_W; rc.bottom = ab_h;
    AdjustWindowRectEx(&rc, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    ow = rc.right - rc.left; oh = rc.bottom - rc.top;
    parent_vis = IsWindowVisible(g_hwnd) && !IsIconic(g_hwnd);
    owner = parent_vis ? g_hwnd : NULL;
    if (parent_vis) GetWindowRect(g_hwnd, &wa);
    else SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
    x = wa.left + ((wa.right - wa.left) - ow) / 2; y = wa.top + ((wa.bottom - wa.top) - oh) / 2;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    aw = CreateWindowExA(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, "OemDrvAbout", kind ? "Support - " APP_TITLE : "About " APP_TITLE,
                         WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, ow, oh, owner, NULL, GetModuleHandleA(NULL), NULL);
    if (aw) {
        if (g_ico_tray) { SendMessageA(aw, WM_SETICON, ICON_SMALL, (LPARAM)g_ico_tray); }
        if (owner) EnableWindow(owner, FALSE);
        ShowWindow(aw, SW_SHOW); SetForegroundWindow(aw); SetFocus(aw);
        while (!ab_done && GetMessageA(&ms, NULL, 0, 0) > 0) { TranslateMessage(&ms); DispatchMessageA(&ms); }
        if (owner) EnableWindow(owner, TRUE);
        DestroyWindow(aw);
        if (owner) SetForegroundWindow(owner);
    }
    DeleteObject(ab_f_t); DeleteObject(ab_f_s); DeleteObject(ab_f_l); DeleteObject(ab_f_v); DeleteObject(ab_f_n);
    if (ab_icon) { DestroyIcon(ab_icon); ab_icon = NULL; }
    busy = 0;
}

static void about_show(void)   { info_show(0); }
static void support_show(void) { info_show(1); }

static void open_url(const char *url)
{
    if ((INT_PTR)ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL) <= 32)
        set_msg("Could not open the web page - is a browser set up?");
}

static void tray_menu(void)
{
    POINT pt; HMENU mn; int cmd;
    mn = CreatePopupMenu();
    AppendMenuA(mn, MF_STRING, IDM_TRAY_CONFIG, "Configuration");
    AppendMenuA(mn, MF_STRING, IDM_TRAY_ABOUT, "About");
    AppendMenuA(mn, MF_SEPARATOR, 0, NULL);
    AppendMenuA(mn, MF_STRING, IDM_TRAY_EXIT, "Exit");
    SetMenuDefaultItem(mn, IDM_TRAY_CONFIG, FALSE);
    GetCursorPos(&pt);
    SetForegroundWindow(g_hwnd);                 /* so the menu closes when the user clicks elsewhere */
    cmd = (int)TrackPopupMenu(mn, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, g_hwnd, NULL);
    PostMessageA(g_hwnd, WM_NULL, 0, 0);
    DestroyMenu(mn);
    if (cmd == IDM_TRAY_CONFIG) show_main();
    else if (cmd == IDM_TRAY_ABOUT) about_show();
    else if (cmd == IDM_TRAY_EXIT) quit_app();
}

static void activate(int id)
{
    if (id >= C_TAB0 && id <= C_TAB3) { drop_close(); cur_page = id - C_TAB0; msg[0] = '\0'; return; }
    if (id == C_MIN) { ShowWindow(g_hwnd, SW_MINIMIZE); return; }
    if (id == C_EXIT) { hide_to_tray(); return; }
    if (id == C_SUP_GH)    { open_url(GITHUB_URL); return; }
    if (id == C_SUP_HELP)  { support_show(); return; }
    if (id == C_SUP_ABOUT) { about_show(); return; }
    if (id == C_CK_START) {
        if (startup_set(!g_startup)) {
            g_startup = !g_startup;
            set_msg(g_startup ? "MUSG-05 will now start with Windows, minimised to the tray"
                              : "MUSG-05 will no longer start with Windows");
        } else set_msg("Could not change the Windows startup setting");
        return;
    }
    if (id == C_MAX) { toggle_full(); return; }
    if (id == C_CK_TOP) { g_top = !g_top; settings_save(); apply_topmost(); return; }
    if (id >= C_PROF0 && id <= C_PROF6) {
        int p = id - C_PROF0;
        char m[120];
        if (p != cur_prof) {
            cur_prof = p;
            if (prof_load(p)) _snprintf(m, sizeof(m), "%s loaded - press Apply to send it to the mouse", prof_lbl[p]);
            else _snprintf(m, sizeof(m), "%s is new (copy of current settings) - press Apply to save", prof_lbl[p]);
            m[sizeof(m) - 1] = '\0';
            d.rate_dirty = d.dpi_dirty = d.led_dirty = d.rgb_dirty = 1;
            set_msg(m);
        }
        return;
    }
    if (id == C_APPLY) { do_apply(); return; }
    if (id == C_CANCEL) { do_load_from_device(); return; }
    if (id == C_RESTORE) {
        if (MessageBoxA(g_hwnd, "Are you sure you want to restore the default mouse settings?\n"
                                "(Nothing is sent to the mouse until you press Apply.)",
                        APP_TITLE, MB_YESNO | MB_ICONQUESTION) == IDYES) {
            Draft keep = d;
            draft_defaults();
            d.sens = keep.sens; d.prec = keep.prec; d.scroll = keep.scroll; d.spage = keep.spage; d.dbl = keep.dbl;
            if (g && g->cfg.report_rate) {
                int hzv = g->cfg.report_rate == 0x1000 ? 1000 : g->cfg.report_rate == 0x500 ? 500 :
                          g->cfg.report_rate == 0x250 ? 250 : g->cfg.report_rate == 0x125 ? 125 : 500;
                d.rate_i = hzv == 125 ? 0 : hzv == 250 ? 1 : hzv == 500 ? 2 : 3;
            }
            d.rate_dirty = d.dpi_dirty = d.led_dirty = d.rgb_dirty = 1;
            set_msg("Defaults loaded - press Apply to send them to the mouse");
        }
        return;
    }
    if (id >= C_KEY0 && id <= C_KEY6) {
        menu_open(id - C_KEY0);
        return;
    }
    if (id == C_CK_PREC)  { d.prec = !d.prec; return; }
    if (id == C_CK_SPAGE) { d.spage = !d.spage; return; }
    if (id >= C_DEN0 && id <= C_DEN3) {
        int r = id - C_DEN0, n = d.dpi_en[0] + d.dpi_en[1] + d.dpi_en[2] + d.dpi_en[3];
        if (d.dpi_en[r] && n <= 1) { set_msg("You can not disable all DPI stage"); return; }
        d.dpi_en[r] = !d.dpi_en[r]; d.dpi_dirty = 1; return;
    }
    if (id >= C_SW0 && id <= C_SW3) {
        static COLORREF custom[16];
        CHOOSECOLORA cc;
        int r = id - C_SW0;
        memset(&cc, 0, sizeof(cc));
        cc.lStructSize = sizeof(cc);
        cc.hwndOwner = g_hwnd;
        cc.rgbResult = RGB(d.rgb[r][0], d.rgb[r][1], d.rgb[r][2]);
        cc.lpCustColors = custom;
        cc.Flags = CC_RGBINIT | CC_FULLOPEN;
        if (ChooseColorA(&cc)) {
            d.rgb[r][0] = GetRValue(cc.rgbResult); d.rgb[r][1] = GetGValue(cc.rgbResult); d.rgb[r][2] = GetBValue(cc.rgbResult);
            d.rgb_dirty = 1;
        }
        return;
    }
    if (id >= C_R0 && id <= C_R2) { d.led_mode = id - C_R0; d.led_dirty = 1; return; }
    if (id == C_R3) { set_msg("This lighting mode is not decoded yet."); return; }
    if (id >= C_CB_BRIGHT && id <= C_CB_FX2P) { open_combo(id); return; }
    if (id == C_MK_AUTO) { d.m_auto = !d.m_auto; return; }
    if (id >= C_MR0 && id <= C_MR2) { macro_mode(id - C_MR0); return; }
    if (id >= C_M_NEW && id <= C_M_REC) {
        switch (id) {
        case C_M_NEW: macro_new(); break;
        case C_M_DEL1: macro_del(); break;
        case C_M_MOD: ev_modify(); break;
        case C_M_DEL2: ev_delete(); break;
        default: macro_record(); break;
        }
        return;
    }
    if (id == C_MCB_INS) { open_combo(id); return; }
    if (id == C_MTIMES) { macro_times(); return; }
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    int x = (short)LOWORD(l), y = (short)HIWORD(l), id;
    if (m >= WM_MOUSEFIRST && m <= WM_RBUTTONDBLCLK) {
        x = (int)((x - g_ox) / g_sc); y = (int)((y - g_oy) / g_sc);
    }
    if (g_wm_taskbar && m == g_wm_taskbar) { g_tray_on = 0; tray_add(); return 0; }   /* Explorer restarted */
    switch (m) {
    case WM_SIZE: view_update(); InvalidateRect(h, NULL, TRUE); return 0;
    case WM_KEYDOWN:
        if (w == VK_F11) { toggle_full(); return 0; }
        if (w == VK_ESCAPE && g_full) { toggle_full(); return 0; }
        return 0;
    case WM_CREATE: {
        HDC dc = GetDC(h);
        g_back = CreateCompatibleBitmap(dc, WIN_W, WIN_H);
        ReleaseDC(h, dc);
        raw_register(h);
        rp_load();
        mac_load();
        prof_labels_load();
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(w) != WA_INACTIVE && g->dev.found) { km_load(); InvalidateRect(h, NULL, FALSE); }
        return DefWindowProcA(h, m, w, l);
    case WM_INPUT: raw_input((HRAWINPUT)l); return DefWindowProcA(h, m, w, l);
    case WM_HOTKEY:
        if ((int)w >= RP_HOTID && (int)w < RP_HOTID + 7 && rp_path[w - RP_HOTID][0]) rp_run((int)w - RP_HOTID);
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
        HDC mem = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(mem, g_back);
        paint_all(mem);
        if (g_dw == WIN_W && g_dh == WIN_H && g_ox == 0 && g_oy == 0) {
            BitBlt(dc, 0, 0, WIN_W, WIN_H, mem, 0, 0, SRCCOPY);
        } else {
            RECT cr; GetClientRect(h, &cr);
            FillRect(dc, &cr, (HBRUSH)GetStockObject(BLACK_BRUSH));
            SetStretchBltMode(dc, HALFTONE); SetBrushOrgEx(dc, 0, 0, NULL);
            StretchBlt(dc, g_ox, g_oy, g_dw, g_dh, mem, 0, 0, WIN_W, WIN_H, SRCCOPY);
        }
        SelectObject(mem, old); DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (!tracking) {
            TRACKMOUSEEVENT te;
            te.cbSize = sizeof(te); te.dwFlags = TME_LEAVE; te.hwndTrack = h; te.dwHoverTime = 0;
            TrackMouseEvent(&te); tracking = 1;
        }
        if (drag >= 0) { slider_from_x(drag, x); InvalidateRect(h, NULL, FALSE); return 0; }
        id = hit_test(x, y);
        if (id != hot) { hot = id; InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_MOUSELEAVE:
        tracking = 0;
        if (hot != -1) { hot = -1; InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_LBUTTONDBLCLK:
        if (hit_test(x, y) < 0 && y < 92) { toggle_full(); return 0; }
        /* otherwise behave like a second click */
        /* fall through */
    case WM_LBUTTONDOWN:
        if (cur_page == P_MACRO && macro_click(x, y, m == WM_LBUTTONDBLCLK)) { InvalidateRect(h, NULL, FALSE); return 0; }
        id = hit_test(x, y);
        if (id < 0) {
            if (!g_full && (y < 92 || y > 636)) { ReleaseCapture(); SendMessage(h, WM_NCLBUTTONDOWN, HTCAPTION, 0); }
            return 0;
        }
        if (ctl[id].kind == K_SLIDER) { drag = id; SetCapture(h); slider_from_x(id, x); }
        else down = id;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_LBUTTONUP:
        if (drag >= 0) { drag = -1; ReleaseCapture(); InvalidateRect(h, NULL, FALSE); return 0; }
        id = hit_test(x, y);
        if (down >= 0) {
            int dn = down;
            down = -1;
            if (id == dn) activate(dn);
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_MOUSEWHEEL: {
        POINT wp; int dl = (short)HIWORD(w);
        wp.x = (short)LOWORD(l); wp.y = (short)HIWORD(l); ScreenToClient(h, &wp);
        macro_wheel((int)((wp.x - g_ox) / g_sc), (int)((wp.y - g_oy) / g_sc), dl > 0 ? -3 : 3);
        return 0;
    }
    case WM_RBUTTONUP:
        id = hit_test(x, y);
        if (id >= C_PROF0 && id <= C_PROF6) prof_rename(id - C_PROF0);
        return 0;
    case WM_APP + 2:
        app_open_device();
        ui_device_ready();
        return 0;
    case WM_APP + 1:
        cb_pick((int)w, (int)l);
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_TIMER:
        if (w == 1) { KillTimer(h, 1); msg[0] = '\0'; InvalidateRect(h, NULL, FALSE); }
        else if (w == 2) poll_stage();
        else if (w == 3) { InvalidateRect(h, NULL, FALSE); if (!btn_shown()) KillTimer(h, 3); }
        else if (w == 4) {                      /* tray icon retry (Explorer not ready yet at log-on) */
            if (!g_tray_on) tray_add();
            if (g_tray_on) KillTimer(h, 4);
            else if (++g_tray_try >= 10) { KillTimer(h, 4); if (!IsWindowVisible(h)) show_main(); }
        }
        return 0;
    case WM_TRAY:
        if ((UINT)l == WM_LBUTTONDBLCLK) show_main();
        else if ((UINT)l == WM_RBUTTONUP || (UINT)l == WM_CONTEXTMENU) tray_menu();
        return 0;
    case WM_SHOWME: show_main(); return 0;
    case WM_CLOSE: if (g_quit) DestroyWindow(h); else hide_to_tray(); return 0;
    case WM_DESTROY:
        tray_remove();
        if (g_back) DeleteObject(g_back);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

void ui_device_ready(void)
{
    msg[0] = '\0';
    stage_last = stage_pend = -1;
    if (g->dev.found) { draft_from_device(); km_load(); SetTimer(g_hwnd, 2, 250, NULL); }
    else { _snprintf(msg, sizeof(msg), "Mouse offline: %s", g->dev.status); msg[sizeof(msg) - 1] = '\0'; }
    InvalidateRect(g_hwnd, NULL, FALSE);
}

/* ---- public ----------------------------------------------------------------------- */
void ui_refresh_all(HWND h) { InvalidateRect(h, NULL, FALSE); }

void ui_adv_build(AppState *st) { (void)st; }
void ui_macro_build(AppState *st) { (void)st; }

static HFONT mkfont(int h, int bold)
{
    return CreateFontA(-h, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, "Arial");
}

void ui_build_main(AppState *st)
{
    WNDCLASSEXA wc;
    char dir[MAX_PATH], icon[MAX_PATH];
    int i, miss = 0, sx, sy;

    g = st;
    app_log("ui_build_main: start");
    if (app_locate("skins\\main_nr.png", dir, sizeof(dir)) != 0) {
        MessageBoxA(NULL, "Could not find the skins folder (skins\\main_nr.png).\n"
                          "Run OemDRV.exe from the MUSG-05 install folder tree.",
                    APP_TITLE, MB_OK | MB_ICONERROR);
        PostQuitMessage(1);
        return;
    }
    *strrchr(dir, '\\') = '\0';                    /* strip file name -> skins dir */
    if (skin_init(dir) != 0) {
        MessageBoxA(NULL, "GDI+ (gdiplus.dll) could not be started.", APP_TITLE, MB_OK | MB_ICONERROR);
        PostQuitMessage(1);
        return;
    }
    app_log("skins dir=%s", dir);
    for (i = 0; i < SK_COUNT; i++) if (skin_load(&sk[i], sk_name[i]) != 0) { miss++; app_log("skin missing: %s", sk_name[i]); }
    if (miss) {
        char m[160];
        _snprintf(m, sizeof(m), "%d skin image(s) could not be loaded from\n%s", miss, dir);
        m[sizeof(m) - 1] = '\0';
        MessageBoxA(NULL, m, APP_TITLE, MB_OK | MB_ICONWARNING);
    }

    f_lbl = mkfont(14, 0); f_b14 = mkfont(14, 1); f_b13 = mkfont(13, 1);
    f_b12 = mkfont(12, 1); f_val = mkfont(13, 1);

    define_controls();
    draft_defaults();
    draft_from_windows();
    draft_from_device();
    cur_prof = 0;
    msg[0] = '\0';
    if (!st->dev.found) {
        _snprintf(msg, sizeof(msg), "Mouse offline: %s", st->dev.status);
        msg[sizeof(msg) - 1] = '\0';
    }

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "OemDrvSkinMain";
    wc.style = CS_DBLCLKS;
    if (app_locate("appico.ico", icon, sizeof(icon)) == 0) {
        wc.hIcon = (HICON)LoadImageA(NULL, icon, IMAGE_ICON, 32, 32, LR_LOADFROMFILE);
        g_ico_tray = (HICON)LoadImageA(NULL, icon, IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_LOADFROMFILE);
        lstrcpynA(g_icon_path, icon, sizeof(g_icon_path));
    }
    RegisterClassExA(&wc);
    wc.lpfnWndProc = DropProc; wc.lpszClassName = "OemDrvDrop"; wc.hIcon = NULL;
    wc.style = CS_DROPSHADOW;
    RegisterClassExA(&wc);
    wc.lpfnWndProc = MenuProc; wc.lpszClassName = "OemDrvMenu"; wc.style = CS_DROPSHADOW;
    RegisterClassExA(&wc);
    wc.lpfnWndProc = MenuCapProc; wc.lpszClassName = "OemDrvMenuMain";
    RegisterClassExA(&wc);
    wc.lpfnWndProc = DlgProc; wc.lpszClassName = "OemDrvDlg"; wc.style = 0; wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    RegisterClassExA(&wc);
    wc.hbrBackground = NULL;
    wc.lpfnWndProc = PopProc; wc.lpszClassName = "OemDrvPop"; wc.style = 0;
    RegisterClassExA(&wc);
    wc.lpfnWndProc = AboutProc; wc.lpszClassName = "OemDrvAbout"; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassExA(&wc);
    f_pop1 = mkfont(26, 1); f_pop2 = mkfont(40, 1);

    sx = (GetSystemMetrics(SM_CXSCREEN) - WIN_W) / 2;
    sy = (GetSystemMetrics(SM_CYSCREEN) - WIN_H) / 2;
    if (sx < 0) sx = 0;
    if (sy < 0) sy = 0;
    settings_load();
    g_hwnd = CreateWindowExA(WS_EX_APPWINDOW | (g_top ? WS_EX_TOPMOST : 0), "OemDrvSkinMain", APP_TITLE,
                             WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
                             sx, sy, WIN_W, WIN_H, NULL, NULL, wc.hInstance, NULL);
    if (!g_hwnd) {
        char em[120];
        _snprintf(em, sizeof(em), "CreateWindow failed, error %lu", (unsigned long)GetLastError());
        em[sizeof(em) - 1] = '\0';
        app_log("%s", em);
        MessageBoxA(NULL, em, APP_TITLE, MB_OK | MB_ICONERROR);
        PostQuitMessage(1);
        return;
    }
    app_log("window created (topmost=%d)", g_top);
    view_update();
    st->hwnd_main = g_hwnd;
    g_wm_taskbar = RegisterWindowMessageA("TaskbarCreated");
    g_start_tray = (strstr(GetCommandLineA(), "/tray") != NULL);
    tray_add();
    if (!g_tray_on) SetTimer(g_hwnd, 4, 3000, NULL);
    if (g_start_tray && (g_tray_on || g_tray_try == 0)) {
        app_log("started hidden in the tray");           /* stays hidden; timer 4 shows it if no tray appears */
    } else {
        ShowWindow(g_hwnd, SW_SHOW);
        UpdateWindow(g_hwnd);
    }
}

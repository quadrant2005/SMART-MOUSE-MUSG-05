/* ============================================================================
 * ui_main.c -- main window + DPI/RGB/profile panels  (C89, MSVC 2010)
 *
 * The original OemDrv.exe builds its UI in code over PNG skins
 * (skins\main_nr.png background, btn- and Button- state skins, dpi-bar.png,
 * numberN.png labels -- see text.xml caption strings). This clone does the
 * same: one WS_POPUP window, GDI-drawn panels, no dialog resources.
 * ==========================================================================*/

#include <windows.h>
#include "oemdrv.h"
#include "protocol.h"

/* ---- globals (single-instance app; kept minimal, C89 friendly) ------------ */
static AppState *g_ui_st = NULL;           /* shared state (set by ui_build_main) */
static HFONT     g_font = NULL;

/* skin helpers ------------------------------------------------------------- */
static HBITMAP load_skin(const char *name)
{
    char path[MAX_PATH];
    if (!g_ui_st) return (HBITMAP)NULL;
    snprintf(path, sizeof(path), "%s\\assets\\skins\\%s", g_ui_st->base_dir, name);
    return (HBITMAP)(ULONG_PTR)LoadImageA(NULL, path, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
}

/* caption lookup over the shared labels[] array (loaded from text.xml by main) */
static int label_lookup(const char *id, char *out, size_t n)
{
    const char *v;
    if (!g_ui_st || g_ui_st->n_labels <= 0) { out[0] = '\0'; return 0; }
    v = label_get(g_ui_st->labels, g_ui_st->n_labels, id);
    if (v && v[0]) {
        strncpy(out, v, n - 1);
        out[n - 1] = '\0';
        return 1;
    }
    out[0] = '\0';
    return 0;
}

/* ---- device command wrappers (protocol layer) ------------------------------ */

/* read the current DPI stage from the mouse (feature report id 0x5A as seen
 * in pro.dct profile blocks: byte pattern 5a .. e0 .. 92).                  */
static int dev_read_dpi_stage(AppState *st)
{
    unsigned char buf[16];
    if (hid_get_feature(&st->dev, 0x5A, buf, sizeof(buf)) == 0) {
        st->cfg.active_stage = (int)(buf[2] & 0x0F); /* stage nibble */
        return 0;
    }
    return -1;
}

/* apply a DPI stage: send the K7_1-style feature report with stage in b3     */
static int dev_set_dpi_stage(AppState *st, int stage)
{
    unsigned char rep[4];
    if (stage < 0 || stage >= st->cfg.n_dpi_stages) return -1;

    /* stock layout: K7_1 = 05 0C 00 00 ; byte3 carries the active stage      */
    rep[0] = 0x05;
    rep[1] = 0x0C;
    rep[2] = 0x00;
    rep[3] = (unsigned char)stage;

    if (hid_set_feature(&st->dev, 0x07, rep, sizeof(rep)) == 0) {
        st->cfg.active_stage = stage;
        return 0;
    }
    /* offline fallback: keep the setting locally + persist to Cfg.ini */
    st->cfg.active_stage = stage;
    return -1;
}

static int dev_set_rgb_mode(AppState *st, int mode)
{
    unsigned char rep[4] = {0x5A, (unsigned char)mode, 0x00, 0x00};
    if (hid_set_feature(&st->dev, 0x5A, rep, sizeof(rep)) == 0) {
        st->cfg.rgb_mode = mode;
        return 0;
    }
    st->cfg.rgb_mode = mode; /* local-only */
    return -1;
}

static int dev_apply_key_report(AppState *st, int key_idx)
{
    unsigned char rep[4];
    if (key_idx < 0 || key_idx >= st->cfg.n_keys) return -1;
    memcpy(rep, st->cfg.key_report[key_idx], 4);
    /* original sends these via SetFeature with report id = byte[0] */
    if (hid_set_feature(&st->dev, rep[0], rep, 4) == 0) return 0;
    return -1; /* offline: accepted locally */
}

/* ---- painting --------------------------------------------------------------- */

static void paint_header(HDC hdc, int w)
{
    char txt[CFG_LINE_MAX];
    RECT rc = {8, 6, w - 8, 34};
    label_lookup("tc_title", txt, sizeof(txt));
    if (!txt[0]) snprintf(txt, sizeof(txt), APP_TITLE);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, GetSysColor(COLOR_WINDOWTEXT));
    DrawTextA(hdc, txt, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

static void paint_dpi_panel(HDC hdc, int x, int y)
{
    AppState *st = g_ui_st;
    int i;
    char txt[CFG_LINE_MAX];

    label_lookup("tc_dpi", txt, sizeof(txt));
    if (!txt[0]) snprintf(txt, sizeof(txt), "DPI");
    SetBkMode(hdc, TRANSPARENT);
    TextOutA(hdc, x, y, txt, (int)strlen(txt));

    /* stage bar: 10 cells like dpi-bar.png */
    for (i = 0; i < st->cfg.n_dpi_stages && i < CFG_MAX_DPI_STAGES; i++) {
        RECT rc = {x + i * 26, y + 24, x + i * 26 + 22, y + 58};

        if (i == st->cfg.active_stage) {
            HBRUSH on_br = CreateSolidBrush(RGB(70, 130, 240));
            FillRect(hdc, &rc, on_br);
            DeleteObject(on_br);
        } else {
            HBRUSH off_br = CreateSolidBrush(RGB(60, 70, 90));
            FrameRect(hdc, &rc, off_br);
            DeleteObject(off_br);
        }

        snprintf(txt, sizeof(txt), "%d", st->cfg.dpi_ladder[i]);
        rc.left += 2; rc.right -= 2;
        DrawTextA(hdc, txt, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void paint_rgb_panel(HDC hdc, int x, int y)
{
    AppState *st = g_ui_st;
    int i;
    char txt[CFG_LINE_MAX];

    label_lookup("tc_light", txt, sizeof(txt));
    if (!txt[0]) snprintf(txt, sizeof(txt), "RGB");
    SetBkMode(hdc, TRANSPARENT);
    TextOutA(hdc, x, y, txt, (int)strlen(txt));

    /* colour palette swatches from [OPT] DC= */
    for (i = 0; i < st->cfg.n_rgb_colors && i < CFG_RGB_COLORS; i++) {
        RECT rc = {x + i * 30, y + 24, x + i * 30 + 26, y + 50};
        HBRUSH br = CreateSolidBrush(RGB(st->cfg.rgb_palette[i][0],
                                         st->cfg.rgb_palette[i][1],
                                         st->cfg.rgb_palette[i][2]));
        FillRect(hdc, &rc, br);
        DeleteObject(br);
    }

    /* mode row: 8 radio-like cells (DM= in [SENSOR_1]) */
    for (i = 0; i < 8; i++) {
        RECT rc = {x + i * 30, y + 58, x + i * 30 + 26, y + 84};
        HBRUSH br;
        if (i == st->cfg.rgb_mode) {
            br = CreateSolidBrush(RGB(70, 130, 240));
            FillRect(hdc, &rc, br);
        } else {
            br = CreateSolidBrush(RGB(60, 70, 90));
            FrameRect(hdc, &rc, br);
        }
        DeleteObject(br);
    }
}

static void paint_profiles(HDC hdc, int x, int y)
{
    AppState *st = g_ui_st;
    int i;
    char txt[CFG_LINE_MAX];

    label_lookup("tc_profile", txt, sizeof(txt));
    if (!txt[0]) snprintf(txt, sizeof(txt), "Profile");
    SetBkMode(hdc, TRANSPARENT);
    TextOutA(hdc, x, y, txt, (int)strlen(txt));

    for (i = 0; i < PROFILE_COUNT; i++) {
        RECT rc = {x + i * 96, y + 24, x + i * 96 + 88, y + 58};
        HBRUSH br;
        if ((i + 1) == st->cfg.active_stage) {           /* active profile marker */
            br = CreateSolidBrush(RGB(70, 130, 240));    /* highlighted when selected */
        } else {
            br = CreateSolidBrush(RGB(60, 70, 90));
        }
        FrameRect(hdc, &rc, br);
        DeleteObject(br);                                 /* no GDI leak per paint   */
        snprintf(txt, sizeof(txt), "%d", i + 1);
        DrawTextA(hdc, txt, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void OnPaint(HWND h)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);

    /* background: skins/main_nr.png if present else system colour */
    {
        HBITMAP bg = load_skin("main_nr.png");
        if (bg) {
            HDC mem = CreateCompatibleDC(hdc);
            SelectObject(mem, bg);
            BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
            DeleteDC(mem);
            DeleteObject(bg);
        } else {
            FillRect(hdc, &rc, (HBRUSH)(COLOR_3DFACE + 1));
        }
    }

    paint_header(hdc, rc.right);
    paint_dpi_panel(hdc, 16, 56);
    paint_rgb_panel(hdc, 16, 140);
    paint_profiles(hdc, 16, 250);

    /* status line: device + version (tc_version in text.xml) */
    {
        char txt[CFG_LINE_MAX];
        if (g_ui_st && g_ui_st->dev.found) {
            snprintf(txt, sizeof(txt), "Device online  VID=%04X PID=%04X",
                     g_ui_st->cfg.vid, g_ui_st->cfg.pid);
        } else {
            snprintf(txt, sizeof(txt), "Device offline - settings stored locally");
        }
        SetBkMode(hdc, TRANSPARENT);
        TextOutA(hdc, 16, rc.bottom - 20, txt, (int)strlen(txt));

        label_lookup("tc_version", txt, sizeof(txt));
        if (!txt[0]) snprintf(txt, sizeof(txt), "Driver version: %s", APP_VERSION);
        TextOutA(hdc, rc.right - 320, rc.bottom - 20, txt, (int)strlen(txt));
    }

    EndPaint(h, &ps);
}

/* ---- hit testing / clicks --------------------------------------------------- */
static int point_in_rect(int x, int y, const RECT *r)
{
    return (x >= r->left && x < r->right && y >= r->top && y < r->bottom);
}

static void OnClick(HWND h, int x, int y)
{
    AppState *st = g_ui_st;
    int i;

    /* DPI stage cells */
    for (i = 0; i < st->cfg.n_dpi_stages && i < CFG_MAX_DPI_STAGES; i++) {
        RECT rc = {16 + i * 26, 56 + 24, 16 + i * 26 + 22, 56 + 58};
        if (point_in_rect(x, y, &rc)) {
            dev_set_dpi_stage(st, i);
            cfg_save(&st->cfg, "assets\\Cfg.ini");   /* fixed copy path */
            InvalidateRect(h, NULL, FALSE);
            return;
        }
    }

    /* RGB mode cells */
    for (i = 0; i < 8; i++) {
        RECT rc = {16 + i * 30, 140 + 58, 16 + i * 30 + 26, 140 + 84};
        if (point_in_rect(x, y, &rc)) {
            dev_set_rgb_mode(st, i);
            cfg_save(&st->cfg, "assets\\Cfg.ini");   /* fixed copy path */
            InvalidateRect(h, NULL, FALSE);
            return;
        }
    }

    /* profile cells */
    for (i = 0; i < PROFILE_COUNT; i++) {
        RECT rc = {16 + i * 96, 250 + 24, 16 + i * 96 + 88, 250 + 58};
        if (point_in_rect(x, y, &rc)) {
            st->cfg.active_stage = i; /* profile index as active slot */
            cfg_save(&st->cfg, "assets\\Cfg.ini");
            InvalidateRect(h, NULL, FALSE);
            return;
        }
    }
}

/* ---- window proc ------------------------------------------------------------ */
static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        if (g_ui_st) g_ui_st->hwnd_main = h;
        return 0;
    case WM_PAINT:
        OnPaint(h);
        return 0;
    case WM_LBUTTONDOWN:
        OnClick(h, (int)LOWORD(lp), (int)HIWORD(lp));
        return 0;
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

/* ---- public ----------------------------------------------------------------- */
void ui_build_main(AppState *st)
{
    WNDCLASSEXA wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = GetModuleHandleA(NULL);
    wc.lpszClassName = "OemDrvCloneMain";
    RegisterClassExA(&wc);

    g_ui_st = st;                       /* shared singleton for this panel      */

    st->hwnd_main = CreateWindowExA(0, "OemDrvCloneMain", APP_TITLE,
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, 460, 380, NULL, NULL, wc.hInstance, NULL);

    if (g_font) DeleteObject(g_font);
    g_font = CreateFontA(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Tahoma");

    ShowWindow(st->hwnd_main, SW_SHOW);
}

void ui_refresh_all(HWND h) { InvalidateRect(h, NULL, FALSE); }

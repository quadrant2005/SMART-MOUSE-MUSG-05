/* ============================================================================
 * ui_macro.c -- Macro page: macro list, editor (events), loop modes
 *              (C89, MSVC 2010)
 *
 * Mirrors the stock "Macro" tab: a third panel window with a list of up to
 * MACRO_COUNT macros on the left and an event editor on the right. The clone
 * persists macros as plain text files <appdir>\macroN.mcr in %LOCALAPPDATA%\BY8801:
 *     NAME <text>
 *     REPEAT <n|inf|-1>
 *     EVT <kind> <code> <delay_ms>        (one line per event)
 * Replay uses a detached thread + SendInput (non-blocking, like the stock
 * "MacOperBtn=1" operator-button model). Loop modes: run once / N times /
 * infinite until ESC.
 * ==========================================================================*/

#include <windows.h>
#include "oemdrv.h"

#define MAC_W            720
#define MAC_H            400
#define LST_BASE_Y       46
#define LST_ROW_H        20
#define ED_BASE_Y        196
#define EVROW_H          18

static AppState *g_mac_st = NULL;
static int       g_sel_macro   = -1;     /* macro under edit                */
static int       g_capture_ev  = -1;     /* event slot waiting for input    */
static int       g_repeat_mode = 0;      /* 0=once 1=N times 2=infinite    */

/* ---- captions ------------------------------------------------------------- */
static const char *lbl(const char *tag, const char *fallback)
{
    if (g_mac_st && g_mac_st->n_labels > 0) {
        const char *v = label_get((const char **)g_mac_st->labels,
                                  g_mac_st->n_labels, tag);
        if (v && v[0]) return v;
    }
    return fallback;
}

/* ---- persistence: <appdir>\macroN.mcr ------------------------------------- */
static void macro_path(const AppState *st, int idx, char *out, int n)
{
    snprintf(out, (size_t)n, "%s\\macro%d.mcr", st->data_dir, idx + 1);
}

int macros_load(AppState *st)
{
    int i;
    for (i = 0; i < MACRO_COUNT; i++) {
        char path[MAX_PATH];
        FILE *f;
        memset(st->macros[i].name, 0, sizeof(st->macros[i].name));
        st->macros[i].repeat = 1;
        st->macros[i].n_events = 0;

        macro_path(st, i, path, sizeof(path));
        f = fopen(path, "r");
        if (!f) continue;

        {
            char line[256];
            while (fgets(line, sizeof(line), f)) {
                int kind = 0, code = 0, delay = 0;
                if (line[0] == '\r' || line[0] == '\n') continue;
                if (strncmp(line, "NAME ", 5) == 0) {
                    const char *p = line + 5;
                    while (*p == ' ') p++;
                    {
                        int len = (int)strlen(p);
                        while (len > 0 && (p[len-1] == '\r' || p[len-1] == '\n'))
                            len--;
                        if (len >= MACRO_NAME_LEN) len = MACRO_NAME_LEN - 1;
                        memcpy(st->macros[i].name, p, (size_t)len);
                    }
                } else if (strncmp(line, "REPEAT ", 7) == 0) {
                    const char *p = line + 7;
                    while (*p == ' ') p++;
                    if (p[0] == 'i') st->macros[i].repeat = -1;   /* infinite */
                    else st->macros[i].repeat = atoi(p);
                } else if (strncmp(line, "EVT ", 4) == 0 &&
                           sscanf(line + 4, "%d %d %d", &kind, &code, &delay) == 3) {
                    if (st->macros[i].n_events < MACRO_MAX_ITEMS) {
                        MacroEvent *e = &st->macros[i].ev[st->macros[i].n_events];
                        e->kind     = (short)kind;
                        e->code     = (WORD)code;
                        e->delay_ms = (short)(delay > 3000 ? 3000 : delay);
                        st->macros[i].n_events++;
                    }
                }
            }
        }
        fclose(f);
    }
    return 0;
}

int macros_save(const AppState *st)
{
    int i, j, rc = 0;
    for (i = 0; i < MACRO_COUNT; i++) {
        char path[MAX_PATH];
        FILE *f;
        macro_path(st, i, path, sizeof(path));
        f = fopen(path, "w");
        if (!f) continue;

        fprintf(f, "NAME %s\n", st->macros[i].name[0] ? st->macros[i].name : "-");
        fprintf(f, "REPEAT %d\n", st->macros[i].repeat);
        for (j = 0; j < st->macros[i].n_events; j++) {
            const MacroEvent *e = &st->macros[i].ev[j];
            fprintf(f, "EVT %d %u %d\n", e->kind, (unsigned)e->code, e->delay_ms);
        }
        fclose(f);
    }
    return rc;
}

/* ---- replay thread --------------------------------------------------------- */
typedef struct { AppState *st; int idx; } ThreadArgs;

static DWORD WINAPI macro_thread(LPVOID arg)
{
    ThreadArgs *ta = (ThreadArgs *)arg;
    MacroDef   *m  = &ta->st->macros[ta->idx];
    int         loop, j;

    if (m->repeat < 0) {
        /* infinite: run forever until ESC is pressed */
        for (;;) {
            for (j = 0; j < m->n_events; j++) {
                const MacroEvent *e = &m->ev[j];
                INPUT in;
                memset(&in, 0, sizeof(in));
                if (e->delay_ms > 0) Sleep(e->delay_ms);
                switch (e->kind) {
                case MKEV_KEY_DOWN:
                    in.type = INPUT_KEYBOARD; in.ki.wVk = e->code; break;
                case MKEV_KEY_UP:
                    in.type = INPUT_KEYBOARD; in.ki.wVk = e->code;
                    in.ki.dwFlags = KEYEVENTF_KEYUP; break;
                case MKEV_BTN_DOWN:
                    in.type = INPUT_MOUSE;
                    in.mi.dwFlags = (e->code == 0 ? MOUSEEVENTF_LEFTDOWN
                     : (e->code == 1 ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_MIDDLEDOWN)); break;
                case MKEV_BTN_UP:
                    in.type = INPUT_MOUSE;
                    in.mi.dwFlags = (e->code == 0 ? MOUSEEVENTF_LEFTUP
                     : (e->code == 1 ? MOUSEEVENTF_RIGHTUP : MOUSEEVENTF_MIDDLEUP)); break;
                default: continue;
                }
                SendInput(1, &in, sizeof(in));
            }
            {
                MSG msg;
                while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
                    TranslateMessage(&msg);
                    DispatchMessageA(&msg);
                    if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) return 0;
                }
            }
            Sleep(16);
        }
    } else {
        /* run N times (N = m->repeat, default 1) */
        int passes = (m->repeat > 0) ? m->repeat : 1;
        for (loop = 0; loop < passes; loop++) {
            for (j = 0; j < m->n_events; j++) {
                const MacroEvent *e = &m->ev[j];
                INPUT in;
                memset(&in, 0, sizeof(in));
                if (e->delay_ms > 0) Sleep(e->delay_ms);
                switch (e->kind) {
                case MKEV_KEY_DOWN:
                    in.type = INPUT_KEYBOARD; in.ki.wVk = e->code; break;
                case MKEV_KEY_UP:
                    in.type = INPUT_KEYBOARD; in.ki.wVk = e->code;
                    in.ki.dwFlags = KEYEVENTF_KEYUP; break;
                case MKEV_BTN_DOWN:
                    in.type = INPUT_MOUSE;
                    in.mi.dwFlags = (e->code == 0 ? MOUSEEVENTF_LEFTDOWN
                     : (e->code == 1 ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_MIDDLEDOWN)); break;
                case MKEV_BTN_UP:
                    in.type = INPUT_MOUSE;
                    in.mi.dwFlags = (e->code == 0 ? MOUSEEVENTF_LEFTUP
                     : (e->code == 1 ? MOUSEEVENTF_RIGHTUP : MOUSEEVENTF_MIDDLEUP)); break;
                default: continue;
                }
                SendInput(1, &in, sizeof(in));
            }
        }
    }
    return 0;
}

void macros_run(const AppState *st, int idx)
{
    if (idx < 0 || idx >= MACRO_COUNT) return;
    if (st->macros[idx].n_events == 0) return;
    {
        static ThreadArgs s_args;         /* one replay at a time             */
        HANDLE h;
        s_args.st  = (AppState *)st;
        s_args.idx = idx;
        h = CreateThread(NULL, 0, macro_thread, &s_args, 0, NULL);
        if (h) CloseHandle(h);            /* detached: thread owns its copy   */
    }
}

/* ---- painting ------------------------------------------------------------- */
static void paint_list(HDC hdc, int x, int y)
{
    AppState *st = g_mac_st;
    int i;
    SetBkMode(hdc, TRANSPARENT);
    TextOutA(hdc, x, y - 24, lbl("tc_macro", "Macros"), (int)strlen(lbl("tc_macro", "Macros")));

    for (i = 0; i < MACRO_COUNT; i++) {
        RECT rc = {x, y + i * LST_ROW_H, x + 196, y + (i + 1) * LST_ROW_H};
        char t[80];
        HBRUSH br;

        if (st->macros[i].n_events == 0 && st->macros[i].name[0] == '\0') continue;

        br = CreateSolidBrush(i == g_sel_macro ? RGB(70, 130, 240) : RGB(52, 58, 72));
        FillRect(hdc, &rc, br);
        DeleteObject(br);

        snprintf(t, sizeof(t), "%d. %s (%d ev)", i + 1,
                 st->macros[i].name[0] ? st->macros[i].name : "-",
                 st->macros[i].n_events);
        TextOutA(hdc, x + 4, y + 2 + i * LST_ROW_H, t, (int)strlen(t));

        if (i == g_sel_macro) {
            SetBkColor(hdc, RGB(70, 130, 240));
            TextOutA(hdc, x + 4, y + 2 + i * LST_ROW_H, t, (int)strlen(t));
        }
    }
}

static const char *ev_name(int kind)
{
    switch (kind) {
    case MKEV_KEY_DOWN:   return "Key down";
    case MKEV_KEY_UP:     return "Key up";
    case MKEV_BTN_DOWN:   return "Btn press";
    case MKEV_BTN_UP:     return "Btn release";
    default:              return "-";
    }
}

/* Shared geometry: single source of truth for editor button rects (paint == click). */
static void mac_btn_rect(int which, RECT *out)
{
    int base_y = ED_BASE_Y + MACRO_MAX_ITEMS * EVROW_H + 6;
    out->top    = base_y;
    out->bottom = base_y + 24;
    switch (which) {
    case 0: out->left = 224;       out->right = 326; break;   /* Run once */
    case 1: out->left = 224+108;   out->right = 224+108+102; break; /* N times */
    case 2: out->left = 224+216;   out->right = 224+216+102; break; /* Infinite */
    case 3: out->left = 554;       out->right = 624; break;   /* Run    */
    default:out->left = 632;       out->right = 702; break;   /* Clear  */
    }
}

static void paint_editor(HDC hdc, int x, int y)
{
    AppState *st = g_mac_st;
    char t[128];
    int i;

    SetBkMode(hdc, TRANSPARENT);
    if (g_sel_macro < 0 || g_sel_macro >= MACRO_COUNT) {
        TextOutA(hdc, x, y - 24, "Select a macro", (int)strlen("Select a macro"));
        return;
    }

    snprintf(t, sizeof(t), "%s: %d events   loop: %s", st->macros[g_sel_macro].name[0] ? st->macros[g_sel_macro].name : "-",
             st->macros[g_sel_macro].n_events,
             g_repeat_mode == 2 ? "infinite (ESC stops)" :
             (g_repeat_mode == 1 ? "N times" : "once"));
    TextOutA(hdc, x, y - 24, t, (int)strlen(t));

    for (i = 0; i < MACRO_MAX_ITEMS && i < st->macros[g_sel_macro].n_events + 1; i++) {
        RECT rc = {x, y + i * EVROW_H, x + MAC_W - 48, y + (i + 1) * EVROW_H};
        if (i < st->macros[g_sel_macro].n_events) {
            const MacroEvent *e = &st->macros[g_sel_macro].ev[i];
            snprintf(t, sizeof(t), "%2d %-10s %3u   +%4d ms", i + 1, ev_name(e->kind),
                     (unsigned)e->code, e->delay_ms);
        } else {
            if (g_capture_ev == i) snprintf(t, sizeof(t), "< press key or mouse button to capture >");
            else snprintf(t, sizeof(t), "+ add event");
        }
        TextOutA(hdc, x + 2, y + 1 + i * EVROW_H, t, (int)strlen(t));
    }

    /* loop-mode buttons */
    {
        const char modes[3][40] = { "Run once", "N times", "Infinite" };
        int m;
        for (m = 0; m < 3; m++) {
            RECT brc;
            HBRUSH br;
            mac_btn_rect(m, &brc);
            br = CreateSolidBrush(m == g_repeat_mode ? RGB(70, 130, 240) : RGB(52, 58, 72));
            FrameRect(hdc, &brc, br);
            DeleteObject(br);
            DrawTextA(hdc, modes[m], -1, &brc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }

        /* Run / Clear buttons */
        {
            RECT b1, b2;
            mac_btn_rect(3, &b1);
            mac_btn_rect(4, &b2);
            FrameRect(hdc, &b1, CreateSolidBrush(RGB(90, 160, 250)));
            DrawTextA(hdc, "Run", -1, &b1, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            FrameRect(hdc, &b2, CreateSolidBrush(RGB(180, 70, 70)));
            DrawTextA(hdc, "Clear", -1, &b2, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }
}

static void OnPaint(HWND h)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    FillRect(hdc, &rc, GetSysColorBrush(COLOR_3DFACE));
    paint_list(hdc, 12, LST_BASE_Y);
    paint_editor(hdc, 224, ED_BASE_Y - 8);
    EndPaint(h, &ps);
}

/* ---- clicks --------------------------------------------------------------- */
static void OnClick(HWND h, int x, int y)
{
    AppState *st = g_mac_st;
    int i, base_y = LST_BASE_Y;

    /* list selection (also "add new" on the first empty slot) */
    for (i = 0; i < MACRO_COUNT; i++) {
        RECT rc = {12, base_y + i * LST_ROW_H, 208, base_y + (i + 1) * LST_ROW_H};
        if (x >= rc.left && x < rc.right && y >= rc.top && y < rc.bottom) {
            g_sel_macro = i;
            InvalidateRect(h, NULL, FALSE);
            return;
        }
    }

    /* capture an event slot / "add" row */
    if (x > 216 && x < MAC_W - 40 && y >= ED_BASE_Y &&
        y <= ED_BASE_Y + MACRO_MAX_ITEMS * EVROW_H) {
        i = (y - ED_BASE_Y) / EVROW_H;
        if (g_sel_macro >= 0 && g_sel_macro < MACRO_COUNT && i < MACRO_MAX_ITEMS) {
            g_capture_ev = i;
            InvalidateRect(h, NULL, FALSE);
            return;
        }
    }

    /* loop-mode buttons */
    {
        int m;
        RECT b1, b2;
        for (m = 0; m < 3; m++) {
            RECT brc;
            mac_btn_rect(m, &brc);
            if (x >= brc.left && x < brc.right && y >= brc.top && y < brc.bottom) {
                g_repeat_mode = m;
                InvalidateRect(h, NULL, FALSE);
                return;
            }
        }

        mac_btn_rect(3, &b1);
        if (x >= b1.left && x < b1.right && y >= b1.top && y < b1.bottom) {
            macros_save(st);
            macros_run(st, g_sel_macro);
            return;
        }

        mac_btn_rect(4, &b2);
        if (x >= b2.left && x < b2.right && y >= b2.top && y < b2.bottom) {
            if (g_sel_macro >= 0 && g_sel_macro < MACRO_COUNT) {
                memset(&st->macros[g_sel_macro].ev, 0,
                       sizeof(st->macros[g_sel_macro].ev));
                st->macros[g_sel_macro].n_events = 0;
                macros_save(st);
            }
            InvalidateRect(h, NULL, FALSE);
            return;
        }
    }
}

static void OnKey(HWND h, int vk)
{
    AppState *st = g_mac_st;
    if (g_capture_ev < 0 || g_sel_macro < 0) return;
    if (vk == VK_ESCAPE && !GetKeyState(VK_SHIFT)) {
        /* ESC while capturing cancels capture unless replay is running */
        g_capture_ev = -1;
        InvalidateRect(h, NULL, FALSE);
        return;
    }

    st->macros[g_sel_macro].ev[g_capture_ev].kind = MKEV_KEY_DOWN;
    st->macros[g_sel_macro].ev[g_capture_ev].code = (WORD)vk;
    st->macros[g_sel_macro].ev[g_capture_ev].delay_ms = 30;
    if (g_capture_ev >= st->macros[g_sel_macro].n_events) {
        st->macros[g_sel_macro].n_events = g_capture_ev + 1;
    }
    macros_save(st);
    g_capture_ev = -1;
    InvalidateRect(h, NULL, FALSE);
}

static LRESULT CALLBACK MacWndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_PAINT:      OnPaint(h); return 0;
    case WM_LBUTTONDOWN: OnClick(h, (int)LOWORD(lp), (int)HIWORD(lp)); return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:   OnKey(h, (int)wp); return 0;
    case WM_CLOSE:      DestroyWindow(h); return 0;
    }
    return DefWindowProcA(h, msg, wp, lp);
}

/* ---- public ----------------------------------------------------------------- */
void ui_macro_build(AppState *st)
{
    WNDCLASSEX wc;
    int bx = CW_USEDEFAULT, by = CW_USEDEFAULT;

    memset(&wc, 0, sizeof(wc));
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = MacWndProc;
    wc.hInstance     = GetModuleHandleA(NULL);
    wc.lpszClassName = "OemDrvCloneMac";
    RegisterClassExA(&wc);

    g_mac_st      = st;
    g_sel_macro   = 0;
    g_capture_ev  = -1;
    g_repeat_mode = (st->cfg.mac_oper_btn) ? 2 : 0;

    macros_load(st);

    if (st->hwnd_adv) {
        RECT r;
        GetWindowRect(st->hwnd_adv, &r);
        bx = r.right + 12; by = r.top;
    } else if (st->hwnd_main) {
        RECT r;
        GetWindowRect(st->hwnd_main, &r);
        bx = r.right + 12; by = r.top;
    }

    st->hwnd_macro = CreateWindowExA(0, "OemDrvCloneMac",
        lbl("tc_mac_title", "Macro"), WS_POPUP | WS_CAPTION | WS_SYSMENU,
        bx, by, MAC_W, MAC_H, NULL, NULL, wc.hInstance, st);
    if (st->hwnd_macro) ShowWindow(st->hwnd_macro, SW_SHOW);
}

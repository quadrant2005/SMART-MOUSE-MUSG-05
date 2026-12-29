/* ============================================================================
 * main.c -- WinMain, app state singleton, init + message loop  (C89, MSVC 2010)
 *
 * Original OemDrv.exe behaviour mirrored here:
 *   - single instance via named mutex OEMDRV_BEIYING_MS_MUTEX (text.xml tc_mutex)
 *   - loads Cfg.ini ([OPT] identity + [SENSOR_1] reports) from the shipped copy
 *     SRC\assets\Cfg.ini
 *   - loads text.xml captions (UTF-16LE bare <tc_*> tags) for UI strings
 *   - opens the mouse through the HID layer (hiddev.c, same contract as
 *     Lowerdev.dll: FindHidDevice/Open/GetFeature/SetFeature/...)
 *   - restores the active profile id from %LOCALAPPDATA%\BY8801\curid.dct
 *     (prostore.c; pro.dct = 4 x 2380-byte blocks)
 *   - builds the three UI panels: main (ui_main.c), advanced (ui_adv.c),
 *     macro editor (ui_macro.c)
 * ==========================================================================*/

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include "oemdrv.h"

/* ---- shared application state ------------------------------------------- */
char g_data_dir[MAX_PATH];
static AppState  g_app;                 /* single instance for the whole app  */
static unsigned int g_curid = 0;        /* curid.dct active-profile id       */

AppState *app_state_get(void)
{
    return &g_app;
}

/* step log next to the exe: oemdrv_log.txt (helps when no window appears) */
void app_log(const char *fmt, ...)
{
    char  path[MAX_PATH * 2], buf[400];
    FILE *f;
    va_list ap;
    _snprintf(path, sizeof(path), "%s\\oemdrv_log.txt", g_app.base_dir);
    path[sizeof(path) - 1] = '\0';
    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    buf[sizeof(buf) - 1] = '\0';
    f = fopen(path, "a");
    if (f) { fprintf(f, "%lu  %s\n", (unsigned long)GetTickCount(), buf); fclose(f); }
}

/* find a shipped resource (skins\main_nr.png, Cfg.ini, text.xml, ...).
 * Resources live ONLY in the assets folder: looks for <dir>\assets\rel next to
 * the exe and up to four folders above it.  0 = found.                      */
int app_locate(const char *rel, char *out, int n)
{
    static const char *pre[1] = { "assets\\" };
    static const char *up[5]  = { "", "..\\", "..\\..\\", "..\\..\\..\\", "..\\..\\..\\..\\" };
    char t[MAX_PATH * 2];
    int  u, p;
    for (p = 0; p < 1; p++) {
        for (u = 0; u < 5; u++) {
            snprintf(t, sizeof(t), "%s\\%s%s%s", g_app.base_dir, up[u], pre[p], rel);
            t[sizeof(t) - 1] = '\0';
            if (GetFileAttributesA(t) != INVALID_FILE_ATTRIBUTES) {
                if (GetFullPathNameA(t, (DWORD)n, out, NULL) == 0) return -1;
                return 0;
            }
        }
    }
    return -1;
}

/* build "<base>\<rel>" into out (callers pass MAX_PATH-sized buffers)       */
static void make_path(char *out, int n, const char *base, const char *rel)
{
    snprintf(out, (size_t)n, "%s\\%s", base, rel);
}

/* ---- startup -------------------------------------------------------------- */
static int app_init(void)
{
    AppState  *st = &g_app;
    char       p[MAX_PATH];

    memset(st, 0, sizeof(*st));

    /* identity defaults from the stock Cfg.ini (overwritten by cfg_load)    */
    st->cfg.vid          = OEM_VID;
    st->cfg.pid          = OEM_PID;
    st->cfg.sensor       = OEM_SENSOR;
    snprintf(st->cfg.appdir, sizeof(st->cfg.appdir), "%s", DATA_DIR_NAME);
    st->cfg.active_stage = 0;

    GetModuleFileNameA(NULL, g_app.base_dir, MAX_PATH);
    {
        char *slash = strrchr(g_app.base_dir, '\\');
        if (slash) *slash = '\0';
    }

    /* [OPT] + [SENSOR_1] from the shipped copy of Cfg.ini                   */
    if (app_locate("Cfg.ini", p, sizeof(p)) != 0 || cfg_load(&st->cfg, p) != 0) {
        MessageBoxA(NULL, "Could not find or read Cfg.ini\n"
                          "(looked next to the exe, in assets\\ and in the parent folders).",
                    APP_TITLE, MB_OK | MB_ICONWARNING);
        return -1;
    }

    /* captions: text.xml "<tc_*>" bare tags -> st->labels[]                 */
    st->n_labels = 0;                                   /* fallback strings   */
    if (app_locate("text.xml", p, sizeof(p)) == 0) {
        int nl = xml_labels_load(st->labels, 300, p);   /* returns count / -1 */
        st->n_labels = (nl > 0) ? nl : 0;
    }

    /* runtime data directory: portable, <exe folder>\Data.  If that folder can't
     * be written (read-only location) fall back to %LOCALAPPDATA%\<Appdir>.
     * Files from an older %LOCALAPPDATA%\BY8801 are copied in once.          */
    {
        char old[MAX_PATH], tmp[MAX_PATH], probe[MAX_PATH + 16];
        HANDLE hp; static const char *mig[] = { "clone_profiles.ini", "clone_settings.ini", "pro.dct", "curid.dct" };
        static const char *mig_new[] = { "profiles.ini", "settings.ini", "pro.dct", "curid.dct" };
        int k;
        old[0] = '\0';
        GetEnvironmentVariableA("LOCALAPPDATA", tmp, MAX_PATH);
        if (!tmp[0]) { GetEnvironmentVariableA("USERPROFILE", tmp, MAX_PATH); strncat(tmp, "\\AppData\\Local", MAX_PATH - strlen(tmp) - 1); }
        make_path(old, sizeof(old), tmp, st->cfg.appdir);
        snprintf(g_app.data_dir, sizeof(g_app.data_dir), "%s\\Data", st->base_dir);
        CreateDirectoryA(g_app.data_dir, NULL);
        snprintf(probe, sizeof(probe), "%s\\.w", g_app.data_dir);
        hp = CreateFileA(probe, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
        if (hp == INVALID_HANDLE_VALUE) {
            app_log("Data folder %s not writable, using %s", g_app.data_dir, old);
            strncpy(g_app.data_dir, old, sizeof(g_app.data_dir) - 1);
            CreateDirectoryA(g_app.data_dir, NULL);
        } else {
            CloseHandle(hp);
        }
        /* the two ini files used to be called clone_profiles.ini / clone_settings.ini:
           rename them in place (never overwriting a file that already has the new name) */
        for (k = 0; k < 2; k++) {
            char s[MAX_PATH + 32], dd[MAX_PATH + 32];
            snprintf(s, sizeof(s), "%s\\%s", g_app.data_dir, mig[k]);
            snprintf(dd, sizeof(dd), "%s\\%s", g_app.data_dir, mig_new[k]);
            if (MoveFileA(s, dd)) app_log("renamed %s -> %s", mig[k], mig_new[k]);
        }
        if (hp != INVALID_HANDLE_VALUE) {      /* one-time copy from the old %LOCALAPPDATA% folder (never overwrites) */
            for (k = 0; k < 4; k++) {
                char s[MAX_PATH + 32], dd[MAX_PATH + 32];
                snprintf(s, sizeof(s), "%s\\%s", old, mig[k]);
                snprintf(dd, sizeof(dd), "%s\\%s", g_app.data_dir, mig_new[k]);
                if (CopyFileA(s, dd, TRUE)) app_log("migrated %s", mig_new[k]);
            }
        }
        strncpy(g_data_dir, g_app.data_dir, MAX_PATH - 1); g_data_dir[MAX_PATH - 1] = '\0';
        app_log("data dir = %s", g_app.data_dir);
    }

    /* UI: main panel first, then the two right-hand child panels            */
    app_log("app_init: base_dir=%s", st->base_dir);
    ui_build_main(st);
    app_log("app_init: ui built, hwnd=%p", (void *)st->hwnd_main);
    if (st->hwnd_main) PostMessage(st->hwnd_main, WM_APP + 2, 0, 0);   /* open the mouse once the window is up */
    return 0;
}

void app_open_device(void)
{
    AppState *st = &g_app;
    app_log("open_device: start");
    if (hid_open(&st->dev, &st->cfg) == 0) {
        unsigned short v = 0, d = 0;
        if (hid_get_product_id(&st->dev, &v, &d) == 0) {
            st->cfg.vid = v;          /* trust the hardware over Cfg.ini     */
            st->cfg.pid = d;
        }
        hid_get_string(&st->dev, 1, st->dev.product_string,
                       sizeof(st->dev.product_string));
    }
    /* offline: the window's status line shows why (st->dev.status) */

    /* runtime profile store: active id from curid.dct                       */
    if (curid_read(&g_curid) == 0) {
        g_app.cfg.active_stage = (int)(g_curid & 0x0F);
    }

    app_log("open_device: done found=%d status=%s", st->dev.found, st->dev.status);
}

/* ---- WinMain -------------------------------------------------------------- */
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmdLine, int nShow)
{
    HANDLE  h_mutex = NULL;
    int     rc      = 0;

    (void)hInst; (void)hPrev; (void)nShow;

    GetModuleFileNameA(NULL, g_app.base_dir, MAX_PATH);
    { char *sl = strrchr(g_app.base_dir, '\\'); if (sl) *sl = '\0'; }
    app_log("WinMain: start, dir=%s", g_app.base_dir);

    /* single instance: OEMDRV_BEIYING_MS_MUTEX (text.xml <tc_mutex>)        */
    h_mutex = CreateMutexA(NULL, FALSE, MUTEX_NAME);
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        /* already running (possibly hidden in the tray): bring that window forward */
        HWND other = FindWindowA("OemDrvSkinMain", NULL);
        if (other && !(cmdLine && strstr(cmdLine, "/tray"))) {
            AllowSetForegroundWindow(ASFW_ANY);
            PostMessageA(other, WM_APP + 11, 0, 0);          /* WM_SHOWME */
        } else if (!other) {
            MessageBoxA(NULL, "MUSG-05 Gaming Mouse is already running.",
                        APP_TITLE, MB_OK | MB_ICONINFORMATION);
        }
        return 0;
    }

    rc = app_init();
    app_log("WinMain: app_init rc=%d", rc);
    if (rc != 0) {
        CloseHandle(h_mutex);
        return 1;
    }

    /* message loop */
    for (;;) {
        MSG msg;
        if (GetMessageA(&msg, NULL, 0, 0) <= 0) break;   /* WM_QUIT / error */
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    hid_close(&app_state_get()->dev);
    CloseHandle(h_mutex);
    return 0;
}

/* ============================================================================
 * prostore.c -- runtime profile store (%LOCALAPPDATA%\BY8801)  (C89, MSVC10)
 *
 * Verified layout from the live system:
 *   %LOCALAPPDATA%\BY8801\pro.dct    = four PROFILE_BLOCK_SIZE(2380)-byte
 *                                      blocks (file size exactly 4*2380=9520).
 *                                      Block 0 holds the active profile's
 *                                      settings; blocks 1..3 are zero-padded.
 *   %LOCALAPPDATA%\BY8801\curid.dct  = LE u32 id of the active profile
 *                                      (live value: 0x00D69EC9).
 * ==========================================================================*/

#include <windows.h>
#include "oemdrv.h"
#include "protocol.h"

/* ---- local-appdata path helper --------------------------------------------- */
/* %LOCALAPPDATA% via env var (same source main.c uses); 1 on success          */
static int local_dir(char *out, size_t n)
{
    DWORD r = GetEnvironmentVariableA("LOCALAPPDATA", out, (DWORD)n);
    return (r > 0 && r < n) ? 1 : 0;
}

/* ---- path helpers ---------------------------------------------------------- */
extern char g_data_dir[MAX_PATH];     /* set in main.c: <exe folder>\Data (portable) */
static void data_path(const AppCfg *cfg, const char *file, char *out, size_t out_len)
{
    char local[MAX_PATH];
    (void)cfg;
    if (g_data_dir[0]) { snprintf(out, out_len, "%s\\%s", g_data_dir, file); return; }
    if (local_dir(local, sizeof(local))) snprintf(out, out_len, "%s\\%s\\%s", local, DATA_DIR_NAME, file);
    else snprintf(out, out_len, ".\\%s", file);
}

/* ---- pro.dct ---------------------------------------------------------------- */
int pro_load(AppState *st, unsigned char *blocks_out)
{
    char path[MAX_PATH + 16];
    HANDLE h;
    LARGE_INTEGER sz;
    DWORD got = 0;

    data_path(&st->cfg, DATA_PRO_FILE, path, sizeof(path));
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1; /* first run: no store yet      */

    GetFileSizeEx(h, &sz);
    if (sz.QuadPart != PROFILE_COUNT * PROFILE_BLOCK_SIZE) {
        CloseHandle(h);
        return -2; /* unexpected size -- keep the file untouched              */
    }
    ReadFile(h, blocks_out, (DWORD)(sz.QuadPart), &got, NULL);
    CloseHandle(h);
    return 0;
}

int pro_save(const AppState *st, const unsigned char *blocks)
{
    char path[MAX_PATH + 16];
    HANDLE h;
    DWORD wrote = 0;

    data_path(&st->cfg, DATA_PRO_FILE, path, sizeof(path));
    if (g_data_dir[0]) CreateDirectoryA(g_data_dir, NULL);

    h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    WriteFile(h, blocks, PROFILE_COUNT * PROFILE_BLOCK_SIZE, &wrote, NULL);
    CloseHandle(h);
    return 0;
}

/* ---- curid.dct --------------------------------------------------------------- */
int curid_read(unsigned int *id_out)
{
    char path[MAX_PATH + 32];
    HANDLE h;
    DWORD got = 0;

    data_path(NULL, DATA_CURID_FILE, path, sizeof(path));

    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    if (!ReadFile(h, id_out, sizeof(unsigned int), &got, NULL) || got != 4) {
        CloseHandle(h);
        return -1;
    }
    CloseHandle(h);
    return 0;
}

int curid_write(unsigned int id)
{
    char path[MAX_PATH + 32];
    HANDLE h;
    DWORD wrote = 0;

    data_path(NULL, DATA_CURID_FILE, path, sizeof(path));
    if (g_data_dir[0]) CreateDirectoryA(g_data_dir, NULL);

    h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    WriteFile(h, &id, sizeof(id), &wrote, NULL);
    CloseHandle(h);
    return (wrote == 4) ? 0 : -1;
}

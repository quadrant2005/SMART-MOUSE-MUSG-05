/* skin.c -- PNG skins via GDI+ flat API (loaded dynamically)   (C89, MSVC 2010) */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "skin.h"

typedef struct { UINT32 GdiplusVersion; void *DebugEventCallback;
                 BOOL SuppressBackgroundThread; BOOL SuppressExternalCodecs; } GpStartupInput;
typedef struct { INT X, Y, Width, Height; } GpRect;
typedef struct { UINT Width, Height; INT Stride; INT PixelFormat;
                 void *Scan0; UINT_PTR Reserved; } GpBitmapData;

typedef int  (WINAPI *PFN_Startup)(ULONG_PTR *, const GpStartupInput *, void *);
typedef void (WINAPI *PFN_Shutdown)(ULONG_PTR);
typedef int  (WINAPI *PFN_FromFile)(const WCHAR *, void **);
typedef int  (WINAPI *PFN_GetDim)(void *, UINT *);
typedef int  (WINAPI *PFN_Lock)(void *, const GpRect *, UINT, INT, GpBitmapData *);
typedef int  (WINAPI *PFN_Unlock)(void *, GpBitmapData *);
typedef int  (WINAPI *PFN_Dispose)(void *);

#define PF_32BPP_PARGB 0x000E200B
#define LOCK_READ      1

static HMODULE      g_gdip = NULL;
static ULONG_PTR    g_token = 0;
static char         g_dir[MAX_PATH];
static PFN_Startup  p_start;
static PFN_Shutdown p_stop;
static PFN_FromFile p_from;
static PFN_GetDim   p_w, p_h;
static PFN_Lock     p_lock;
static PFN_Unlock   p_unlock;
static PFN_Dispose  p_dispose;

int skin_dir_ok(const char *dir, const char *name)
{
    char p[MAX_PATH];
    _snprintf(p, sizeof(p), "%s\\%s", dir, name);
    p[sizeof(p) - 1] = '\0';
    return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES;
}

int skin_init(const char *dir)
{
    GpStartupInput in;
    g_gdip = LoadLibraryA("gdiplus.dll");
    if (!g_gdip) return -1;
    p_start   = (PFN_Startup) GetProcAddress(g_gdip, "GdiplusStartup");
    p_stop    = (PFN_Shutdown)GetProcAddress(g_gdip, "GdiplusShutdown");
    p_from    = (PFN_FromFile)GetProcAddress(g_gdip, "GdipCreateBitmapFromFile");
    p_w       = (PFN_GetDim)  GetProcAddress(g_gdip, "GdipGetImageWidth");
    p_h       = (PFN_GetDim)  GetProcAddress(g_gdip, "GdipGetImageHeight");
    p_lock    = (PFN_Lock)    GetProcAddress(g_gdip, "GdipBitmapLockBits");
    p_unlock  = (PFN_Unlock)  GetProcAddress(g_gdip, "GdipBitmapUnlockBits");
    p_dispose = (PFN_Dispose) GetProcAddress(g_gdip, "GdipDisposeImage");
    if (!p_start || !p_stop || !p_from || !p_w || !p_h || !p_lock || !p_unlock || !p_dispose)
        return -2;
    memset(&in, 0, sizeof(in));
    in.GdiplusVersion = 1;
    if (p_start(&g_token, &in, NULL) != 0) return -3;
    strncpy(g_dir, dir, sizeof(g_dir) - 1);
    g_dir[sizeof(g_dir) - 1] = '\0';
    return 0;
}

void skin_shutdown(void)
{
    if (g_token && p_stop) p_stop(g_token);
    g_token = 0;
    if (g_gdip) FreeLibrary(g_gdip);
    g_gdip = NULL;
}

int skin_load(Skin *s, const char *name)
{
    char     path[MAX_PATH];
    WCHAR    wpath[MAX_PATH];
    void    *bmp = NULL;
    UINT     w = 0, h = 0;
    GpRect   rc;
    GpBitmapData bd;
    BITMAPINFO bi;
    void    *bits = NULL;
    HBITMAP  hbm;
    UINT     y;

    s->hbm = NULL; s->w = 0; s->h = 0;
    if (!g_token) return -1;
    _snprintf(path, sizeof(path), "%s\\%s", g_dir, name);
    path[sizeof(path) - 1] = '\0';
    MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, MAX_PATH);
    if (p_from(wpath, &bmp) != 0 || !bmp) return -2;
    p_w(bmp, &w); p_h(bmp, &h);
    if (!w || !h) { p_dispose(bmp); return -3; }

    rc.X = 0; rc.Y = 0; rc.Width = (INT)w; rc.Height = (INT)h;
    memset(&bd, 0, sizeof(bd));
    if (p_lock(bmp, &rc, LOCK_READ, PF_32BPP_PARGB, &bd) != 0) { p_dispose(bmp); return -4; }

    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth       = (LONG)w;
    bi.bmiHeader.biHeight      = -(LONG)h;           /* top-down */
    bi.bmiHeader.biPlanes      = 1;
    bi.bmiHeader.biBitCount    = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    hbm = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (hbm && bits) {
        for (y = 0; y < h; y++)
            memcpy((unsigned char *)bits + (size_t)y * w * 4,
                   (unsigned char *)bd.Scan0 + (ptrdiff_t)y * bd.Stride, (size_t)w * 4);
    }
    p_unlock(bmp, &bd);
    p_dispose(bmp);
    if (!hbm) return -5;
    s->hbm = hbm; s->w = (int)w; s->h = (int)h;
    return 0;
}

void skin_free(Skin *s)
{
    if (s->hbm) DeleteObject(s->hbm);
    s->hbm = NULL; s->w = s->h = 0;
}

void skin_draw_part(HDC dc, const Skin *s, int x, int y, int sx, int sw)
{
    HDC mem;
    HGDIOBJ old;
    BLENDFUNCTION bf;
    if (!s->hbm) return;
    mem = CreateCompatibleDC(dc);
    old = SelectObject(mem, s->hbm);
    bf.BlendOp = AC_SRC_OVER; bf.BlendFlags = 0;
    bf.SourceConstantAlpha = 255; bf.AlphaFormat = AC_SRC_ALPHA;
    AlphaBlend(dc, x, y, sw, s->h, mem, sx, 0, sw, s->h, bf);
    SelectObject(mem, old);
    DeleteDC(mem);
}

void skin_draw(HDC dc, const Skin *s, int x, int y)
{
    skin_draw_part(dc, s, x, y, 0, s->w);
}

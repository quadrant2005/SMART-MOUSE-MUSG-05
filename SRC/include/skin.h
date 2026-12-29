/* skin.h -- PNG skin loader for the OemDrv clone (C89, MSVC 2010)
 * Loads the original app's PNG skins through GDI+ (gdiplus.dll, loaded
 * dynamically so no gdiplus.lib is needed) into 32-bit premultiplied DIBs
 * and draws them with AlphaBlend.                                          */
#ifndef SKIN_H
#define SKIN_H
#include <windows.h>

typedef struct {
    HBITMAP hbm;
    int     w, h;
} Skin;

int  skin_init(const char *dir);            /* 0 = ok; dir = folder with PNGs */
void skin_shutdown(void);
int  skin_load(Skin *s, const char *name);  /* 0 = ok, else s->hbm == NULL     */
void skin_free(Skin *s);
/* draw whole skin at (x,y) */
void skin_draw(HDC dc, const Skin *s, int x, int y);
/* draw columns [sx, sx+sw) of the skin at (x,y) (segmented buttons)          */
void skin_draw_part(HDC dc, const Skin *s, int x, int y, int sx, int sw);
/* does <dir>\<name> exist */
int  skin_dir_ok(const char *dir, const char *name);
#endif

/* ============================================================================
 * oemdrv.h -- master header for the OemDrv clone (MUSG-05 Gaming Mouse)
 *
 * Target:   MSVC 2010, x86, C89/C90 (declarations at block top, /* */ only).
 * Original: "OemDrv.exe" v1.0.9.4 by Beijing BEIYING (MUSG-05 Gaming Mouse).
 *           This clone re-implements its behaviour against the same hardware
 *           contract (Lowerdev.dll + Cfg.ini + text.xml + %LOCALAPPDATA%\BY8801)
 *           using COPIES of those assets shipped in SRC\deps and SRC\assets.
 * ==========================================================================*/

#ifndef OEMDRV_H
#define OEMDRV_H
int probe_ok(void){return 0;}

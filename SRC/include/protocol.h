/* ============================================================================
 * protocol.h -- MUSG-05 / SKC922 device protocol
 *
 * REVISED from a disassembly of the ORIGINAL OemDrv.exe 1.0.9.4 and
 * Lowerdev.dll (not guessed from Cfg.ini any more).  Items are tagged:
 *   [CONFIRMED] read directly from the original's machine code
 *   [INFERRED ] deduced from how the original uses the value; unverified
 *   [UNKNOWN  ] not decoded yet -- use hidprobe.exe to capture real data
 *
 * HOW THE ORIGINAL TALKS TO THE MOUSE
 * -----------------------------------
 * [CONFIRMED] The mouse is one USB device (VID 258A PID 0017) exposing
 * several HID collections.  Windows blocks read/write opens on the plain
 * mouse/keyboard collections, so the original never uses them.  Lowerdev.dll
 * enumerates EVERY HID interface, keeps the ones whose device path contains
 * "vid_258a&pid_0017", opens each (R/W, share R/W, overlapped), reads
 * HidP_GetCaps, and picks the VENDOR collection with
 *        UsagePage = 0xFF00, Usage = 0x0001
 * The app then tells the four vendor collections apart purely by report
 * size (callbacks at OemDrv.exe 0x4374f0/0x437500/0x437510/0x437520):
 *
 *     role      FeatureReportByteLength   InputReportByteLength
 *     KEYS      0x0480 (1152)             -
 *     CONFIG    0x009A (154)              -
 *     EVENTS    -                         5
 *     RATE      0x0009 (9)                -
 *
 * HidD_SetFeature / HidD_GetFeature MUST be called with a buffer of exactly
 * the collection's FeatureReportByteLength (report id in byte 0).  The old
 * clone used 17-byte buffers on whatever handle it found first, which can
 * never work.
 *
 * [CONFIRMED] SendCommand = HidD_SetFeature, retried 3x with 100 ms sleeps.
 *             GetCommand  = HidD_GetFeature, same retry.
 * ==========================================================================*/

#ifndef PROTOCOL_H
#define PROTOCOL_H

/* ---- USB/HID identity ----------------------------------------------------- */
#define PR_VID          0x258A
#define PR_PID          0x0017
#define PR_SENSOR_ID    0x7350

#define PR_USAGE_PAGE   0xFF00      /* vendor-defined collection                */
#define PR_USAGE        0x0001

/* ---- feature-report sizes (bytes, including the report-id byte) ---------- */
#define PR_FEAT_KEYS    0x0480
#define PR_FEAT_CONFIG  0x009A
#define PR_FEAT_RATE    0x0009
#define PR_IN_EVENTS    5
#define PR_FEAT_MAX     0x0480

/* ---- report ids ---------------------------------------------------------- */
#define PR_REPID_CONFIG 0x04    /* [CONFIRMED] 0x99-byte config blob (CONFIG)   */
#define PR_REPID_KEYS   0x06    /* [CONFIRMED] 0x47F-byte key/macro table (KEYS)*/
#define PR_REPID_RATE   0x08    /* [CONFIRMED] 8-byte rate record      (RATE)   */

/* ---- config blob (report 4), 0x99 data bytes, offsets EXCLUDE report id -- */
#define PR_CFG_LEN          0x99
#define PR_CFG_OFF_RATE     0x07    /* [CONFIRMED] high nibble = rate code     */
#define PR_CFG_OFF_SENSOR   0x47    /* [CONFIRMED] high nibble = sensor code   */
#define PR_CFG_OFF_PROFILE  0x46    /* low nibble [CONFIRMED] = number of enabled DPI stages;
                                       high nibble = current stage, 1..4 [CONFIRMED] */
#define PR_CFG_OFF_DPI      0x49    /* [CONFIRMED] 1 byte/stage (4 stages): index into DPISET,
                                       bit7 set = stage disabled              */
#define PR_CFG_OFF_RGB      0x63    /* [CONFIRMED] 0x63..0x6E: 4 stages x R,G,B (musgwatch 04:00-04:05) */
/* LED lighting block (captured from the original app with musgwatch):
 *   0x5C low nibble  [CONFIRMED] effect: 8 = steady, 2 = breathing, 4 = neon
 *   0x5C high nibble [CONFIRMED] 2 = blink off, 4 = blink on (other values unseen)
 *   0x5D             [CONFIRMED] blink frequency in Hz (1 seen)
 *   0x5E             [CONFIRMED] blink count (3 seen)
 *   0x5F high nibble [CONFIRMED] effect parameter:
 *        steady : brightness level 1..10 = 5%,15%..85%,100%
 *        breath : n = 1..5 -> breathing period 4..8 s (n + 3)
 *        neon   : n = 4..15 -> speed n/2 s (2.0 .. 7.5 s)
 *   0x5F low nibble  [OBSERVED] 2 for steady/breathing, 0 for neon (meaning unknown) */
#define PR_CFG_OFF_LEDMODE  0x5C
#define PR_CFG_OFF_BLINKHZ  0x5D
#define PR_CFG_OFF_BLINKN   0x5E
#define PR_CFG_OFF_LED      0x5F
#define PR_LED_STEADY       8
#define PR_LED_BREATH       2
#define PR_LED_NEON         4
#define PR_CFG_OFF_PSD      0x93    /* [CONFIRMED] 6 bytes "SKC922"            */
#define PR_PSD              "SKC922"
#define PR_PSD_LEN          6

/* sensor nibble -> sensor id (OemDrv.exe 0x42f580 jump table).  This mouse
 * reports nibble 0x0C == sensor 0x7350.                                     */
#define PR_SENSOR_NIBBLE_7350  0x0C

/* ---- polling rate -------------------------------------------------------- */
/* [CONFIRMED] Cfg.ini "DR=0x500" is the report rate written as BCD-looking
 * hex: 0x125/0x250/0x500/0x1000 = 125/250/500/1000 Hz, mapped to wire codes
 * 1/2/3/4.                                                                   */
#define PR_RATE_CODE_125    1
#define PR_RATE_CODE_250    2
#define PR_RATE_CODE_500    3
#define PR_RATE_CODE_1000   4

/* ---- rate report (id 8), 8 data bytes ------------------------------------
 * [INFERRED] D[0] = slot (1..3);  D[1..3] = rate code of slot 1..3.
 * The original reads the 8 bytes, sets D[0]=slot, replaces ONE of D[1..3],
 * and writes them back.  D[4..7] are preserved untouched.                    */
#define PR_RATE_DATA_LEN    8

/* ---- key table (report 6) ------------------------------------------------
 * [INFERRED] data[0] = profile index+1, then 3 sets x 10 keys x u32 (LE).
 * Key dword: low 12 bits = function code, bits 12..15 = macro slot.
 * The per-button K*_1 strings in Cfg.ini are the high-level form of these.
 * The 0x47F-byte report carries more than this (macro bodies) -- [UNKNOWN].  */
#define PR_KEY_SETS         3
#define PR_KEY_COUNT        10

/* ---- DPI ladder (Cfg.ini [SENSOR_1] DPISET, 10 stages) ------------------- */
/* [INFERRED] the wire code for a stage is its DPIHW entry (0..9 in stock
 * Cfg.ini), i.e. the index into DPISET.                                      */
#define PR_DPI_STAGE_COUNT  10
extern const int pr_dpi_ladder_default[PR_DPI_STAGE_COUNT];

#endif /* PROTOCOL_H */

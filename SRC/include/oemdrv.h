/* ============================================================================
 * oemdrv.h -- master header for the OemDrv clone (MUSG-05 Gaming Mouse)
 *
 * Target:   MSVC 2010, x86, C89/C90 (block-top declarations; C-style comments only).
 * Original: "OemDrv.exe" v1.0.9.4 by Beijing BEIYING (MUSG-05 Gaming Mouse).
 *           This clone re-implements its behaviour against the same hardware
 *           contract (Lowerdev.dll + Cfg.ini + text.xml + %LOCALAPPDATA%\BY8801)
 *           using COPIES of those assets shipped in SRC\deps and SRC\assets.
 * ==========================================================================*/

#ifndef OEMDRV_H
#define OEMDRV_H

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ---- MSVC 2010 / C89 portability ------------------------------------------ */
/* VS2010's CRT exposes only _snprintf (C99 plain "snprintf" is not declared).
 * Our sources use the portable name; map it onto the MSVC variant with a simple
 * object-like macro (works for any argument count).  Note: like all of MSVC's
 * secure CRT, this does NOT guarantee NUL-termination on truncation, so every
 * caller still sizes its buffer to fit.                                  */
#ifndef snprintf
#define snprintf   _snprintf
#endif

/* ---- version (matches the original PE version resource 1.0.9.4) ----------- */
#define APP_TITLE      "MUSG-05 Gaming Mouse"
#define APP_VERSION    "1.0.9.4"
#define CLONE_TAG      "(clone)"
#define MUTEX_NAME     "OEMDRV_BEIYING_MS_MUTEX"  /* text.xml <tc_mutex>       */

/* ---- HID match criteria (Cfg.ini [OPT]) ----------------------------------- */
#ifndef OEM_VID
#define OEM_VID        0x258A
#endif
#ifndef OEM_PID
#define OEM_PID        0x0017
#endif
#ifndef OEM_SENSOR
#define OEM_SENSOR     0x7350
#endif

/* ---- data layout ---------------------------------------------------------- */
/* %LOCALAPPDATA%\<Appdir>  (Cfg.ini [OPT] Appdir=BY8801)                     */
#define DATA_DIR_NAME      "BY8801"
#define DATA_PRO_FILE      "pro.dct"     /* 4 x 2380-byte profile blocks       */
#define DATA_CURID_FILE    "curid.dct"   /* active-profile id (LE u32)         */

#define PROFILE_COUNT      4
#define PROFILE_BLOCK_SIZE 2380          /* verified: file size == 9520 = 4*2380 */

/* ---- config limits -------------------------------------------------------- */
#define CFG_MAX_DPI_STAGES   10          /* [SENSOR_1] DPISET ladder           */
#define CFG_MAX_PROFILE_DPI  10          /* [SENSOR_1] DPI= per-profile list   */
#define CFG_MAX_KEYS         16          /* K*_1 entries                       */
#define CFG_KEY_REPORT_LEN   4           /* fields per key report              */
#define CFG_RGB_COLORS       8           /* DC palette: up to N rgb tuples     */
#define CFG_PSD_LEN          8           /* PSD product code (SKC922 + NULs)   */
#define CFG_LINE_MAX         512

/* ---- application state ---------------------------------------------------- */
typedef struct {
    int          vid;                    /* [OPT] VID                           */
    int          pid;                    /* [OPT] PID                           */
    int          sensor;                 /* [OPT] Sensor                        */
    char         appdir[64];             /* [OPT] Appdir (BY8801)               */

    /* UI theme, "r,g,b" strings kept as text then parsed to BGR DWORDs       */
    DWORD        txt_clr;                /* Txt_clr                             */
    DWORD        btn_txt_nr;             /* Btn_txt_clr_nr                      */
    DWORD        btn_txt_ov;             /* Btn_txt_clr_ov                      */
    DWORD        btn_txt_dn;             /* Btn_txt_clr_dn                      */
    DWORD        lstbox_bkg;             /* LstBox_bkg_clr                      */
    DWORD        lstbox_item;            /* LstBox_item_clr                     */
    DWORD        menu_txt_nr;            /* Menu_txt_clr_nr                     */

    int          dpi_ladder[CFG_MAX_DPI_STAGES];  /* DPISET=600..4000 (10)     */
    int          n_dpi_stages;
    int          profile_dpi[CFG_MAX_PROFILE_DPI];/* DPI=1000,1800,2400,4000   */
    int          n_profile_dpi;
    int          dpi_hw_map[CFG_MAX_DPI_STAGES];  /* DPIHW=0..9                */
    int          dpilk[CFG_MAX_DPI_STAGES];       /* DPILK=0..9                */
    unsigned char rgb_palette[CFG_RGB_COLORS][3]; /* DC=255,0,0,...            */
    int          n_rgb_colors;

    int          active_stage;           /* which ladder stage is current       */
    int          rgb_mode;               /* [SENSOR_1] DM                       */
    unsigned char brightness;            /* DEFLEVEL / 0..255                   */
    int          report_rate;            /* [SENSOR_1] DR (stock 0x500)         */

    int          mdnum;                  /* MDNUM=3                             */
    int          km;                     /* KM=14                               */
    int          keyh;                   /* KEYH=10                             */

    char         psd[CFG_PSD_LEN];       /* PSD product code bytes              */
    int          pop;                    /* [OPT] Pop                           */
    int          suwnd;                  /* [OPT] Suwnd                         */
    int          tray_icon;              /* [OPT] TrayIcon                      */

    /* macro engine settings ([OPT]) */
    int          macro_dir;              /* MacroDir=1                          */
    unsigned char macro_has_ms_key;      /* MacroHasMsKey=0x07                  */
    int          min_delay;              /* MinDelay=0                          */
    int          mac_oper_btn;           /* MacOperBtn=1                        */
    int          mac_protocol;           /* MacProtocol=1                       */

    /* per-key reports, K1_1 .. K16_1 from [SENSOR_1].
     * Field 3 of some entries holds a full DWORD (K6_1=0x08,0xA4,0x00F03202,
     * 0x06) so the report is stored as four LE u32 fields.                   */
    unsigned int key_report[CFG_MAX_KEYS][CFG_KEY_REPORT_LEN];
    int          n_keys;

    int          debug;                  /* [OPT] Debug                         */
} AppCfg;

typedef struct {
    HINSTANCE  h_lowerdev;               /* unused (builtin HID layer)          */
    void      *h_device;                 /* == h_cfg, kept for old callers      */
    int        found;                    /* 0=offline, 1=online + handshake OK  */
    unsigned short prod_vid;             /* from HidD_GetAttributes             */
    unsigned short prod_pid;
    char         product_string[128];    /* HidD_GetProductString               */

    HINSTANCE  h_initsetup;              /* InitSetup.dll (optional)            */

    /* the four vendor collections (UsagePage 0xFF00, Usage 1) -- see
     * protocol.h.  NULL = collection not present / not openable.              */
    void          *h_cfg;                /* feature len 0x9A  : report 4 blob   */
    void          *h_rate;               /* feature len 0x09  : report 8        */
    void          *h_keys;               /* feature len 0x480 : report 6        */
    void          *h_evt;                /* input len 5       : button events   */
    unsigned short len_cfg, len_rate, len_keys, len_evt;

    /* last config blob read from the mouse (report 4, 0x99 data bytes)        */
    unsigned char cfg_blob[0x99];
    int           cfg_valid;             /* 1 once cfg_blob was read OK         */
    int           sensor_nibble;         /* blob[0x47] >> 4                      */
    int           rate_code;             /* blob[0x07] >> 4 (1..4)               */

    char          status[160];           /* human-readable open/handshake result */
} DevState;

/* ---- macro engine (original: MacroDir / MacOperBtn / MinDelay in [OPT]) ---
 * A macro is a list of timed keystrokes plus an optional repeat count.
 * The stock driver stores these per-profile inside pro.dct blocks; the clone
 * keeps them in memory and persists them as <appdir>\macroN.mcr text files.
 * (Defined before AppState so that struct can hold an array by value.)     */
#define MACRO_MAX_ITEMS      32          /* events per macro                  */
#define MACRO_NAME_LEN       24
#define MACRO_COUNT          8           /* assignable to K6..K10 + extras    */

/* event kinds: the stock UI shows Mouse (Ms) / Keyboard keys in one list   */
enum {
    MKEV_NONE = 0,      /* empty slot                                        */
    MKEV_KEY_DOWN,      /* virtual-key down                                  */
    MKEV_KEY_UP,        /* virtual-key up                                    */
    MKEV_BTN_DOWN,      /* mouse button (1..7) press                         */
    MKEV_BTN_UP         /* mouse button release                              */
};

typedef struct {
    short  kind;          /* MKEV_*                                          */
    WORD   code;          /* VK for keys / button index for mouse events     */
    short  delay_ms;      /* delay BEFORE this event (>= MinDelay, stock 0)  */
} MacroEvent;

typedef struct MacroDef {
    char         name[MACRO_NAME_LEN];
    int          repeat;       /* 1..9999 = loop mode "times"; -1 = infinite */
    int          n_events;
    MacroEvent   ev[MACRO_MAX_ITEMS];
} MacroDef;

/* UI page (text.xml lists four pages: Main / Advanced / Macro / Support).
 * The clone drives the first three from one top window + two child panels.  */
#define UI_TAB_MAIN      0               /* DPI / RGB / profiles                */
#define UI_TAB_ADV       1               /* polling rate + key remap            */
#define UI_TAB_MACRO     2               /* macro list + editor                 */

typedef struct {
    AppCfg     cfg;
    DevState   dev;
    HWND       hwnd_main;                /* ui_build_main result                 */
    HWND       hwnd_adv;                 /* ui_adv_build result                  */
    HWND       hwnd_macro;               /* ui_macro_build result                */
    int        active_tab;               /* which page is shown (UI_TAB_*)      */
    char      *labels[300];             /* text.xml "<id>=<value>" pairs       */
    int        n_labels;
    char       base_dir[MAX_PATH];       /* directory of the executable         */
    char       data_dir[MAX_PATH];       /* %LOCALAPPDATA%\<appdir>            */
    MacroDef   macros[MACRO_COUNT];     /* macro engine (defined above)        */
} AppState;


/* ---- module APIs (implemented in app/*.c) --------------------------------- */

int  cfg_load(AppCfg *cfg, const char *ini_path);      /* cfgini.c   */
int  cfg_save(const AppCfg *cfg, const char *ini_path);
int  xml_labels_load(char **keys_out, int max_keys, const char *xml_path);
const char *label_get(const char *labels[], int n, const char *tag);

int  hid_open(DevState *dev, const AppCfg *cfg);        /* hiddev.c   */
void hid_close(DevState *dev);
/* Generic feature access, routed by report id to the right collection:
 *   4 -> CONFIG (read only here), 6 -> KEYS (read only here), 8 -> RATE.
 * buf[0] is the report id; len <= that collection's feature length.  Writes to
 * reports 4 and 6 are refused here on purpose (a short buffer would wipe the
 * whole blob) -- use hid_write_config() for report 4.                  */
int  hid_get_feature(const DevState *d, unsigned char rep_id,
                     unsigned char *buf, int len);
int  hid_set_feature(const DevState *d, unsigned char rep_id,
                     const unsigned char *buf, int len);
int  hid_output_report(DevState *dev, unsigned char *buf, int len);
int  hid_get_product_id(const DevState *d, unsigned short *vid_out,
                        unsigned short *pid_out);
int  hid_get_string(const DevState *d, unsigned short index, char *out, int out_len);

/* config blob (report 4): full read-modify-write */
int  hid_read_config(DevState *dev);                    /* fills cfg_blob   */
int  hid_write_keys(DevState *dev, const unsigned char *data, int len);
int  hid_write_config(DevState *dev);                   /* writes cfg_blob  */

/* polling rate (report 8, per slot 1..3).  hz = 125/250/500/1000          */
int  hid_get_rate_report(const DevState *dev, unsigned char out8[8]);
int  hid_set_rate(DevState *dev, int slot, int hz);
int  hid_set_led_level(DevState *dev, int level);       /* steady only: 1..10 -> 5%..100% */
int  hid_get_led_level(const DevState *dev);            /* steady brightness, -1 if not steady */
/* LED effect: effect = PR_LED_STEADY/BREATH/NEON; param per protocol.h;
 * blink = 0/1. hid_patch_led only edits dev->cfg_blob (call hid_write_config). */
int  hid_get_led(const DevState *dev, int *effect, int *param, int *blink);
int  hid_patch_led(DevState *dev, int effect, int param, int blink);
int  hid_rate_to_code(int hz);                          /* 0 if invalid     */
int  hid_code_to_rate(int code);                        /* 0 if invalid     */

/* legacy entry points from the guessed protocol -- now return -1 (nothing
 * is sent) until their real wire format is decoded.                         */
int  hid_set_key_report(DevState *dev, int key_idx, const unsigned int *fields);
int  hid_get_key_report(const DevState *dev, int key_idx, unsigned int *fields);
int  hid_set_dpi_stage(DevState *dev, int stage);
int  hid_set_rgb_mode(DevState *dev, int mode);

/* prostore.c -- %LOCALAPPDATA%\<appdir> runtime profile store               */
int  pro_load(AppState *st, unsigned char *blocks_out); /* 4 x 2380 bytes     */
int  pro_save(const AppState *st, const unsigned char *blocks);
int  curid_read(unsigned int *id_out);
int  curid_write(unsigned int id);

/* ui_macro.c -- macro definitions persisted as <appdir>\macroN.mcr         */
int  macros_load(AppState *st);
int  macros_save(const AppState *st);
void macros_run(const AppState *st, int idx);   /* non-blocking replay thread */

AppState *app_state_get(void);             /* main.c -- shared singleton      */
/* find a shipped resource: tries <exe>\, <exe>\assets\ and up to 4 parent
 * folders.  0 = found (full path in out).                                */
int  app_locate(const char *rel, char *out, int n);
void app_log(const char *fmt, ...);
void app_open_device(void);   /* opens the mouse; called once the window is up */
void ui_device_ready(void);   /* ui_skin.c: re-read draft after app_open_device */

void ui_build_main(AppState *st);          /* ui_main.c  */
void ui_refresh_all(HWND h);               /* ui_main.c  */
void ui_adv_build(AppState *st);           /* ui_adv.c   */
void ui_macro_build(AppState *st);         /* ui_macro.c */

/* shared helpers (cfgini.c) */
DWORD parse_rgb(const char *s);            /* "r,g,b" -> 0x00BBGGRR           */
int   parse_int_list(const char *s, int *out, int max);

/* control ids used across UI modules */
#define ID_DPI_STAGE_BASE   4100           /* +stage index (0..9)              */
#define ID_DPI_PLUS         4001
#define ID_DPI_MINUS        4002
#define ID_RGB_MODE_BASE    4200           /* +mode                            */
#define ID_PROFILE_BASE     4300           /* +profile index (0..3)            */
#define ID_ADV_DR           5001

#endif /* OEMDRV_H */

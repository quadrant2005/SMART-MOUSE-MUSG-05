# MUSG-05 Gaming Mouse — Developer / RE Notes
**MUSG-05 Gaming Mouse (Beijing "BEIYING" OEM mouse utility) — reverse-engineering status & clone project**

> **Status: IN PROGRESS.** This file is updated as the analysis progresses. Read the
> *Progress Log* at the bottom to see exactly what has been done and what comes next.
> Last updated: 2026-10-07 (session `20261007_005343_6e7cc3`).

---

## 1. What this is

A Windows mouse driver/utility for the **MUSG-05 Gaming Mouse** — an MFC-based
control panel (`OemDrv.exe`) plus a thin raw-HID device layer (`Lowerdev.dll`),
a first-run helper (`InitSetup.dll`) and a custom menu-control DLL (`MenuEx.dll`).

The vendor strings show the OEM as **Beijing Beiying ("BEIYING")** (mutex name,
version-resource company field). The HID protocol marker string in `Cfg.ini` is
`SKC922`.

### 1.1 File inventory (install folder)

| File | Size (bytes) | Role (verified) |
|---|---:|---|
| `OemDrv.exe` | 2,066,944 | Main control app (MFC-style UI host). PE32 i386. No exports; imports KERNEL32/USER32/GDI32/MSIMG32/COMDLG32/WINSPOOL/ADVAPI32/SHELL32/COMCTL32/SHLWAPI/oledlg/ole32/OLEAUT32/gdiplus/IMM32/WINMM |
| `Lowerdev.dll` | 57,344 | Low-level device layer. Imports **SETUPAPI.DLL + HID.DLL** (raw HID). Exports the 8 functions below |
| `InitSetup.dll` | 56,320 | One-shot init helper. Single export: `SetupInit`. Imports SHLWAPI/KERNEL32 only |
| `MenuEx.dll` | 242,176 | Custom themed menu control (GDI+). Exports `CreateMenuEx`, `DestroyMenuEx`, `DllPreTranslateMessage`, `SetGdiInit` |
| `Cfg.ini` | 1,149 | Main config: `[OPT]` (31 keys) + `[SENSOR_1]` (23 keys) — full dump in §5 |
| `text.xml` | 14,884 | UI strings table — **171 label pairs** (all visible text is here; app-localized via this file) |
| `appico.ico` | 107,860 | App icon |
| `skins/` | ~3.1 MB | Full PNG/BMP skin set (buttons, sliders, backgrounds, number tiles 1-14, menu bitmaps) + `mak.skn` (520 B skin definition). UI is fully skinnable |
| `backup settings archive/` | — | `Cfg.rar`, `CfgNew.rar`, `text.rar` — vendor backup of default config/text |
| `unins000.exe/.dat` | 1.7 MB | Inno Setup uninstaller (standard) |

**Total: 89 files, ~7.0 MB.** Everything listed above has been inventoried and cross-checked on disk.

### 1.2 Runtime data (NOT in the install folder)

The app writes its live state to **`%LOCALAPPDATA%\BY8801\`** (the name `BY8801` is itself
a config key: `[OPT] Appdir = BY8801`). Found on this machine:

| File | Size | Meaning (verified) |
|---|---:|---|
| `curid.dct` | 4 | Active-profile ID, little-endian u32 = `0x00D69EC9` (= 14075801). This value also appears at offset 6 of `pro.dct` — it's a *device/profile identity token*, not an incrementing index |
| `pro.dct` | 9,520 | **Binary profile store = 4 fixed blocks × 2,380 bytes.** Blocks start at offsets ~0x000/0x948/0x1290/0x1BCC (16-byte header each: 8-byte hash `77FBFC…`-style + the identity token above), then sparse parameter fields. Tail of file ends with ASCII `"Ps"` |
| macros | — | Not yet present on this machine (created on first macro record; see `[OPT] MacroDir = 1`) |

So: **4 profiles** are the fixed capacity. Each profile block is 2,380 bytes of mostly-zeroed
parameter space (DPI stage selection, RGB mode/color, polling rate, key-remap state, etc.).
This layout is what a clone's `pro.dct` reader/writer must reproduce.

---

## 2. Architecture (verified from binary analysis)

```
┌────────────────────────────────────────────────────────────────────┐
│ OemDrv.exe   — MFC-style control app                               │
│  • UI built in code (the 7 dialog resources are bare MFC shells;   │
│    the real screens are custom-drawn over skins/*.png)             │
│  • Loads Lowerdev.dll at RUNTIME by name ("Lowerdev.dll" string,  │
│    UTF-16, sits next to an error-text literal) — NOT a static     │
│    import. Same for InitSetup.dll (called via SetupInit).         │
│  • Uses MenuEx.dll statically? no — also loaded by name           │
│    ("CreateMenuEx"/"DestroyMenuEx" strings appear as UTF-16       │
│    GetProcAddress-style names in .rdata)                          │
└───────────────┬────────────────────────────────────────────────────┘
                │ LoadLibrary + GetProcAddress (runtime)
   ┌────────────┼─────────────────────┬──────────────────────────────┐
   ▼            ▼                     ▼                              ▼
Lowerdev.dll  InitSetup.dll        MenuEx.dll                    OemDrv UI code
(raw HID)     (one-shot init)      (themed menus, GDI+)          (profiles, DPI, RGB,
   │                                                        macros, key remap, skin engine)
   │
   ├─ SETUPAPI.DLL  → enumerate/find the device by VID/PID/Sensor
   └─ HID.DLL       → HidD_Get/prep Feature & Input reports

HID report protocol (reverse-engineered from [SENSOR_1] K*_1 entries):
  each key/button = a 4-byte FEATURE report written via SetFeature:
      byte0: action class  (0x01 = direct HID usage, 0x08 = macro/compound op)
      byte1: payload A     (e.g. 0x11..0x15 = usages for side keys; 0xA2/A4/AA = ops)
      byte2-3: payload B/C (macro index, loop count, or parameters)

  Examples from Cfg.ini [SENSOR_1]:
    K1_1 = 0x01,0x11,0x00,0x01   → button 1 → HID usage 0x11 (left click)
    K2_1 = 0x01,0x13,0x00,0x02   → button 2 → usage 0x13 (right click)
    K3_1 = 0x01,0x12,0x00,0x03   → back button → usage 0x12
    K4_1 = 0x01,0x14,0x00,0x05   → forward/DPI-up? → usage 0x14
    K5_1 = 0x01,0x15,0x00,0x04   → DPI-down/side key → usage 0x15
    K6_1 = 0x08,0xA4,0x00F03202,0x06  → macro op (class 0x08) w/ extended payload
    K7_1 = 0x08,0xAA,0x00,0x07   → macro op class
    K8_1 = 0x08,0xA2,0x09,0x08   → macro/loop op (byte2=0x09)
    K9_1/K10_1 = 0x08,0xA2,…     → additional side/macro keys

  Other [SENSOR_1] semantics:
    DPI      = "1000,1800,2400,4000"   ← the *active* stage values (current profile)
    DPISET   = "600…4000"              ← the 10-stage ladder the UI offers
    DPILK/DPIHW = 0..9                 ← per-stage lock/weight flags (DPI Lock feature)
    DC       = R,G,B,RGB tuples        ← RGB color-cycle palette ("DC" = color cycle)
    DM       = 4                       ← RGB mode index (breathing/static/cycle…)
    DEFLEVEL = 0                       ← default brightness level
    DR       = 0x500                   ← report-rate related value? (1280?) — TBC
    KEYH=10, KM=14                     ← 10 key buttons mapped; 14 total keys incl. wheel/side
    MDNUM=3                            ← macro device/channel count = 3

[OPT] semantics (Cfg.ini):
    VID=0x258A, PID=0x0017, Sensor=0x7350   ← HID match criteria for the mouse
    PSD = "SKC922"                           ← protocol/ID marker string
    Appdir="BY8801"                          ← %LOCALAPPDATA% data folder name
    MacProtocol=1, MacroDir=1, MacOperBtn=1  ← macro subsystem on/off flags
    SnipMenu="1,8,0,1,2,3,4,5,6,7"          ← menu item ordering for the "snipe/side-key" menu
    TrayIcon=3, Pop=1, Suwnd=1, Debug=1      ← tray/notification/debug flags
    AutoSw/MDSW/GoWithNoDev = 0              ← auto-switch / no-device-run switches
    *clr* keys (Btn_txt_clr_nr etc.)         ← full custom color scheme for the UI
```

### 2.1 Lowerdev.dll — the device API surface (the clone's core contract)

All 8 exports verified via PE export table (pefile):

| # | Export | RVA | Purpose (inferred from name + HID.DLL import set) |
|---|--------|-----|----------------------------------------------------|
| 1 | `FindHidDevice` | 0x1010 | Enumerate devices (SETUPAPI), match by VID/PID/Sensor, return handle/ID |
| 2 | `OpenHidDevice` | 0x1170 | Open the matched HID device (CreateFile on `\\?\HID\…`) |
| 3 | `GetFeature` | 0x14b0 | Read a FEATURE report (`HidD_GetPreparsedData` + `HidD_GetFeature`) — read current settings from mouse |
| 4 | `SetFeature` | 0x1490 | Write a FEATURE report (`HidD_SetFeature`) — the main "command" channel (DPI, RGB, key remap) |
| 5 | `GetInputReport` | 0x14f0 | Read INPUT reports — live events from mouse (button presses, wheel, DPI-cycle press) |
| 6 | `SetOutputReport` | 0x14d0 | Write OUTPUT report — LED/RGB fast channel or ack channel |
| 7 | `GetProductID` | 0x1530 | Return VID/PID of the opened device (for UI display) |
| 8 | `GetProductString` | 0x1510 | Return product string descriptor |

> **Note:** A naive hand-rolled parser earlier read all export RVAs as 0 — that was an offset
> bug in *my* first pass, not a property of the binary. The pefile dump above is authoritative.

### 2.2 OemDrv.exe resources & version discrepancy (recorded)

- PE version resource: **FileVersion = 1.0.9.4** (`VS_VERSION_INFO` string in .rsrc).
- `text.xml` label `tc_version`: **"Driver version: 1.0.8 MUSG-05 Gaming Mouse"**.
- → The displayed driver version lags the build by one minor patch (the exe was rebuilt to
  1.0.9.x without bumping the text.xml string). Both values are genuine; not a corruption.
- Resource directory base RVA `0x1cf000`, size `0x1460c`; RT_ leaves at offsets
  1@0x1BCC58, 2@0x1BCCE8, 3@0x1BCCF8, 5@0x1BD028, 6@0x1BD068 (dialogs), 12, 14, 16, 24.
- The **7 dialog templates are empty MFC shells** — the visible UI is custom-drawn code
  over the `skins/` PNGs, not resource-based. This matters for the clone: don't expect to
  lift dialogs from resources; they're built programmatically.

---

## 3. Feature list (what a clone must reproduce)

Derived from `text.xml` (171 labels) + `Cfg.ini` + skin set + runtime data:

- **DPI control** — up to 10 stages (`DPISET`), current profile values in `DPI`, stage
  lock/weight per stage (`DPILK`/`DPIHW`), "DPI +" / "DPI −" buttons, "DPI Loop" mode.
- **RGB lighting** — ON/OFF, color-cycle palette (`DC`), mode index (`DM`, ≥4 modes: static/breathing/cycle…), brightness level (`DEFLEVEL`).
- **Report rate (polling) switch** — `tc_reportsw` label + "Report rate" advanced page.
- **Key remapping** — 10 buttons (`K1_1…K10_1`) → HID usages or macro ops; key list UI with 14 total keys (`KM=14`).
- **Macro engine** — record/stop, loop modes (fixed count / until release / until any key),
  "insert event", import/export macros, folders ("macro folder"), `MDNUM=3` channels.
- **Profiles** — fixed capacity of 4 (`pro.dct` layout), rename, delete (default protected:
  *"Can't delete default profile"*), export/import profile.
- **Skinnable UI** — full PNG skin set + `.skn` definition; custom colors for every widget
  state (normal/over/down) via `[OPT] *clr*` keys.
- **Tray integration** — tray icon mode (`TrayIcon=3`), notifications (`Pop=1`, `Suwnd=1`).
- **"Support" page** + vendor web link placeholder (`tc_mainweb` empty in default text.xml).

---

## 4. Clone project plan (C89/C90, MSVC 2010) — target layout under `SRC\`

```
SRC\
├── MUSG05.sln               (VS2010 solution)
├── musg_core.vcproj         (core static lib: config + protocol)
├── lowerdev_clone.c/.h      (reimplementation of the 8-function HID API surface,
│                              Win32 + SETUPAPI + HID.DLL only — C89)
├── cfg_ini.c/.h             (Cfg.ini [OPT]/[SENSOR_1] reader/writer, C89)
├── text_xml.c/.h            (text.xml label table loader; clone uses same keys)
├── pro_dct.c/.h             (%LOCALAPPDATA%\BY8801\pro.dct 4×2380B profile store R/W)
├── protocol.h               (HID feature-report layout: K*_1 4-byte templates, opcodes)
├── app/                     (Win32 GUI clone — no MFC needed if we hand-roll; C89)
│   ├── main.c
│   ├── dpi_page.c
│   ├── rgb_page.c
│   ├── macro_page.c
│   └── keymap_page.c
└── README_SRC.md            (build instructions: VS2010 / cl /C89 flags)
```

**Build target:** MSVC 2010 (`cl`), strict C89 mode (`/TC`, avoid `//` comments in C files,
declarations at top of block). No MFC dependency needed for a functional clone — the original
uses MFC-style shells but our UI can be plain Win32 + GDI, which is simpler and closer to
"what I love to code in".

---

## 5. `Cfg.ini` full dump (verified on disk)

```ini
[OPT]                                    ; 31 keys — app-level settings
Appdir           = BY8801                ; %LOCALAPPDATA% data folder name
AutoSw           = 0                     ; auto-switch ? off
BtnTips          = 0
Btn_txt_clr_dn   = 0,255,255             ; button text color (down state) — cyan
Btn_txt_clr_nr   = 200,200,200           ; button text color (normal)
Btn_txt_clr_ov   = 255,255,255           ; button text color (over/hover)
Debug            = 1                     ; debug mode ON in default config
GoWithNoDev      = 0                     ; run without device connected? no
LstBox_bkg_clr   = 155,56,56             ; listbox background — dark red
LstBox_item_clr  = 137,10,14             ; listbox item color
LstBox_txt_clr_dn= 0,0,0
LstBox_txt_clr_nr= 200,200,200
MDSW             = 0                     ; ? switch off
MacOperBtn       = 1                     ; macro operation buttons enabled
MacProtocol      = 1                     ; macro protocol v1
MacroDir         = 1                     ; macros stored in subfolder (dir mode)
MacroHasMsKey    = 0x07                  ; mouse-key mask allowed inside macros
MatchStr         = 0
Menu_txt_clr_dn  = 0,0,0
Menu_txt_clr_nr  = 255,255,255
Menu_txt_clr_ov  = 0,0,0
MinDelay         = 0                     ; min macro delay (ms)
PID              = 0x0017                ; HID product ID of the mouse
PSD              = SKC922               ; protocol marker string ("SKC922")
Pop              = 1                     ; popup notifications ON
Sensor           = 0x7350                ; sensor/optical module ID (match criterion)
SnipMenu         = 1,8,0,1,2,3,4,5,6,7  ; side-key/snipe menu item order
Suwnd            = 1                     ; secondary window ON
TrayIcon         = 3                     ; tray icon style/behavior mode
Txt_clr          = 177,177,177           ; default text color (gray)
VID              = 0x258A                ; HID vendor ID of the mouse

[SENSOR_1]                               ; 23 keys — sensor/button config
DC               = 255,0,0, 0,0,255, 0,255,0, 255,0,255   ; RGB cycle palette (R,G,B ×4)
DEFLEVEL         = 0                     ; default brightness level
DM               = 4                     ; RGB mode index (1..N; 4 = ?)
DPI              = 1000,1800,2400,4000  ; ACTIVE dpi stage values for current profile
DPIH             = 100                   ; DPI step size (increment/decrement unit)
DPIHW            = 0,1,2,3,4,5,6,7,8,9  ; per-stage weight/high flags (10 stages)
DPILK            = 0,1,2,3,4,5,6,7,8,9  ; per-stage lock flags (DPI Lock feature)
DPISET           = 600,800,1000,1200,1800,2000,2400,2800,3400,4000   ; the 10-stage ladder
DR               = 0x500                 ; report-rate related (TBC — verify meaning)
K1_1             = 0x01,0x11,0x00,0x01   ; btn1 → HID usage 0x11 (left click)
K2_1             = 0x01,0x13,0x00,0x02   ; btn2 → usage 0x13 (right click)
K3_1             = 0x01,0x12,0x00,0x03   ; back → usage 0x12
K4_1             = 0x01,0x14,0x00,0x05   ; btn4/side → usage 0x14
K5_1             = 0x01,0x15,0x00,0x04   ; btn5/side → usage 0x15
K6_1             = 0x08,0xA4,0x00F03202,0x06  ; macro/compound op (class 0x08)
K7_1             = 0x08,0xAA,0x00,0x07   ; macro op class A
K8_1             = 0x08,0xA2,0x09,0x08   ; loop/conditional op (byte2=0x09)
K9_1             = 0x08,0xA2,0x00,0x09   ; macro op class B
K10_1            = 0x08,0xA2,0x00,0x0A   ; macro op class B (btn 10)
KEYH             = 10                    ; number of key buttons configured
KM               = 14                    ; total keys incl. wheel clicks & side keys
MDNUM            = 3                     ; macro channel/device count
sensor           = 0x7350                ; sensor ID (redundant with [OPT] Sensor)
```

---

## 6. `text.xml` label catalogue (171 pairs — key entries shown)

All UI text is externalized here; the app reads by key name. Full list captured in
analysis artifacts (`%TEMP%\mouse_analysis.json`, key `text_xml_pairs`). Representative:

| Key | Value (default) | Feature area |
|---|---|---|
| `tc_title` | MUSG-05 Gaming Mouse | window title |
| `tc_mutex` | OEMDRV_BEIYING_MS_MUTEX | single-instance mutex |
| `tc_version` | Driver version: 1.0.8 … | about/version line |
| `tc_page1..4` | Main / Advanced / Macro / Support | the 4 tabs |
| `tc_macro_start/stop/list/key_list/auto/loop…` | Start record, Stop record, Macro list, Key list, Automatic recording time delay, Insert event, Specified cycle times, Cycle until the key released, Cycle until any key pressed | macro engine UI |
| `tc_dpi/dpiadd/dpisub/dpiloop` | DPI / DPI + / DPI − / DPI Loop | DPI page |
| `tc_rgb` | RGB ON/OFF | lighting page |
| `tc_snipe` | DPI Lock | advanced (DPI lock) |
| `tc_reportsw` / `tc_adv_str6` | Polling rate switch / Report rate | advanced (polling) |
| `tc_profile` + msgs 8/22/32/33/35 | Profile, Can't delete default profile, Export/Import Profile | profiles |
| `tc_msg28` | You can not disable all DPI stage | validation rule |

---

## 7. Open questions / next research items (TODO)

1. **`DR = 0x500`** — confirm whether this is the report-rate value or a flag mask.
   Cross-check against any "Report rate" UI label behavior.
2. **HID report descriptor** — ideally capture from the live mouse (`hidparse.dll` /
   `GetRawInputDescriptor`) to pin exact FEATURE/OUTPUT report layouts and byte semantics.
3. **`pro.dct` field map** — offset-by-offset decode of one 2,380-byte profile block
   (which offsets hold DPI selection, RGB mode/color, polling rate, key-remap state).
4. **Macro file format** — record a macro on the real app and diff `%LOCALAPPDATA%\BY8801\`
   to learn the on-disk macro encoding before writing `macro_page.c`.
5. **InitSetup.dll `SetupInit`** — disassemble (small, 9 KB .text) to see exactly what it
   does at first run (register device? copy defaults? write registry?).
6. **MenuEx.dll internals** — low priority for the clone; our UI can skip custom menus.

---

## 8. Progress Log

| Date | Step | Status |
|------|------|--------|
| 2026-10-07 | Full inventory of install folder (89 files) + runtime data dir | ✅ done |
| 2026-10-07 | PE parse: sections, imports, exports for all 4 binaries (pefile-authoritative) | ✅ done |
| 2026-10-07 | Lowerdev.dll API surface decoded (8 exports + HID.DLL/SETUPAPI import set) | ✅ done |
| 2026-10-07 | `Cfg.ini` full dump ([OPT] 31 keys, [SENSOR_1] 23 keys) with semantics | ✅ done |
| 2026-10-07 | `text.xml` catalogue — 171 label pairs extracted & indexed by feature | ✅ done |
| 2026-10-07 | Runtime data layout: `curid.dct` (4B id) + `pro.dct` (4×2380B profile blocks) | ✅ done |
| 2026-10-07 | HID protocol template from K*_1 entries (4-byte feature-report per button) | ✅ done |
| 2026-10-07 | Version mismatch documented (res 1.0.9.4 vs text.xml "1.0.8") — explained, not a bug | ✅ done |
| 2026-10-07 | **This README written** with all verified findings + clone plan | ✅ done |
| next | HID report descriptor capture from live mouse (pin exact byte layouts) | ⏳ pending |
| next | `pro.dct` per-offset field map | ⏳ pending |
| next | Macro on-disk format (record one, diff) | ⏳ pending |
| next | Disassemble `InitSetup.dll::SetupInit` + `Lowerdev.dll` bodies for exact call sequences | ⏳ pending |
| next | **Author `SRC\` C89/C90 clone** (solution + core lib + GUI pages per §4 layout) | ⏳ pending |

---

*Generated by Hermes Agent. All binary offsets/sizes verified against files on disk as of the
last update; see session ID above for raw extraction artifacts.*


---

## 9. Disassembly findings (2026-12-29) -- why the clone never talked to the mouse

Source of truth: disassembly of the original `Lowerdev.dll` and `OemDrv.exe` 1.0.9.4.
Full wire details and confidence tags ([CONFIRMED]/[INFERRED]/[UNKNOWN]) are in
`SRC\include\protocol.h`. Summary:

**Root causes of the earlier failures**
1. The clone opened the *first* HID interface matching VID/PID. That is the plain
   mouse/keyboard collection, which Windows won't open for R/W. The original opens
   every matching interface and keeps only the vendor ones (UsagePage `0xFF00`, Usage 1).
2. The mouse has four vendor collections, told apart only by report size:
   CONFIG feature len `0x9A`, RATE `0x09`, KEYS `0x480`, EVENTS input len `5`.
   `HidD_SetFeature/GetFeature` need a buffer of exactly that length. The clone used 17 bytes.
3. The report ids in the old code (`0x5A`, `0x07`, `0x02`, `0x03`) were invented. Real ids:
   **4** config blob (0x99 data bytes), **6** key/macro table (0x47F), **8** rate record (8).
4. The old ui_adv poll-rate path would have written a mostly-zero report 4 (wiping the config).
   Now refused; `hid_set_feature` rejects ids 4 and 6.

**Handshake** (original `FindDev`): GetFeature report 4; bytes at data offset 0x93 must be
`SKC922`; high nibble of data[0x47] = sensor (0xC = 0x7350).

**Answers to section 7 TODOs**: `DR=0x500` is the polling rate in "BCD-style hex"
(0x125/0x250/0x500/0x1000 = 125/250/500/1000 Hz), wire code 1..4, stored in the high nibble of
config blob byte 7. Config blob DPI codes = index into `DPISET` (`DPIHW`), per-stage RGB = 3 bytes.

**Not yet decoded / not hardware-verified**: exact DPI, RGB, profile and key field offsets
(only inferred), report 6 macro bodies, input event format, report 8 D[4..7].
`hid_set_dpi_stage/rgb_mode/key_report` deliberately return -1 until verified.

**Next step**: run `hidprobe.exe` with the mouse plugged in and keep `hidprobe_out.txt`.
It is read-only (GetFeature only). Compare dumps while changing a setting in the ORIGINAL app
to map each field.

Rebuilt files: `hiddev.c`, `oemdrv.h`, `protocol.h`, `main.c`, `ui_adv.c`, `hidprobe.c`
(originals saved in `SRC\_backup_before_rewrite\`). Compile-checked with MinGW only, not MSVC 2010.

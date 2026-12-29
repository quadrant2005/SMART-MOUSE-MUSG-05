# MUSG-05 Settings (OemDrv clone)

A native Windows settings app for the **Gembird MUSG-05 Gaming Mouse** (USB VID `0x258A`, PID `0x0017`, protocol marker `SKC922`). It is a from-scratch replacement for the discontinued original utility (`OemDrv.exe`, "MUSG-05 Gaming Mouse"). It looks like the original, uses the original skins, and talks to the mouse directly over its vendor HID reports.

- Language: C89, plain Win32 and GDI. PNG skins are loaded through GDI+.
- Toolchain: MSVC 2010 with the Windows 10 SDK 17763 headers. It also cross-builds with MinGW.
- No MFC, no vendor DLLs and no installer. The folder runs as it is.
- Last updated: 2026-12-29.

> **Status:** daily-driver quality. Everything marked "verified" below was tested on a real mouse. Anything not yet tested on hardware is listed in [section 4](#4-what-is-and-isnt-verified).

The README has two halves:

1. **User guide** (sections 1-6): what it does and how to use it.
2. **Developer notes** (sections 7-16): how it works, the HID protocol, the macro format, the file formats, and how to build it.

---

# Part 1: User guide

## 1. Features

| Area | What you can do |
|---|---|
| **Button assignment** (7 buttons) | Left / Right / Middle button, Forward, Back, DPI + / DPI - / DPI Loop, DPI Lock (600-2800), Three click, RGB ON/OFF, Multimedia (Media Player, Play/Pause, Next, Previous, Stop, Mute, Volume up/down, Email, Calculator, Explorer, Home page), Fire key, Key combination, **Macro**, **Run program**, Disable |
| **Macros** | Record, edit and store macros in the app, then write them to the mouse so they run with the app closed. See [section 3](#3-macros) |
| **Run program** | Any button can start any program (`.exe`, `.bat`, `.cmd`, `.lnk`). The app must be running |
| **Fire key** | Rapid-fire a key or mouse button with chosen speed and repeat count |
| **Key combination** | Modifiers plus up to two keys on one button |
| **Polling rate** | 125 / 250 / 500 / 1000 Hz |
| **DPI stages** | 4 stages, each picked from the 10-step ladder (600 to 4000 DPI), each can be switched on or off. You can't disable all four |
| **RGB lighting** | Steady (brightness 5-100%), Breathe (4-8 s), or Blink with Respiration / Steady / Neon effects, frequency and times. A colour for each of the 4 DPI stages |
| **Windows mouse settings** | Pointer speed, "Improve pointer precision", scroll lines or one page, double-click speed. These are applied to Windows, not stored in the mouse |
| **Profiles** | 7 profile buttons. Each is a local preset of rate, DPI stages, colours, LED mode and the Windows settings. Right-click a profile button to rename it |
| **Live button circles** | Each button has a status circle that lights while the button is physically pressed. Handy for spotting a dead switch |
| **On-screen DPI pop-up** | Shows the current stage and DPI when you change it |
| **System tray** | Tray icon with the tooltip "MUSG-05 Gaming Mouse". Double-click it (or right-click > Configuration) to open the window; right-click > About shows version, build date and compatibility; right-click > Exit quits. The window's close button hides it to the tray, so Run program buttons and the live button circles keep working |
| **Support page** | Buttons for the project's GitHub page, a Support box (project links; more details to come) and the About box, plus the app name, version and build above them |
| **Version display** | The version number sits beside the top-left screw on every page |
| **Start with Windows** | Tick "Start with Windows (in the tray)" on the Main page. The program then starts hidden in the tray at log-on |
| **Window** | Always on top (over the taskbar), full screen (F11, the maximise button or a double-click on the title), drag to move |
| **Portable** | All settings live in a `Data\` folder next to the program |

## 2. Getting started

1. Put the exe where you like, with the `assets\` folder (skins, `Cfg.ini`, `text.xml`, icon) next to it or up to four folders above it. The app only looks inside `assets\`.
2. **Close the original MUSG-05 app.** Only one program should talk to the mouse at a time.
3. Run `OemDRV_new.exe`. The title area shows whether the mouse was found. If it says "Mouse offline", check the cable, then restart the app.
4. The close button (X) hides the program to the system tray, next to the clock. Double-click the tray icon to bring it back, or right-click it and choose **Exit** to close the program for good.
5. Change settings. **Nothing is sent to the mouse until you press Apply.** Cancel reloads the mouse's current settings. Restore loads defaults (still not sent until you press Apply).
6. Apply writes the config and button table, reads them back and compares them. The message at the bottom says "saved ... and verified" when the mouse really holds your settings.

### Pages

- **Main:** the seven buttons on the left (click a button to open its menu), and report rate, pointer speed, scroll speed and double-click speed on the right.
- **Advanced:** DPI stages (enable box, colour swatch, slider) and the LED section.
- **Macro:** the macro editor.
- **Support:** GitHub, Support and About buttons.

### Run program

Choose "Run program" on a button and pick a file. The mouse button is set to send a spare key (F13 for button 1, F14 for button 2, and so on). The clone registers that as a global hot key and launches your program. Limits:

- the app has to stay running;
- F13 to F19 must not be used by another program.

### Profiles

Profiles are saved when you press Apply, into `Data\profiles.ini`. Clicking a profile button loads its settings into the window; press Apply to send them to the mouse. Profiles do **not** store the button assignments or macros: those live in the mouse itself.

## 3. Macros

The mouse stores macros itself, so they work with the app closed. The app keeps its own editable copy in `Data\macros.ini`.

### Creating a macro

1. Open the **Macro** tab and click **New macro**. Give it a name (up to 20 characters).
2. Add events in either of two ways:
   - **Start record**: a small window opens, you press the keys, then click **Stop**. If "Automatic recording time delay" is ticked, the pauses between your key presses are recorded as delays. If it is not ticked, every step gets the minimum 10 ms delay.
   - **Insert event**: Key down, Key up, Delay, or Left / Right / Middle button. A mouse-button insert adds a press, a 50 ms delay and a release. New events go after the selected event, or at the end if none is selected.
3. Edit: double-click an event or press **Modify** (delays take a millisecond value, key events ask you to press a new key). **Delete** removes the selected event.
4. Choose how it repeats:
   - **Specified cycle times**: runs N times (click the number box to type 1-255);
   - **Cycle until the key released**: repeats while you hold the button;
   - **Cycle until any key pressed**: repeats until you press any key.
5. Watch the **Size in mouse** line. One macro can take at most 127 bytes, which is about 60 key events (each long delay costs a little extra). If a macro is too long, Apply refuses with a clear message.

Mouse wheel scrolls the lists. Double-clicking a macro name renames it.

### Putting a macro on a button

On the **Main** tab click a button, choose **Macro**, pick it from the list, then press **Apply**. The button label becomes `Macro - <name>`.

- The mouse holds **8 macros** in total. The clone gives each assigned macro a free slot when you press Apply.
- **At least one button must stay "Left button"** while macros are assigned. The original app enforces the same rule, so you can't lock yourself out.
- If you edit a macro that is already on a button, the app tells you to press Apply again to update the mouse.
- Macros made in the **original** app that are already on the mouse show as `Macro (slot N)`. The clone keeps them intact when you apply, but it can't edit them.
- You can't delete a macro that is still assigned to a button.

### Tips

- Applying can take 30-40 seconds. Don't change anything until it finishes.
- Mouse buttons clicked inside a macro are replayed by the mouse itself.

## 4. What is and isn't verified

**Tested on real hardware by the owner:**
- Settings read, report rate, DPI stages, LED modes and colours, with read-back verification.
- Button assignment: mouse buttons, Back/Forward, DPI, Disable, multimedia/Calculator, Run program, and the status circles.
- Profiles 1-5 and the rename.
- **Macros:** recording, writing and running on the mouse (two macros, on buttons 4 and 5).

**Implemented, not yet tested on hardware:**
- **Fire key** and **Key combination** buttons.
- Profile 6 and 7 buttons and their rename.
- Macro modes "until key released" and "until any key pressed" written by the clone.
- A macro **count above 9**. The slot byte is written as a plain number, but only counts 1 and 9 were seen in the original's writes.
- Delays between 1.27 s and 1.3 s. The long-delay form is confirmed from 1.3 s upward, and the exact cut-over is assumed to be 1.27 s.
- Mouse-button events inside a macro written by the clone. The original app writes the same bytes, but the clone's version has not run on the mouse.

**Known hardware observation:** button 3 (the wheel click) on the owner's mouse is suspected of being a worn switch. `musgtest.exe` is the planned check.

## 5. Where things are saved

| File (in `Data\` next to the exe) | Contents |
|---|---|
| `profiles.ini` | The 7 profile presets and their labels |
| `settings.ini` | Window options (always on top, one-time tray hint shown) |
| `macros.ini` | Your macros, and which macro is on which button |
| `runprogram.ini` | The program path for each "Run program" button |
| `keytable_before_apply.bin` | Safety copy of the mouse's key table taken just before every key write |
| `pro.dct`, `curid.dct` | Old profile files from earlier versions, now unused |

The app also writes `oemdrv_log.txt` next to the exe. If the `Data\` folder can't be written, the app falls back to `%LOCALAPPDATA%\BY8801\`.

To go back to factory behaviour, delete the `Data\` folder. To reset the mouse itself, set the buttons back to their defaults and press Apply. The standard layout is: 1 Left, 2 Right, 3 Middle, 4 Back, 5 Forward, 6 and 7 as you like.

## 6. Troubleshooting

| Symptom | Fix |
|---|---|
| "Mouse offline" | Close the original MUSG-05 app, unplug and replug the mouse, restart the clone |
| "Writing the key table FAILED" or "read-back differs" | The mouse was busy, or you moved it during the write. Keep it still and press Apply again |
| A macro doesn't run | Check that the button label says `Macro - ...`. Make sure you pressed Apply and waited for the "verified" message |
| "At least one button must stay a Left button" | Set one button back to Left button |
| "No free macro slot" | The mouse holds 8 macros. Free a button that uses a macro |
| Run-program button does nothing | The clone must be running, and nothing else may own F13-F19 |

---

# Part 2: Developer notes

## 7. Project layout

```
SMART MOUSE MUSG-05\
  README.md
  MUSG-05_manual.pdf         vendor user manual (reference)
  images\                    photos of the mouse
  SRC\
    app\
      main.c         start-up, paths, Data folder, resource lookup, message loop
      cfgini.c       Cfg.ini + text.xml loaders
      hiddev.c       HID layer (enumerate, open, get/set feature reports)
      prostore.c     legacy pro.dct reader (not used by the UI)
      skin.c         GDI+ PNG loader and blit helpers
      ui_skin.c      the whole UI: painting, input, buttons menu, macros, profiles
    include\
      oemdrv.h       shared structs and function prototypes
      protocol.h     the HID protocol, with [CONFIRMED]/[INFERRED]/[UNKNOWN] tags
      skin.h
    assets\          everything the app loads at run time (the ONLY place it looks)
      skins\         original skin PNG/BMP set (main_nr.png is a slightly edited frame)
      Cfg.ini        original config (VID/PID, DPI ladder, colours)
      text.xml       the 171 UI captions
      appico.ico
    deps\libs\       hid.lib, setupapi.lib import libraries used by build.bat
    tools\           reverse-engineering tools and their build scripts (see section 16)
    Data\            runtime data (created on first run; not part of the source)
    build.bat        MSVC 2010 build
    OemDRV.sln, OemDRV.vcxproj   Visual Studio 2010 project
```

## 8. Architecture

```
 WinMain (main.c)
   |- finds assets\\Cfg.ini / text.xml / skins, sets Data\ folder (portable, fallback %LOCALAPPDATA%\BY8801)
   |- hid_open()   hiddev.c: SetupAPI enumeration -> vendor HID collections -> handshake
   '- ui_build_main()  ui_skin.c: one 992x694 owner-drawn window
         paint:   skin PNGs + GDI text, drawn into a back buffer, scaled to fit when full screen
         input:   hit-test table (ctl[]), custom drop-downs and menus (own tiny window classes)
         state:   Draft d  (what the UI shows)   vs   the mouse (cfg blob + key table)
         Apply:   apply_windows()  -> SystemParametersInfo
                  keys_apply()     -> report 6 (key/macro table)
                  do_apply_device()-> report 4 (config blob)
                  prof_save()      -> profiles.ini
```

Key design points:

- **Everything is a draft until Apply.** The UI edits `Draft d`, `kd_*[]` (button assignments) and `macs[]`. Apply is the only place that writes the device.
- **Read-modify-write, then read back.** The config blob and key table are read (key table: two identical reads), patched in memory, written, read again and compared byte for byte. A mismatch is reported.
- **No assumptions about unknown bytes.** Only fields that are decoded get patched. Everything else is written back exactly as read.
- **Single source file for the UI.** `ui_skin.c` is large on purpose: it owns all the statics (draft, key arrays, macro list) so there is no cross-module state.

### Tray icon, startup and About (ui_skin.c)

- `tray_add()` registers a `Shell_NotifyIconA` icon (callback `WM_APP+10`, tooltip = `APP_TITLE`). It re-registers on the `TaskbarCreated` broadcast, so it survives an Explorer restart, and retries every 3 s (10 times) if Explorer isn't ready at log-on.
- Double-click: `show_main()`. Right-click: a native popup menu (Configuration, About, Exit).
- Close button / Alt+F4 / `WM_CLOSE` call `hide_to_tray()`; only the tray's Exit sets `g_quit` and destroys the window. If no tray icon could be created, close exits as before.
- `/tray` on the command line starts hidden. A second launch finds the running window (`OemDrvSkinMain`) and posts `WM_APP+11` to show it (unless it was itself started with `/tray`).
- About box: owner-drawn window class `OemDrvAbout` (GradientFill header, custom OK button). OS name and build come from `RtlGetVersion` (so it is not fooled by compatibility shims), 64-bit detection from `IsWow64Process`. Version is `CLONE_VER`; the build stamp comes from `__DATE__`/`__TIME__`.

## 9. Device access (`hiddev.c`)

The mouse is one USB device with several HID collections. Windows blocks read/write opens of the plain mouse and keyboard collections, so the original, and this clone, work through the **vendor collections**:

- Enumerate every HID interface with SetupAPI, keep the ones whose device path contains `vid_258a&pid_0017`.
- Open each, read `HidP_GetCaps`, keep the collection with **UsagePage `0xFF00`, Usage `0x0001`**.
- Tell the collections apart by **report size**:

| Role | Report id | Feature length (with id byte) | Use |
|---|---|---|---|
| CONFIG | 4 | 0x9A (154) | 0x99 data bytes: rate, DPI, LED, colours |
| KEYS | 6 | 0x480 (1152) | 0x47F data bytes: macro slots and button table |
| RATE | 8 | 9 | not present on this mouse (rate is in the config blob) |
| EVENTS | input | 5 | vendor key/DPI events |

- `HidD_SetFeature` / `HidD_GetFeature` must be given a buffer of **exactly** the collection's feature length, with the report id in byte 0. Writes are retried 3 times with 100 ms sleeps.
- **Handshake:** read report 4. The bytes at data offset `0x93` must read `SKC922`. The high nibble of data byte `0x47` is the sensor code (`0xC` = sensor 0x7350).
- `hid_set_feature` refuses report ids 4 and 6 so a stray call can't wipe the config. The dedicated `hid_write_config` and `hid_write_keys` are the only writers. `hid_write_keys` also checks `SKC922` is present in the table before writing.
- The key table is **noisy while the mouse moves** (movement data shows up in the report). The reader therefore requires two identical consecutive reads.

## 10. Config blob (report 4, 0x99 data bytes)

Offsets exclude the report id. Confidence tags are from `protocol.h`.

| Offset | Meaning |
|---|---|
| `0x07` high nibble | Report rate code: 1 = 125, 2 = 250, 3 = 500, 4 = 1000 Hz. Confirmed. `Cfg.ini` `DR=0x500` is the same value written as BCD-looking hex |
| `0x46` | Low nibble = number of enabled DPI stages. High nibble = current stage (1-4) |
| `0x47` high nibble | Sensor code (`0xC` = 0x7350) |
| `0x49..0x4C` | One byte per DPI stage: index into the 10-step ladder (`DPISET` = 600, 800, 1000, 1200, 1800, 2000, 2400, 2800, 3400, 4000), bit 7 set = stage disabled |
| `0x5C` low nibble | LED effect: 8 = steady, 2 = breathing, 4 = neon |
| `0x5C` high nibble | Blink: 2 = off, 4 = on |
| `0x5D` | Blink frequency, Hz |
| `0x5E` | Blink count |
| `0x5F` high nibble | Effect parameter: steady brightness 1-10 (5%, 15% ... 85%, 100%); breathing 1-5 (period 4-8 s); neon 4-15 (speed n/2 s) |
| `0x63..0x6E` | 4 DPI stages, 3 bytes each: R, G, B |
| `0x93..0x98` | Marker `SKC922` |

Pointer speed, scroll and double-click settings are **not** in the mouse: the clone writes them to Windows through `SystemParametersInfo`.

## 11. Key table (report 6, 0x47F data bytes)

All offsets below are **data offsets** (report id not counted). `musgwatch` logs offsets one higher because it counts the report id.

```
data[0x000]                macro area starts at 0x001
data[0x001 .. 0x3FF]       8 macro slots, 128-byte stride (slot k at 0x001 + 0x80*(k-1))
data[0x400]                header byte (always 0x01) <- last byte of slot 8's stride, never touched
data[0x401 .. 0x428]       button entries 1..10, 4 bytes each: entry n at 0x401 + 4*(n-1)
data[0x429 ..]             further blocks (0x429, 0x451), preserved untouched
data[0x479 .. 0x47E]       marker "SKC922"
```

### Button entry (4 bytes)

`e0 = (type << 4) | button`, then `b1 b2 b3`.

| Type | Meaning | b1 | b2 | b3 |
|---|---|---|---|---|
| 1 | Mouse button | `f0` left, `f1` right, `f2` middle, `f3` back, `f4` forward | | |
| 2 | Fire key | key (HID usage, or `f0`-`f2` mouse) | speed 5-255 (smaller = faster) | repeat times 1-255 |
| 3 | Three click | `01` | | |
| 4 | DPI | `00` loop, `20` +, `40` -, `0x80 + n` lock to ladder entry n (600-2800) | | |
| 5 | Special | `01` disable, `02` RGB on/off | | |
| 6 | Key combination | modifier bitmask (bit0 L-Ctrl, 1 L-Shift, 2 L-Alt, 3 L-Win, 4-7 right-hand versions) | key 1 | key 2 |
| 7 | Multimedia / launch | 24-bit consumer bitmap over b1..b3, e.g. `08 00 00` Play/Pause, `00 20 00` Calculator | | |
| **9** | **Macro** | **`(slot << 4) | mode`** | `00` | `00` |

"Run program" is a type 6 entry sending F13+n with no modifiers: `00, 0x68+n, 00`, with the program path kept in `runprogram.ini`.

Entries 6 and 7 are the vendor-only buttons. The original app treats the first five as plain mouse buttons.

### Original-app quirk: buttons 4 and 5 are swapped on write

Whatever the original app shows as button 4 is written into the mouse's entry 5, and vice versa. It happens for Back/Forward and for macros. The factory table is entry 4 = Back (`14 f3`), entry 5 = Forward (`15 f4`). The clone writes entry *n* for button *n*. This is correct for the physical buttons. If you compare logs between the two programs, remember the swap.

## 12. Macro format (decoded in this project)

Decoded by running `musgwatch` while recording, saving and applying macros with known timings in the original app, then diffing the key table.

### Slot layout

A slot is 128 bytes. The first byte is the **cycle count**. The rest is a stream of `[v, key]` pairs, then zero padding. There is no event count: the stream ends at the zero padding. The usable size is 127 bytes (count plus 63 pairs). Slot 8 ends on the table header byte, which must not be touched, so every slot is limited to 127 bytes.

```
slot[0]       cycle count (used when the mode is "N times"; 1 for the other modes)
slot[1..]     pairs [v, key]
              key  = USB HID usage code (04 = A ... 1d = Z, 3b = F2, e0..e7 = modifiers)
                     or f0 / f1 / f2 for a left / right / middle mouse button
              v    bit 7 set   = key RELEASE, clear = key PRESS
                   bits 0..6   = delay AFTER this event, in 10 ms units (minimum 1 = 10 ms)
```

### Long delays

The 7-bit field tops out at 127 x 10 ms = 1270 ms. A longer delay is written as:

- the event's `v & 0x7f` = `ms % 100` (in **1 ms** units, not 10 ms), followed by
- one extra pair `[ms / 100, 0x03]`.

Confirmed with 1328, 1437, 1547, 2047, 2484, 3032, 3344, 3891 and 5031 ms. Delays below 1270 ms are truncated to 10 ms steps (a recorded 1235 ms becomes 123 -> 1230 ms; 437 ms becomes 43 -> 430 ms).

The cut-over between the two forms is taken as 1270 ms. The compiler clamps hundreds to 127 (12.7 s).

### Worked example (original app, macro M1: A, B, C, D with gaps 1047, 1547, 2047 ms)

```
01                      cycles = 1
01 04  e8 04            A down (10 ms) / A up (delay 0x68 = 104 -> 1040 ms)
01 05  af 05  0f 03     B down / B up (delay 47 ms + 15*100 = 1547 ms)
01 06  af 06  14 03     C down / C up (47 + 20*100 = 2047 ms)
01 07  81 07            D down / D up (10 ms)
```

Other macros confirmed this way: Shift+A (modifier codes `e1`, `e0` with pairs in between), F-keys and arrows, `05 f0 81 f0` for a mouse-button click (50 ms down, then up), 15 keys in a row, and a count of 9.

### Mode nibble (button entry `b1` low nibble)

| Nibble | Mode |
|---|---|
| 1 | Specified cycle times (count is slot byte 0) |
| 2 | Cycle until any key pressed |
| 4 | Cycle until the key released |

### Slot assignment

Slot numbers are the high nibble of `b1` (1-8). The original app hands out slots in macro-list order; the clone gives each assigned macro the first free slot at Apply time, and keeps the slots of macros it doesn't know about. When a button is reassigned or disabled, the original app clears the macro area, and the clone rebuilds the whole area on every key write.

### In the clone

- `macros.ini` `[MacroN]`: `name`, `mode` (0 until released, 1 until any key, 2 times), `times`, `events` as a comma list: `K04` key down, `k04` key up (hex HID), `W1047` delay in ms, `B f0` / `b f0` mouse button down / up.
- `mac_compile()` turns events into slot bytes: a delay event is merged into the **preceding** key event (the stored delay), consecutive delay events add together, a missing delay becomes 10 ms.
- `[Assign]` in `macros.ini` records which macro name is on which button. When the table is read back from the mouse, a button is linked to a clone macro only if the stored slot bytes **exactly match** that macro compiled. Otherwise it's treated as a foreign macro and left alone.
- `keys_apply()`: reads a clean table, clears data[0x001..0x3FF], copies foreign slots, compiles ours, then writes the button entries, writes the table, reads it back and compares all 1151 bytes.

### The original app's macro files (for reference)

The original keeps macros in `%LOCALAPPDATA%\BY8801\Mac\*.mck`, and refers to them from `pro.dct`. Each file is 834 bytes with every byte rotated right by 2. After rotating left by 2: magic at 0, macro id (dword) at 4, name as UTF-16 at 0x14, events from 0x6A, 8 bytes each = `u16 virtual-key`, `u16 flags (1 = down)`, `u32 delay ms`. `pro.dct` references a macro by id with the code `0x05000000 + id`. The clone doesn't read these files; its macros live in `macros.ini`.

## 13. Live button detection

The status circles come from **Raw Input** registered for the mouse, keyboard, consumer and vendor HID usages, filtered to this mouse by device name. What each physical button produces depends on its assignment:

- type 1: ordinary mouse button flags;
- type 3 (three click): a burst of three fast left-button presses, detected by timing;
- type 4: vendor events;
- type 7: consumer-control reports.

The app reads the key table when the window is activated so it knows what each button sends. Macro and run-program buttons light only for a short pulse.

## 14. File formats

**`profiles.ini`**
```
[Profile1]
label="Profile1"
saved=1
rate=2            ; 0..3 = 125/250/500/1000
sens=16 prec=1 scroll=3 spage=0 dbl=550
dpi0=2,1          ; ladder index, enabled   (dpi0..dpi3)
rgb0=255,0,0      ; rgb0..rgb3
mode=0 bright=8 breath=1 hz=1 times=3 fx=0 p0=1 p1=10 p2=8
```

**`macros.ini`**
```
[Macros]
Count=2
[Macro1]
name=Hello
mode=2
times=1
events=K0B,W10,k0B,W120,K08,W10,k08
[Assign]
Button4=Hello
```

**`runprogram.ini`**: `[Run] Button1=C:\path\to\program.exe` (one line per button).

**`settings.ini`**: `[UI] topmost=1`, `trayhint=1` (set once the first-hide balloon has been shown).

**Windows startup entry** (not in `Data\`): `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`, value `MUSG-05 Gaming Mouse` = `"<path to exe>" /tray`. It is added and removed by the checkbox. The checkbox shows ticked only if the stored path matches the running exe, so moving the folder simply shows it unticked.

## 15. Building

### MSVC 2010 (the intended build)

```
cd "C:\SMART APPS\SMART MOUSE MUSG-05\SRC"
build.bat
```

It calls `vcvarsall.bat x86`, adds the Windows 10 SDK 17763 headers and libs, compiles `main cfgini hiddev prostore skin ui_skin` as C (`/TC`, C89) and links `out\Release\OemDRV.exe`. Libraries: `user32 gdi32 msimg32 comdlg32 hid setupapi shell32 advapi32 kernel32`. `deps\libs` provides `hid.lib` / `setupapi.lib`. `OemDRV.vcxproj` contains the same file list for the IDE.

Rules to keep the code building on MSVC 2010: declarations at the top of blocks, no `//` comments in C, no `for (int i...)`, no C99 headers.

### MinGW cross-build (used for quick checks)

```
i686-w64-mingw32-gcc -std=gnu89 -Wall -O2 -mwindows -static -Iinclude -D_CRT_SECURE_NO_WARNINGS \
  app/main.c app/cfgini.c app/hiddev.c app/prostore.c app/skin.c app/ui_skin.c \
  -o OemDRV_new.exe -lmsimg32 -lhid -lsetupapi -lgdi32 -luser32 -lshell32 -ladvapi32 -lcomdlg32
```

The delivered `OemDRV_new.exe` is a MinGW build. The first macro build compiles cleanly there; it has not been compiled with MSVC 2010 yet, so run `build.bat` once and report any error.

## 16. Reverse-engineering tools and method

All four tools are read-only: they never write to the mouse.

| Tool | Use |
|---|---|
| `musgwatch.exe` | Live byte-diff logger. Run it, change settings in the original app, and it logs which bytes of report 4 (about 5 times a second) and report 6 (about once a second) changed, with majority-voting to hide movement noise. Type a label and press Enter to add a marker. **Press Ctrl+C when finished.** The log, `musgwatch_log.txt`, is rewritten on every start and may be buffered until the program exits |
| `musgdump.exe` | Takes a full majority-voted backup of the config and key table into a dated folder. Keep the mouse still and close the original app |
| `musgtest.exe` | Watches every button for 30 s through Raw Input, `GetAsyncKeyState` and the vendor reports, then prints a verdict for button 3 |
| `hidprobe.exe` | The first analysis tool: dumps the GetFeature reports of every collection |

How the macro format was found: create a macro with known keys and timings in the original app, assign it to a button, press Apply while `musgwatch` runs, and decode the slot bytes against the known input. Repeating this with different delays, modes, counts, modifiers and mouse events gave the rules in section 12.

### Original-app behaviours worth knowing

- Apply takes 30-40 seconds with macros. Changing anything while a write is in progress makes the app show "Update settings failed!".
- Apply clicks in the original are sometimes ignored until the mouse pointer has hovered over the button.
- The original refuses an all-macro layout: "At least one button must be configured as 'click'!"
- A macro's repeat mode and count are saved by the Macro tab's own Save button, not by Apply.

### Open items

- Hardware tests for Fire key, Key combination, profiles 6 and 7, counts above 9, and the exact long-delay threshold.
- Compile once with MSVC 2010.
- The Support box text is a placeholder until the final support details are decided.
- Fields still not decoded: the other key-table blocks (0x429, 0x451), the vendor input events in detail, and the "rate" feature report (not present on this mouse).
- Possible later features: macro import/export, copying `.mck` files from the original app, per-profile button assignments.

---

*The original application and its skins belong to their owners. This project talks to the mouse only through the documented HID feature reports described above.*

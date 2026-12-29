/* musgtool -- command-line test tool for the MUSG-05 HID layer (C89)
 *   musgtool            : open mouse, print status + decoded config blob
 *   musgtool rate 500   : set polling rate (125/250/500/1000) via report 4
 *   musgtool led [steady] 1..10 | led breath 4..8 | led neon 2.0..7.5 [blink|noblink]
 *   musgtool speed 1..20: Windows pointer speed (not stored in the mouse)
 *   musgtool dblclick ms: Windows double-click time (not stored in the mouse)
 * Only the high nibble of config byte 7 is ever changed. */
#include <windows.h>
#include <stdlib.h>
#include "oemdrv.h"
#include "protocol.h"

int main(int argc, char **argv)
{
    DevState dev;
    AppCfg cfg;
    int i;

    memset(&cfg, 0, sizeof(cfg));
    cfg.vid = OEM_VID; cfg.pid = OEM_PID; cfg.sensor = OEM_SENSOR;
    if (hid_open(&dev, &cfg) != 0) {
        printf("offline: %s\n", dev.status);
        hid_close(&dev);
        return 1;
    }
    printf("%s (VID %04x PID %04x) -- %s\n", dev.product_string,
           dev.prod_vid, dev.prod_pid, dev.status);

    if (argc >= 3 && strcmp(argv[1], "led") == 0) {
        /* led N | led steady N | led breath 4..8 | led neon 2.0..7.5  [blink|noblink] */
        int fx = PR_LED_STEADY, par, ok = 1, blink = -1, a = 2;
        double v;
        if (strcmp(argv[2], "steady") == 0) { a = 3; }
        else if (strcmp(argv[2], "breath") == 0) { fx = PR_LED_BREATH; a = 3; }
        else if (strcmp(argv[2], "neon") == 0) { fx = PR_LED_NEON; a = 3; }
        if (a >= argc) { printf("missing value\n"); hid_close(&dev); return 2; }
        v = atof(argv[a]);
        par = (fx == PR_LED_BREATH) ? (int)(v + 0.5) - 3 : (fx == PR_LED_NEON) ? (int)(v * 2 + 0.5) : (int)(v + 0.5);
        if (a + 1 < argc) blink = (strcmp(argv[a + 1], "blink") == 0) ? 1 : (strcmp(argv[a + 1], "noblink") == 0) ? 0 : -1;
        if (hid_read_config(&dev) != 0) ok = 0;
        else if (hid_patch_led(&dev, fx, par, blink) != 0) { printf("value out of range (steady 1..10, breath 4..8 s, neon 2.0..7.5 s)\n"); ok = 0; }
        else if (hid_write_config(&dev) != 0) { printf("write FAILED\n"); ok = 0; }
        if (!ok) { hid_close(&dev); return 3; }
        hid_read_config(&dev);
        { int e, p, b; hid_get_led(&dev, &e, &p, &b); printf("LED now reads back: effect %d param %d blink %d\n", e, p, b); }
    } else if (argc >= 3 && strcmp(argv[1], "speed") == 0) {
        int v = atoi(argv[2]);   /* Windows pointer speed 1..20 */
        if (v < 1 || v > 20) { printf("speed must be 1..20\n"); return 2; }
        printf("pointer speed %s\n", SystemParametersInfo(SPI_SETMOUSESPEED, 0, (PVOID)(INT_PTR)v, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE) ? "set" : "FAILED");
    } else if (argc >= 3 && strcmp(argv[1], "dblclick") == 0) {
        int ms = atoi(argv[2]);
        if (ms < 200 || ms > 900) { printf("dblclick must be 200..900 ms\n"); return 2; }
        printf("double-click time %s\n", SetDoubleClickTime((UINT)ms) ? "set" : "FAILED");
    } else if (argc >= 3 && strcmp(argv[1], "rate") == 0) {
        int hz = atoi(argv[2]);
        printf("current rate: %d Hz\n", hid_code_to_rate(dev.rate_code));
        if (hid_rate_to_code(hz) == 0) { printf("rate must be 125/250/500/1000\n"); hid_close(&dev); return 2; }
        if (hid_set_rate(&dev, 0, hz) != 0) { printf("write FAILED\n"); hid_close(&dev); return 3; }
        hid_read_config(&dev);
        printf("rate now reads back: %d Hz\n", hid_code_to_rate(dev.rate_code));
    } else {
        printf("rate: %d Hz  LED effect/param: %d/%d  sensor nibble: 0x%X\nconfig blob:\n", hid_code_to_rate(dev.rate_code), dev.cfg_blob[PR_CFG_OFF_LEDMODE] & 15, dev.cfg_blob[PR_CFG_OFF_LED] >> 4, dev.sensor_nibble);
        for (i = 0; i < PR_CFG_LEN; i++) printf("%02x%s", dev.cfg_blob[i], (i % 16 == 15) ? "\n" : " ");
        printf("\n");
    }
    hid_close(&dev);
    return 0;
}

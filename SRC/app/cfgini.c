/* ============================================================================
 * cfgini.c -- Cfg.ini / text.xml loading + helpers  (C89, MSVC 2010)
 *
 * The original driver stores its whole configuration in Cfg.ini next to the
 * executable. Sections seen on disk:
 *   [OPT]      VID=0x258A PID=0x0017 Sensor = 0x7350 Appdir=BY8801 Debug=1
 *              PSD=0x53,0x4b,0x43,0x39,0x32,0x32   (product code "SKC922")
 *              Txt_clr / Btn_txt_clr_* colour strings  + macro settings
 *   [SENSOR_1] DM=4 DEFLEVEL=0 DR=0x500 DPI=1000,1800,2400,4000
 *              DPISET=600,...,4000 (10 stages) DC=<rgb palette> K1_1..K10_1
 *
 * Key reports are FOUR hex FIELDS (field 3 can be a full DWORD:
 * K6_1 = 0x08,0xA4,0x00F03202,0x06). text.xml is UTF-16LE XML with bare
 * <tc_xxx>value</tc_xxx> tags (no id attribute); both are parsed by hand so
 * the clone has no extra dependencies.
 * ==========================================================================*/

#include <windows.h>
#include "oemdrv.h"
#include "protocol.h"

/* default DPI ladder, exactly as in stock Cfg.ini [SENSOR_1] DPISET */
const int pr_dpi_ladder_default[PR_DPI_STAGE_COUNT] = {
    600, 800, 1000, 1200, 1800, 2000, 2400, 2800, 3400, 4000
};

/* ---- small parsers -------------------------------------------------------- */

/* "r,g,b" -> 0x00BBGGRR (BGR as used by Win32 colours) */
DWORD parse_rgb(const char *s)
{
    int r = 0, g = 0, b = 0;
    if (s == NULL || s[0] == '\0') return RGB(160, 190, 230);
    if (sscanf(s, "%d,%d,%d", &r, &g, &b) != 3) return RGB(160, 190, 230);
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;
    return ((DWORD)b << 16) | ((DWORD)g << 8) | (DWORD)r;
}

/* "a,b,c" -> up to max ints in out[] ; returns count */
int parse_int_list(const char *s, int *out, int max)
{
    int n = 0;
    const char *p;
    if (s == NULL || s[0] == '\0') return 0;
    p = s;
    while (*p && n < max) {
        int v;
        while (*p == ' ' || *p == ',') p++;
        if (!*p) break;
        if (sscanf(p, "%d", &v) != 1) break;
        out[n++] = v;
        while (*p >= '0' && *p <= '9') p++;
    }
    return n;
}

/* up to 8 "r,g,b" tuples from a comma list (DC= in [SENSOR_1]) */
static int parse_rgb_list(const char *s, unsigned char pal[CFG_RGB_COLORS][3])
{
    int i = 0;
    const char *p;
    if (s == NULL || s[0] == '\0') return 0;
    p = s;
    while (*p && i < CFG_RGB_COLORS) {
        int r, g, b;
        if (sscanf(p, "%d,%d,%d", &r, &g, &b) != 3) break;
        pal[i][0] = (unsigned char)r;
        pal[i][1] = (unsigned char)g;
        pal[i][2] = (unsigned char)b;
        i++;
        while (*p == ',' || *p >= '0' && *p <= '9') p++;
    }
    return i;
}

/* one hex field ("0x1F" or "0x00F03202") -> value, advances *pp past it     */
static int parse_hex_field(const char **pp, unsigned int *v_out)
{
    const char *p = *pp;
    const char *h;
    unsigned long v = 0;

    while (*p == ' ' || *p == ',') p++;
    if (!*p) return 0;
    if (!(p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))) return 0; /* stock: always 0x */
    h = p + 2;
    while ((*h >= '0' && *h <= '9') || (*h >= 'a' && *h <= 'f') ||
           (*h >= 'A' && *h <= 'F')) {
        v = (v << 4) | (unsigned long)(
            (*h >= 'a' ? *h - 'a' + 10 : *h >= 'A' ? *h - 'A' + 10 : *h - '0'));
        h++;
    }
    if (h == p + 2) return 0; /* no digits */
    *v_out = (unsigned int)v;
    *pp = h;
    return 1;
}

/* "0x01,0x11,0x00,0x01" -> four LE u32 fields in out[4]; returns count      */
static int parse_key_report(const char *s, unsigned int *out)
{
    const char *p;
    int n = 0;
    if (s == NULL || s[0] == '\0') return -1;
    p = s;
    while (*p && n < CFG_KEY_REPORT_LEN) {
        unsigned int v;
        if (!parse_hex_field(&p, &v)) break;
        out[n++] = v;
        /* advance past optional separator */
        if (p[0] == ',') p++;
    }
    return n;
}

/* format one field the way the stock file does it: 2 digits under 0x100,
 * otherwise 8 digits (matches K6_1 = ...0x00F03202...)                     */
static void fmt_hex_field(char **pp, unsigned int v)
{
    char *p = *pp;
    if (v < 0x100)      p += sprintf(p, "0x%02X", v);
    else                 p += sprintf(p, "0x%08X", v);
    *pp = p;
}

/* ---- main loader ---------------------------------------------------------- */
int cfg_load(AppCfg *cfg, const char *ini_path)
{
    char buf[CFG_LINE_MAX];
    int i;

    memset(cfg, 0, sizeof(*cfg));

    /* [OPT] identity + behaviour */
    GetPrivateProfileStringA("OPT", "VID", "0x258a", buf, CFG_LINE_MAX, ini_path);
    cfg->vid = (int)strtoul(buf, NULL, 16);
    GetPrivateProfileStringA("OPT", "PID", "0x17", buf, CFG_LINE_MAX, ini_path);
    cfg->pid = (int)strtoul(buf, NULL, 16);
    /* stock file writes the key with spaces: "Sensor = 0x7350" */
    GetPrivateProfileStringA("OPT", "Sensor", "0x7350", buf, CFG_LINE_MAX, ini_path);
    cfg->sensor = (int)strtoul(buf, NULL, 16);
    GetPrivateProfileStringA("OPT", "Appdir", DATA_DIR_NAME, buf, sizeof(cfg->appdir), ini_path);
    strncpy(cfg->appdir, buf, sizeof(cfg->appdir) - 1);
    cfg->appdir[sizeof(cfg->appdir) - 1] = '\0';
    GetPrivateProfileStringA("OPT", "Debug", "1", buf, CFG_LINE_MAX, ini_path);
    cfg->debug = atoi(buf);
    GetPrivateProfileStringA("OPT", "Pop", "1", buf, CFG_LINE_MAX, ini_path);
    cfg->pop = atoi(buf);
    GetPrivateProfileStringA("OPT", "Suwnd", "1", buf, CFG_LINE_MAX, ini_path);
    cfg->suwnd = atoi(buf);
    GetPrivateProfileStringA("OPT", "TrayIcon", "3", buf, CFG_LINE_MAX, ini_path);
    cfg->tray_icon = atoi(buf);

    /* product code PSD=0x53,0x4b,... ("SKC922") */
    for (i = 0; i < CFG_PSD_LEN; i++) {
        char k[16];
        sprintf(k, "PSD_%d", i);
        cfg->psd[i] = 0; /* filled below if present; stock keeps one PSD= line */
    }
    GetPrivateProfileStringA("OPT", "PSD", "", buf, CFG_LINE_MAX, ini_path);
    {
        const char *p = buf;
        int got = 0;
        while (*p && got < CFG_PSD_LEN) {
            unsigned long v = 0;
            p += (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) ? 2 : 0;
            while ((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f') ||
                   (*p >= 'A' && *p <= 'F')) {
                v = (v << 4) | (unsigned long)(
                    (*p >= 'a' ? *p - 'a' + 10 : *p >= 'A' ? *p - 'A' + 10 : *p - '0'));
                p++;
            }
            cfg->psd[got++] = (unsigned char)v;
            while (*p == ',' || *p == ' ') p++;
        }
    }

    /* colours */
    GetPrivateProfileStringA("OPT", "Txt_clr", "177,177,177", buf, CFG_LINE_MAX, ini_path);
    cfg->txt_clr      = parse_rgb(buf);
    GetPrivateProfileStringA("OPT", "Btn_txt_clr_nr", "200,200,200", buf, CFG_LINE_MAX, ini_path);
    cfg->btn_txt_nr   = parse_rgb(buf);
    GetPrivateProfileStringA("OPT", "Btn_txt_clr_ov", "255,255,255", buf, CFG_LINE_MAX, ini_path);
    cfg->btn_txt_ov   = parse_rgb(buf);
    GetPrivateProfileStringA("OPT", "Btn_txt_clr_dn", "0,255,255", buf, CFG_LINE_MAX, ini_path);
    cfg->btn_txt_dn   = parse_rgb(buf);
    GetPrivateProfileStringA("OPT", "LstBox_bkg_clr", "155,56,56", buf, CFG_LINE_MAX, ini_path);
    cfg->lstbox_bkg   = parse_rgb(buf);
    GetPrivateProfileStringA("OPT", "LstBox_item_clr", "137,10,14", buf, CFG_LINE_MAX, ini_path);
    cfg->lstbox_item  = parse_rgb(buf);
    GetPrivateProfileStringA("OPT", "Menu_txt_clr_nr", "255,255,255", buf, CFG_LINE_MAX, ini_path);
    cfg->menu_txt_nr  = parse_rgb(buf);

    /* macro settings */
    GetPrivateProfileStringA("OPT", "MacroDir", "1", buf, CFG_LINE_MAX, ini_path);
    cfg->macro_dir = atoi(buf);
    GetPrivateProfileStringA("OPT", "MacroHasMsKey", "0x07", buf, CFG_LINE_MAX, ini_path);
    cfg->macro_has_ms_key = (unsigned char)strtoul(buf, NULL, 16);
    GetPrivateProfileStringA("OPT", "MinDelay", "0", buf, CFG_LINE_MAX, ini_path);
    cfg->min_delay = atoi(buf);
    GetPrivateProfileStringA("OPT", "MacOperBtn", "1", buf, CFG_LINE_MAX, ini_path);
    cfg->mac_oper_btn = atoi(buf);
    GetPrivateProfileStringA("OPT", "MacProtocol", "1", buf, CFG_LINE_MAX, ini_path);
    cfg->mac_protocol = atoi(buf);

    /* [SENSOR_1] current profile settings */
    GetPrivateProfileStringA("SENSOR_1", "DM", "4", buf, CFG_LINE_MAX, ini_path);
    cfg->rgb_mode  = atoi(buf);
    GetPrivateProfileStringA("SENSOR_1", "DEFLEVEL", "0", buf, CFG_LINE_MAX, ini_path);
    cfg->brightness = (unsigned char)atoi(buf);
    GetPrivateProfileStringA("SENSOR_1", "DR", "0x500", buf, CFG_LINE_MAX, ini_path);
    cfg->report_rate = (int)strtoul(buf, NULL, 16);

    /* per-profile DPI list DPI=1000,1800,2400,4000 */
    GetPrivateProfileStringA("SENSOR_1", "DPI", "1000,1800,2400,4000", buf, CFG_LINE_MAX, ini_path);
    cfg->n_profile_dpi = parse_int_list(buf, cfg->profile_dpi, CFG_MAX_PROFILE_DPI);

    /* 10-stage DPI ladder + hardware maps */
    GetPrivateProfileStringA("SENSOR_1", "DPISET",
        "600,800,1000,1200,1800,2000,2400,2800,3400,4000", buf, CFG_LINE_MAX, ini_path);
    cfg->n_dpi_stages = parse_int_list(buf, cfg->dpi_ladder, CFG_MAX_DPI_STAGES);
    if (cfg->n_dpi_stages <= 0) {
        memcpy(cfg->dpi_ladder, pr_dpi_ladder_default, sizeof(pr_dpi_ladder_default));
        cfg->n_dpi_stages = PR_DPI_STAGE_COUNT;
    }
    GetPrivateProfileStringA("SENSOR_1", "DPIHW",
        "0,1,2,3,4,5,6,7,8,9", buf, CFG_LINE_MAX, ini_path);
    parse_int_list(buf, cfg->dpi_hw_map, CFG_MAX_DPI_STAGES);
    GetPrivateProfileStringA("SENSOR_1", "DPILK",
        "0,1,2,3,4,5,6,7,8,9", buf, CFG_LINE_MAX, ini_path);
    parse_int_list(buf, cfg->dpilk, CFG_MAX_DPI_STAGES);

    /* RGB palette DC= */
    GetPrivateProfileStringA("SENSOR_1", "DC", "", buf, CFG_LINE_MAX, ini_path);
    if (buf[0] == '\0') {
        GetPrivateProfileStringA("OPT", "DC", "", buf, CFG_LINE_MAX, ini_path);
    }
    cfg->n_rgb_colors = parse_rgb_list(buf, cfg->rgb_palette);

    /* misc counters */
    GetPrivateProfileStringA("SENSOR_1", "MDNUM", "3", buf, CFG_LINE_MAX, ini_path);
    cfg->mdnum = atoi(buf);
    GetPrivateProfileStringA("SENSOR_1", "KM", "14", buf, CFG_LINE_MAX, ini_path);
    cfg->km = atoi(buf);
    GetPrivateProfileStringA("SENSOR_1", "KEYH", "10", buf, CFG_LINE_MAX, ini_path);
    cfg->keyh = atoi(buf);

    /* per-key reports K1_1 .. K16_1 (four hex fields each) */
    for (i = 0; i < CFG_MAX_KEYS; i++) {
        char keyname[32];
        sprintf(keyname, "K%d_1", i + 1);
        if (GetPrivateProfileStringA("SENSOR_1", keyname, "", buf, CFG_LINE_MAX, ini_path)) {
            int n = parse_key_report(buf, cfg->key_report[i]);
            if (n == CFG_KEY_REPORT_LEN) {
                if (i + 1 > cfg->n_keys) cfg->n_keys = i + 1;
            } else {
                break; /* keys are contiguous in the stock file */
            }
        } else {
            break;
        }
    }

    return 0;
}

/* ---- saver (writes back edited values, same layout as the original) ------- */
int cfg_save(const AppCfg *cfg, const char *ini_path)
{
    char buf[CFG_LINE_MAX];
    int i;

    /* rebuild DPI lines in [SENSOR_1] */
    buf[0] = '\0';
    for (i = 0; i < cfg->n_dpi_stages && i < CFG_MAX_DPI_STAGES; i++) {
        sprintf(buf + strlen(buf), "%s%d", i ? "," : "", cfg->dpi_ladder[i]);
    }
    WritePrivateProfileStringA("SENSOR_1", "DPISET", buf, ini_path);

    buf[0] = '\0';
    for (i = 0; i < cfg->n_profile_dpi && i < CFG_MAX_PROFILE_DPI; i++) {
        sprintf(buf + strlen(buf), "%s%d", i ? "," : "", cfg->profile_dpi[i]);
    }
    WritePrivateProfileStringA("SENSOR_1", "DPI", buf, ini_path);

    buf[0] = '\0';
    for (i = 0; i < cfg->n_rgb_colors && i < CFG_RGB_COLORS; i++) {
        sprintf(buf + strlen(buf), "%s%d,%d,%d",
                i ? "," : "", cfg->rgb_palette[i][0],
                cfg->rgb_palette[i][1], cfg->rgb_palette[i][2]);
    }
    WritePrivateProfileStringA("SENSOR_1", "DC", buf, ini_path);

    sprintf(buf, "%d", cfg->rgb_mode);
    WritePrivateProfileStringA("SENSOR_1", "DM", buf, ini_path);
    sprintf(buf, "%d", (int)cfg->brightness);
    WritePrivateProfileStringA("SENSOR_1", "DEFLEVEL", buf, ini_path);
    sprintf(buf, "0x%X", cfg->report_rate);
    WritePrivateProfileStringA("SENSOR_1", "DR", buf, ini_path);

    /* raw key reports back to the stock hex form */
    for (i = 0; i < cfg->n_keys && i < CFG_MAX_KEYS; i++) {
        char keyname[32];
        int j;
        sprintf(keyname, "K%d_1", i + 1);
        buf[0] = '\0';
        for (j = 0; j < CFG_KEY_REPORT_LEN; j++) {
            char *p = buf + strlen(buf);
            p += sprintf(p, "%s", j ? "," : "");
            fmt_hex_field(&p, cfg->key_report[i][j]);
        }
        WritePrivateProfileStringA("SENSOR_1", keyname, buf, ini_path);
    }

    return 0;
}

/* ---- text.xml label loader -------------------------------------------------
 * The stock file is UTF-16LE XML: <root><config><tc_title>...</tc_title>...
 * (171 caption tags). No id attribute. We decode to ASCII/UTF-8 and keep each
 * pair as "<tag>=<value>" so the clone can render identical captions without
 * an XML parser dependency.                                                  */
int xml_labels_load(char **keys_out, int max_keys, const char *xml_path)
{
    static char store[256 * 1024]; /* label values are small strings          */
    HANDLE h;
    LARGE_INTEGER sz;
    CHAR *raw = NULL;
    WCHAR *wbuf = NULL, *wbase = NULL;
    int wlen, alen;
    const char *p;
    int n = 0;
    int pos = 0;

    if (xml_path == NULL) return -1;
    h = CreateFileA(xml_path, GENERIC_READ, FILE_SHARE_READ, NULL,
                    OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    GetFileSizeEx(h, &sz);
    CloseHandle(h);
    wlen = (int)(sz.QuadPart / sizeof(WCHAR));
    if (wlen <= 0 || wlen > 512 * 1024) return -1;

    wbuf = (WCHAR *)malloc((size_t)wlen * sizeof(WCHAR));
    raw  = (CHAR *)malloc((size_t)wlen * 4 + 4); /* UTF-8 worst case */
    if (!wbuf || !raw) { free(wbuf); free(raw); return -1; }
    wbase = wbuf;

    h = CreateFileA(xml_path, GENERIC_READ, FILE_SHARE_READ, NULL,
                    OPEN_EXISTING, 0, NULL);
    {
        DWORD got = 0;
        ReadFile(h, wbuf, (DWORD)(sz.QuadPart), &got, NULL);
    }
    CloseHandle(h);

    /* drop BOM if present */
    if (wlen > 0 && wbuf[0] == 0xFEFF) { wbuf++; wlen--; }
    alen = WideCharToMultiByte(CP_UTF8, 0, wbuf, wlen, raw, wlen * 4, NULL, NULL);
    if (alen <= 0) { free(wbase); free(raw); return -1; }
    raw[alen] = '\0';

    p = raw;
    while ((p = strstr(p, "<")) != NULL && n < max_keys) {
        const char *name_start;
        const char *tag_end;
        const char *txt;
        const char *close_tag;
        char tagname[64];
        int tlen = 0;

        name_start = p + 1;
        if (*name_start == '/') { p++; continue; }   /* closing tag          */
        while ((*name_start >= 'a' && *name_start <= 'z') ||
               (*name_start >= 'A' && *name_start <= 'Z') ||
               (*name_start >= '0' && *name_start <= '9') || *name_start == '_') {
            if (tlen < 63) tagname[tlen++] = *name_start;
            name_start++;
        }
        tagname[tlen] = '\0';

        /* only the tc_* caption tags carry UI strings */
        if (tlen < 3 || strncmp(tagname, "tc_", 3) != 0) { p++; continue; }

        tag_end = strchr(p, '>');
        if (!tag_end) break;
        txt = tag_end + 1;
        close_tag = strstr(txt, "</");
        if (!close_tag) break;

        {
            int vlen = (int)(close_tag - txt);
            int wpos; /* value length after CR/LF removal */
            int k;
            /* trim trailing whitespace */
            while (vlen > 0 && (txt[vlen-1] == ' ' || txt[vlen-1] == '\r' ||
                                txt[vlen-1] == '\n' || txt[vlen-1] == '\t')) vlen--;

            wpos = 0;
            for (k = 0; k < vlen; k++) {
                if (txt[k] != '\r' && txt[k] != '\n') wpos++;
            }

            if (pos + tlen + 1 + wpos + 1 >= (int)sizeof(store)) break;
            memcpy(store + pos, tagname, (size_t)tlen);
            store[pos + tlen] = '=';
            /* copy value bytes, dropping CR/LF inside */
            {
                int wp = 0;
                for (k = 0; k < vlen && wp <= wpos; k++) {
                    if (txt[k] != '\r' && txt[k] != '\n') store[pos + tlen + 1 + wp++] = txt[k];
                }
            }
            store[pos + tlen + 1 + wpos] = '\0'; /* NUL-terminated record    */
            keys_out[n] = store + pos;
            n++;
            pos += tlen + 1 + wpos + 1;

            p = close_tag + 1; /* resume scanning after this tag */
        }
    }

    free(wbase);
    free(raw);
    return n;
}

/* look up "<tag>" in a labels[] array filled by xml_labels_load().
 * Returns the value text ("" if missing). Entries are NUL-terminated.      */
const char *label_get(const char **labels, int n, const char *tag)
{
    int i;
    size_t tl = strlen(tag);

    for (i = 0; i < n && labels[i]; i++) {
        if (strncmp(labels[i], tag, tl) == 0 && labels[i][tl] == '=') {
            return labels[i] + tl + 1;
        }
    }
    return "";
}

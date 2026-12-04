/*
 * patrizier.c - Savegame-Kern fuer "Die Patrizier" (Atari ST)
 * Siehe patrizier.h fuer die Beschreibung des Dateiaufbaus.
 */
#include "patrizier.h"

#include <stdio.h>
#include <string.h>

const char *const psd_good_names[PSD_GOODS_COUNT] = {
    "Getreide", "Fleisch", "Fisch",  "Bier",     "Honig",  "Tuch",
    "Geschirr", "Holz",    "Wein",   "Pfeffer",  "Pelze",  "Tran",
    "Roheisen", "Wolle",   "Salz",   "Leder",    "Hanf",   "Pech"
};

static void set_err(char *err, size_t errlen, const char *msg)
{
    if (err && errlen) {
        strncpy(err, msg, errlen - 1);
        err[errlen - 1] = '\0';
    }
}

/* ------------------------------------------------------------------ */
/* Primitive                                                           */
/* ------------------------------------------------------------------ */

uint16_t psd_get16(const PsdSave *s, size_t off)
{
    return (uint16_t)(((uint16_t)s->data[off] << 8) | s->data[off + 1]);
}

uint32_t psd_get32(const PsdSave *s, size_t off)
{
    return ((uint32_t)s->data[off]     << 24) |
           ((uint32_t)s->data[off + 1] << 16) |
           ((uint32_t)s->data[off + 2] <<  8) |
            (uint32_t)s->data[off + 3];
}

void psd_put16(PsdSave *s, size_t off, uint16_t v)
{
    s->data[off]     = (uint8_t)(v >> 8);
    s->data[off + 1] = (uint8_t)(v & 0xFF);
}

void psd_put32(PsdSave *s, size_t off, uint32_t v)
{
    s->data[off]     = (uint8_t)(v >> 24);
    s->data[off + 1] = (uint8_t)((v >> 16) & 0xFF);
    s->data[off + 2] = (uint8_t)((v >>  8) & 0xFF);
    s->data[off + 3] = (uint8_t)(v & 0xFF);
}

/* ------------------------------------------------------------------ */
/* Zeichensatz Atari ST <-> UTF-8 (nur 0x80..0x9F relevant)            */
/* ------------------------------------------------------------------ */

static const uint16_t st_high[32] = {
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, /* 80 */
    0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5, /* 88 */
    0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, /* 90 */
    0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x00DF, 0x0192  /* 98 */
};

/* haengt ein Zeichen als UTF-8 an; liefert neue Position */
static size_t put_utf8(char *out, size_t pos, size_t outsz, uint16_t cp)
{
    if (cp < 0x80) {
        if (pos + 1 < outsz) out[pos++] = (char)cp;
    } else {
        if (pos + 2 < outsz) {
            out[pos++] = (char)(0xC0 | (cp >> 6));
            out[pos++] = (char)(0x80 | (cp & 0x3F));
        }
    }
    return pos;
}

static uint8_t cp_to_st(uint32_t cp)
{
    int i;
    if (cp >= 0x20 && cp < 0x7F) return (uint8_t)cp;
    for (i = 0; i < 32; i++)
        if (st_high[i] == cp) return (uint8_t)(0x80 + i);
    return (uint8_t)'?';
}

/* ------------------------------------------------------------------ */
/* Pascal-Strings                                                      */
/* ------------------------------------------------------------------ */

void psd_pstr_get(const PsdSave *s, size_t off, size_t bufsize,
                  char *out, size_t outsz)
{
    size_t len = s->data[off];
    size_t i, pos = 0;

    if (outsz == 0) return;
    if (len > bufsize - 1) len = bufsize - 1;
    for (i = 0; i < len; i++) {
        uint8_t c = s->data[off + 1 + i];
        if (c >= 0x80 && c <= 0x9F)
            pos = put_utf8(out, pos, outsz, st_high[c - 0x80]);
        else if (c >= 0x20 && c < 0x7F)
            pos = put_utf8(out, pos, outsz, c);
        else
            pos = put_utf8(out, pos, outsz, (uint16_t)'?');
    }
    out[pos < outsz ? pos : outsz - 1] = '\0';
}

void psd_pstr_set(PsdSave *s, size_t off, size_t bufsize, size_t maxchars,
                  const char *utf8)
{
    uint8_t tmp[32];
    size_t n = 0, limit = bufsize - 1, i;
    const unsigned char *p = (const unsigned char *)utf8;

    if (maxchars < limit) limit = maxchars;
    if (limit > sizeof(tmp)) limit = sizeof(tmp);

    while (*p && n < limit) {
        uint32_t cp;
        if (*p < 0x80) {
            cp = *p++;
        } else if ((*p & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
            cp = ((uint32_t)(*p & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
            p += 2;
        } else if ((*p & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 &&
                   (p[2] & 0xC0) == 0x80) {
            cp = 0x3F; p += 3;           /* 3-Byte-Zeichen -> '?' */
        } else if ((*p & 0xF8) == 0xF0) {
            cp = 0x3F; p += 4;           /* 4-Byte-Zeichen -> '?' */
        } else {
            cp = 0x3F; p++;              /* ungueltige Folge -> '?' */
        }
        tmp[n++] = cp_to_st(cp);
    }

    s->data[off] = (uint8_t)n;
    for (i = 0; i < n; i++) s->data[off + 1 + i] = tmp[i];
    for (i = n; i < bufsize - 1; i++) s->data[off + 1 + i] = 0;
}

/* ------------------------------------------------------------------ */
/* Laden / Speichern                                                   */
/* ------------------------------------------------------------------ */

int psd_load(PsdSave *s, const char *path, char *err, size_t errlen)
{
    FILE *f = fopen(path, "rb");
    long size;
    char name[32];

    if (!f) { set_err(err, errlen, "Datei kann nicht geoeffnet werden"); return -1; }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size != (long)PSD_FILE_SIZE) {
        fclose(f);
        set_err(err, errlen, "Unerwartete Dateigroesse (erwartet 28962 Bytes)");
        return -2;
    }
    if (fread(s->data, 1, PSD_FILE_SIZE, f) != PSD_FILE_SIZE) {
        fclose(f);
        set_err(err, errlen, "Lesefehler");
        return -3;
    }
    fclose(f);

    /* Plausibilitaet: Stadt 0 muss Luebeck sein */
    psd_city_name(s, 0, name, sizeof(name));
    if (strcmp(name, "L\xC3\xBC" "beck") != 0) {
        set_err(err, errlen, "Kein gueltiger Patrizier-Spielstand (Stadt 0 ist nicht Luebeck)");
        return -4;
    }
    return 0;
}

int psd_save(const PsdSave *s, const char *path, char *err, size_t errlen)
{
    FILE *f = fopen(path, "wb");
    if (!f) { set_err(err, errlen, "Datei kann nicht geschrieben werden"); return -1; }
    if (fwrite(s->data, 1, PSD_FILE_SIZE, f) != PSD_FILE_SIZE) {
        fclose(f);
        set_err(err, errlen, "Schreibfehler");
        return -2;
    }
    if (fclose(f) != 0) { set_err(err, errlen, "Schreibfehler beim Schliessen"); return -3; }
    return 0;
}

int psd_make_backup(const char *path)
{
    char bak[1024];
    FILE *in, *out;
    uint8_t buf[4096];
    size_t n;

    if (strlen(path) + 5 > sizeof(bak)) return -1;
    strcpy(bak, path);
    strcat(bak, ".bak");

    out = fopen(bak, "rb");
    if (out) { fclose(out); return 0; }          /* Backup existiert schon */

    in = fopen(path, "rb");
    if (!in) return 0;                           /* nichts zu sichern */
    out = fopen(bak, "wb");
    if (!out) { fclose(in); return -2; }
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
        if (fwrite(buf, 1, n, out) != n) { fclose(in); fclose(out); return -3; }
    fclose(in);
    fclose(out);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Spieler                                                             */
/* ------------------------------------------------------------------ */

static size_t player_off(int idx)
{
    return PSD_PLAYER_BASE + (size_t)idx * PSD_PLAYER_STRIDE;
}

void psd_player_first(const PsdSave *s, int idx, char *out, size_t outsz)
{
    psd_pstr_get(s, player_off(idx), PSD_PLAYER_NAMEBUF, out, outsz);
}

void psd_player_last(const PsdSave *s, int idx, char *out, size_t outsz)
{
    psd_pstr_get(s, player_off(idx) + PSD_PLAYER_LAST, PSD_PLAYER_NAMEBUF,
                 out, outsz);
}

void psd_player_set_first(PsdSave *s, int idx, const char *utf8)
{
    psd_pstr_set(s, player_off(idx), PSD_PLAYER_NAMEBUF,
                 PSD_PLAYER_NAMEBUF - 1, utf8);
}

void psd_player_set_last(PsdSave *s, int idx, const char *utf8)
{
    psd_pstr_set(s, player_off(idx) + PSD_PLAYER_LAST, PSD_PLAYER_NAMEBUF,
                 PSD_PLAYER_NAMEBUF - 1, utf8);
}

int32_t psd_kontor_get(const PsdSave *s)
{
    return (int32_t)psd_get32(s, PSD_KONTOR_OFF);
}

int psd_kontor_set(PsdSave *s, int32_t v)
{
    if (v < PSD_KONTOR_MIN || v > PSD_KONTOR_MAX) return -1;
    psd_put32(s, PSD_KONTOR_OFF, (uint32_t)v);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Staedte                                                             */
/* ------------------------------------------------------------------ */

static size_t city_off(int city)
{
    return PSD_CITY_BASE + (size_t)city * PSD_CITY_STRIDE;
}

void psd_city_name(const PsdSave *s, int city, char *out, size_t outsz)
{
    psd_pstr_get(s, city_off(city), PSD_CITY_NAMEBUF, out, outsz);
}

void psd_city_guild(const PsdSave *s, int city, char *out, size_t outsz)
{
    psd_pstr_get(s, city_off(city) + PSD_CITY_GUILD_OFF, 20, out, outsz);
}

uint16_t psd_city_stock_get(const PsdSave *s, int city, int good)
{
    return psd_get16(s, city_off(city) + PSD_CITY_STOCK_OFF + 2u * (size_t)good);
}

void psd_city_stock_set(PsdSave *s, int city, int good, uint16_t v)
{
    psd_put16(s, city_off(city) + PSD_CITY_STOCK_OFF + 2u * (size_t)good, v);
}

/* ------------------------------------------------------------------ */
/* Schiffe                                                             */
/* ------------------------------------------------------------------ */

static size_t ship_off(int ship)
{
    return PSD_SHIP_BASE + (size_t)ship * PSD_SHIP_STRIDE;
}

void psd_ship_name(const PsdSave *s, int ship, char *out, size_t outsz)
{
    psd_pstr_get(s, ship_off(ship), PSD_SHIP_NAMEBUF, out, outsz);
}

void psd_ship_set_name(PsdSave *s, int ship, const char *utf8)
{
    psd_pstr_set(s, ship_off(ship), PSD_SHIP_NAMEBUF, PSD_SHIP_MAXNAME, utf8);
}

int psd_ship_in_use(const PsdSave *s, int ship)
{
    return psd_ship_capacity(s, ship) > 0;
}

uint16_t psd_ship_capacity(const PsdSave *s, int ship)
{
    return psd_get16(s, ship_off(ship) + PSD_SHIP_CAP_OFF);
}

void psd_ship_set_capacity(PsdSave *s, int ship, uint16_t v)
{
    psd_put16(s, ship_off(ship) + PSD_SHIP_CAP_OFF, v);
}

uint16_t psd_ship_condition(const PsdSave *s, int ship)
{
    return psd_get16(s, ship_off(ship) + PSD_SHIP_COND_OFF);
}

void psd_ship_set_condition(PsdSave *s, int ship, uint16_t v)
{
    psd_put16(s, ship_off(ship) + PSD_SHIP_COND_OFF, v);
}

uint16_t psd_ship_location(const PsdSave *s, int ship)
{
    return psd_get16(s, ship_off(ship) + PSD_SHIP_LOC_OFF);
}

uint16_t psd_ship_destination(const PsdSave *s, int ship)
{
    return psd_get16(s, ship_off(ship) + PSD_SHIP_DEST_OFF);
}

uint32_t psd_ship_cash_get(const PsdSave *s, int ship)
{
    return psd_get32(s, ship_off(ship) + PSD_SHIP_CASH_OFF);
}

int psd_ship_cash_set(PsdSave *s, int ship, uint32_t v)
{
    if (v > (uint32_t)PSD_CASH_MAX) return -1;
    psd_put32(s, ship_off(ship) + PSD_SHIP_CASH_OFF, v);
    return 0;
}

uint16_t psd_ship_good_get(const PsdSave *s, int ship, int good)
{
    return psd_get16(s, ship_off(ship) + PSD_SHIP_GOODS_OFF + 2u * (size_t)good);
}

void psd_ship_good_set(PsdSave *s, int ship, int good, uint16_t v)
{
    psd_put16(s, ship_off(ship) + PSD_SHIP_GOODS_OFF + 2u * (size_t)good, v);
}

uint32_t psd_ship_load_sum(const PsdSave *s, int ship)
{
    uint32_t sum = 0;
    int g;
    for (g = 0; g < PSD_GOODS_COUNT; g++) sum += psd_ship_good_get(s, ship, g);
    return sum;
}

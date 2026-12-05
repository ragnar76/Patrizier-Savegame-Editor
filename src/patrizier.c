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

int psd_pstr_set(PsdSave *s, size_t off, size_t bufsize, size_t maxchars,
                 const char *utf8)
{
    uint8_t tmp[32];
    size_t n = 0, limit = bufsize - 1, i;
    int replaced = 0;
    const unsigned char *p = (const unsigned char *)utf8;

    if (maxchars < limit) limit = maxchars;
    if (limit > sizeof(tmp)) limit = sizeof(tmp);

    while (*p && n < limit) {
        uint32_t cp;
        size_t need, k;

        if (*p < 0x80) {
            cp = *p++;
            tmp[n] = cp_to_st(cp);
            if (tmp[n] == '?' && cp != '?') replaced++;
            n++;
            continue;
        }
        /* Laenge der Folge aus dem Startbyte; ungueltiges Startbyte = 1 */
        if ((*p & 0xE0) == 0xC0)      { need = 2; cp = *p & 0x1Fu; }
        else if ((*p & 0xF0) == 0xE0) { need = 3; cp = *p & 0x0Fu; }
        else if ((*p & 0xF8) == 0xF0) { need = 4; cp = *p & 0x07u; }
        else                          { need = 1; cp = 0x3F; }
        p++;
        /* Folgebytes nur verbrauchen, solange sie wirklich da sind; das
         * abschliessende NUL wird so nie uebersprungen. */
        for (k = 1; k < need; k++) {
            if ((*p & 0xC0) != 0x80) { cp = 0x3F; break; }
            cp = (cp << 6) | (uint32_t)(*p++ & 0x3F);
        }
        tmp[n] = cp_to_st(cp);           /* nicht darstellbar -> '?' */
        if (tmp[n] == '?') replaced++;   /* hier nie ein echtes '?' */
        n++;
    }

    s->data[off] = (uint8_t)n;
    for (i = 0; i < n; i++) s->data[off + 1 + i] = tmp[i];
    for (i = n; i < bufsize - 1; i++) s->data[off + 1 + i] = 0;
    return replaced;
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

/* Name der Zwischendatei: Endung durch ".$$$" ersetzen (bzw. anhaengen).
 * So bleibt der Name auch unter TOS im 8.3-Format gueltig. */
static int temp_name(const char *path, char *out, size_t outsz)
{
    const char *dot = strrchr(path, '.');
    const char *sep1 = strrchr(path, '/'), *sep2 = strrchr(path, '\\');
    const char *sep = sep1 > sep2 ? sep1 : sep2;
    size_t stem = (dot && (!sep || dot > sep)) ? (size_t)(dot - path) : strlen(path);

    if (stem + 5 > outsz) return -1;
    memcpy(out, path, stem);
    strcpy(out + stem, ".$$$");
    return 0;
}

int psd_save(const PsdSave *s, const char *path, char *err, size_t errlen)
{
    char tmp[1024];
    FILE *f;

    if (temp_name(path, tmp, sizeof tmp) != 0) {
        set_err(err, errlen, "Dateiname zu lang");
        return -1;
    }
    f = fopen(tmp, "wb");
    if (!f) { set_err(err, errlen, "Datei kann nicht geschrieben werden"); return -1; }
    if (fwrite(s->data, 1, PSD_FILE_SIZE, f) != PSD_FILE_SIZE) {
        fclose(f);
        remove(tmp);
        set_err(err, errlen, "Schreibfehler");
        return -2;
    }
    if (fclose(f) != 0) {
        remove(tmp);
        set_err(err, errlen, "Schreibfehler beim Schliessen");
        return -3;
    }
    /* POSIX ersetzt das Ziel atomar. TOS (Frename) kann kein vorhandenes
     * Ziel ersetzen, dann erst loeschen; die Daten liegen da schon sicher
     * vollstaendig in der Zwischendatei. */
    if (rename(tmp, path) != 0) {
        remove(path);
        if (rename(tmp, path) != 0) {
            set_err(err, errlen, "Umbenennen der Zwischendatei fehlgeschlagen "
                                 "(Daten liegen in der .$$$-Datei)");
            return -4;
        }
    }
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

int psd_player_set_first(PsdSave *s, int idx, const char *utf8)
{
    return psd_pstr_set(s, player_off(idx), PSD_PLAYER_NAMEBUF,
                 PSD_PLAYER_NAMEBUF - 1, utf8);
}

int psd_player_set_last(PsdSave *s, int idx, const char *utf8)
{
    return psd_pstr_set(s, player_off(idx) + PSD_PLAYER_LAST, PSD_PLAYER_NAMEBUF,
                 PSD_PLAYER_NAMEBUF - 1, utf8);
}

int32_t psd_kontor_get(const PsdSave *s)
{
    return (int32_t)psd_get32(s, PSD_KONTOR_OFF);
}

void psd_kontor_set(PsdSave *s, int32_t v)
{
    psd_put32(s, PSD_KONTOR_OFF, (uint32_t)v);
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

int psd_city_stock_set(PsdSave *s, int city, int good, uint16_t v)
{
    if (v > PSD_WORD_MAX) return -1;
    psd_put16(s, city_off(city) + PSD_CITY_STOCK_OFF + 2u * (size_t)good, v);
    return 0;
}

uint16_t psd_kontor_stock_get(const PsdSave *s, int city, int good)
{
    return psd_get16(s, city_off(city) + PSD_CITY_KONTOR_OFF + 2u * (size_t)good);
}

int psd_kontor_stock_set(PsdSave *s, int city, int good, uint16_t v)
{
    if (v > PSD_WORD_MAX) return -1;
    psd_put16(s, city_off(city) + PSD_CITY_KONTOR_OFF + 2u * (size_t)good, v);
    return 0;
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

int psd_ship_set_name(PsdSave *s, int ship, const char *utf8)
{
    return psd_pstr_set(s, ship_off(ship), PSD_SHIP_NAMEBUF, PSD_SHIP_MAXNAME, utf8);
}

int psd_ship_in_use(const PsdSave *s, int ship)
{
    return psd_ship_capacity(s, ship) > 0;
}

int psd_ship_owner(const PsdSave *s, int ship)
{
    unsigned v = psd_get16(s, ship_off(ship) - PSD_SHIP_OWNER_OFF);
    return (v >= 1u && v <= (unsigned)PSD_PLAYER_COUNT) ? (int)v - 1 : -1;
}

int psd_ship_is_human(const PsdSave *s, int ship)
{
    return psd_ship_in_use(s, ship) && psd_ship_owner(s, ship) == PSD_HUMAN_PLAYER;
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

int32_t psd_ship_cash_get(const PsdSave *s, int ship)
{
    return (int32_t)psd_get32(s, ship_off(ship) + PSD_SHIP_CASH_OFF);
}

void psd_ship_cash_set(PsdSave *s, int ship, int32_t v)
{
    psd_put32(s, ship_off(ship) + PSD_SHIP_CASH_OFF, (uint32_t)v);
}

uint16_t psd_ship_good_get(const PsdSave *s, int ship, int good)
{
    return psd_get16(s, ship_off(ship) + PSD_SHIP_GOODS_OFF + 2u * (size_t)good);
}

int psd_ship_good_set(PsdSave *s, int ship, int good, uint16_t v)
{
    if (v > PSD_WORD_MAX) return -1;
    psd_put16(s, ship_off(ship) + PSD_SHIP_GOODS_OFF + 2u * (size_t)good, v);
    return 0;
}

uint32_t psd_ship_load_sum(const PsdSave *s, int ship)
{
    uint32_t sum = 0;
    int g;
    for (g = 0; g < PSD_GOODS_COUNT; g++) sum += psd_ship_good_get(s, ship, g);
    return sum;
}

/* ------------------------------------------------------------------ */
/* Laderaum wie im Spiel (Nachbildung der Routine bei 0x3b222)         */
/* ------------------------------------------------------------------ */

/* 16-Bit-Wort als Zahl mit Vorzeichen lesen */
static int16_t ship_s16(const PsdSave *s, int ship, size_t off)
{
    uint16_t u = psd_get16(s, ship_off(ship) + off);
    return (int16_t)(u <= 0x7FFFu ? (int)u : (int)u - 0x10000);
}

/* 16-Bit-Rechnung des 68000 nachbilden (Ueberlauf wird abgeschnitten) */
static int16_t wrap16(long v)
{
    v &= 0xFFFFL;
    return (int16_t)(v <= 0x7FFFL ? v : v - 0x10000L);
}

/* asr.w #3: arithmetischer Shift, rundet also auch negativ nach unten */
static int16_t asr3(int16_t v)
{
    return (int16_t)(v >= 0 ? v / 8 : -((-(long)v + 7) / 8));
}

void psd_ship_space(const PsdSave *s, int ship, PsdShipSpace *o)
{
    int16_t crew = ship_s16(s, ship, PSD_SHIP_CREW_OFF);
    int16_t ref  = ship_s16(s, ship, PSD_SHIP_CREWREF_OFF);
    int16_t d0, d2;
    int g;
    long goods = 0;

    o->capacity = ship_s16(s, ship, PSD_SHIP_CAP_OFF);
    o->reserved = ship_s16(s, ship, PSD_SHIP_RSV_OFF);
    d0 = wrap16((long)o->capacity - o->reserved);

    d2 = wrap16((long)crew - asr3(ref));
    o->crew_extra = 0;
    if (d2 > 0) {
        o->crew_extra = asr3(d2) + 1;
        d0 = wrap16((long)d0 - o->crew_extra);
    }

    o->extra = ship_s16(s, ship, PSD_SHIP_EXTRA_OFF);
    d0 = wrap16((long)d0 - o->extra);
    for (g = 0; g < PSD_GOODS_COUNT; g++) {
        int16_t v = ship_s16(s, ship, PSD_SHIP_GOODS_OFF + 2u * (size_t)g);
        goods += v;
        d0 = wrap16((long)d0 - v);
    }
    o->goods = (int)goods;
    o->free_raw = d0;
    o->free_space = d0 < 0 ? 0 : d0;
}

int psd_ship_free_space(const PsdSave *s, int ship)
{
    PsdShipSpace sp;
    psd_ship_space(s, ship, &sp);
    return sp.free_space;
}

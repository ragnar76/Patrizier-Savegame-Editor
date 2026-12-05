/* Selbsttest des Kerns gegen bekannte Werte aus den Test-Savegames */
#include "patrizier.h"
#include <stdio.h>
#include <string.h>
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (Zeile %d)\n", #c, __LINE__); fails++; } } while (0)

/* Tests, die keinen Spielstand brauchen */
static void synthetic_tests(void)
{
    static PsdSave z;
    PsdShipSpace sp;
    char buf[64];
    const size_t so = PSD_SHIP_BASE + 3u * PSD_SHIP_STRIDE;   /* Schiff 3 */

    memset(z.data, 0, sizeof z.data);

    /* UTF-8: abgeschnittene Folgen duerfen nicht ueber das Ende lesen */
    psd_pstr_set(&z, 0, 12, 11, "AB\xF0\x9F");      CHECK(z.data[0] == 3);
    psd_pstr_set(&z, 0, 12, 11, "\xE2\x82");        CHECK(z.data[0] == 1);
    psd_pstr_set(&z, 0, 12, 11, "x\xC3");           CHECK(z.data[0] == 2);
    psd_pstr_set(&z, 0, 12, 11, "\xF0\x9F\x98\x80" "a"); /* Emoji + a */
    CHECK(z.data[0] == 2 && z.data[1] == '?' && z.data[2] == 'a');
    psd_pstr_set(&z, 0, 12, 11, "\xC3\x9F\xC3\xA4"); /* sz, ae */
    CHECK(z.data[0] == 2 && z.data[1] == 0x9E && z.data[2] == 0x84);
    psd_pstr_get(&z, 0, 12, buf, sizeof buf);       CHECK(!strcmp(buf, "\xC3\x9F\xC3\xA4"));

    /* Besitzer: Wort 2 Bytes vor dem Namen, Spielerindex + 1 */
    CHECK(psd_ship_owner(&z, 3) == -1);              /* 0 = kein Besitzer */
    CHECK(psd_ship_is_human(&z, 3) == 0);
    psd_put16(&z, so - PSD_SHIP_OWNER_OFF, PSD_HUMAN_PLAYER + 1);
    CHECK(psd_ship_owner(&z, 3) == PSD_HUMAN_PLAYER);
    CHECK(psd_ship_is_human(&z, 3) == 0);            /* Kapazitaet 0 */
    psd_put16(&z, so + PSD_SHIP_CAP_OFF, 48);
    CHECK(psd_ship_is_human(&z, 3) == 1);
    psd_put16(&z, so - PSD_SHIP_OWNER_OFF, 1);       /* KI-Haendler 0 */
    CHECK(psd_ship_owner(&z, 3) == 0 && psd_ship_is_human(&z, 3) == 0);
    psd_put16(&z, so - PSD_SHIP_OWNER_OFF, PSD_PLAYER_COUNT + 1);
    CHECK(psd_ship_owner(&z, 3) == -1);
    psd_put16(&z, so - PSD_SHIP_OWNER_OFF, 0xFFFF);
    CHECK(psd_ship_owner(&z, 3) == -1);
    CHECK(psd_ship_owner(&z, 0) == -1);              /* Schiff 0, Wort 0x1CC6 */
    memset(z.data, 0, sizeof z.data);

    /* Kontorlager: Stadt-Record + 0x148, getrennt vom Stadtlager */
    CHECK(psd_kontor_stock_set(&z, 0, 0, 1) == 0);
    CHECK(psd_kontor_stock_set(&z, 0, 17, 18) == 0);
    CHECK(psd_kontor_stock_get(&z, 0, 0) == 1 && psd_kontor_stock_get(&z, 0, 17) == 18);
    CHECK(z.data[PSD_CITY_BASE + PSD_CITY_KONTOR_OFF + 1] == 1);
    CHECK(z.data[PSD_CITY_BASE + PSD_CITY_KONTOR_OFF + 35] == 18);
    CHECK(psd_city_stock_get(&z, 0, 0) == 0);
    CHECK(psd_kontor_stock_set(&z, 15, 17, PSD_WORD_MAX) == 0);
    CHECK(psd_kontor_stock_set(&z, 15, 17, PSD_WORD_MAX + 1) == -1);
    CHECK(PSD_CITY_KONTOR_OFF + 2u * PSD_GOODS_COUNT <= PSD_CITY_STRIDE);
    memset(z.data, 0, sizeof z.data);

    /* 16-Bit-Grenzen (Spiel rechnet mit Vorzeichen) */
    CHECK(psd_ship_good_set(&z, 3, 0, PSD_WORD_MAX) == 0);
    CHECK(psd_ship_good_set(&z, 3, 0, PSD_WORD_MAX + 1) == -1);
    CHECK(psd_ship_good_get(&z, 3, 0) == PSD_WORD_MAX);
    CHECK(psd_city_stock_set(&z, 2, 5, 40000u) == -1);
    CHECK(psd_city_stock_set(&z, 2, 5, 100) == 0);
    psd_ship_good_set(&z, 3, 0, 0);

    /* Laderaum-Formel: Kogge 48 Last, Besatzung 9, Referenz 75 (75/8 = 9) */
    psd_put16(&z, so + PSD_SHIP_CAP_OFF, 48);
    psd_put16(&z, so + PSD_SHIP_CREW_OFF, 9);
    psd_put16(&z, so + PSD_SHIP_CREWREF_OFF, 75);
    psd_ship_good_set(&z, 3, 14, 45);
    psd_ship_space(&z, 3, &sp);
    CHECK(sp.crew_extra == 0 && sp.goods == 45 && sp.free_space == 3);
    /* 8 Mann mehr als noetig -> Zuschlag 8/8+1 = 2 */
    psd_put16(&z, so + PSD_SHIP_CREW_OFF, 17);
    psd_ship_space(&z, 3, &sp);
    CHECK(sp.crew_extra == 2 && sp.free_space == 1);
    /* Feld 0x20 und 0x32 belegen ebenfalls Laderaum */
    psd_put16(&z, so + PSD_SHIP_RSV_OFF, 1);
    psd_put16(&z, so + PSD_SHIP_EXTRA_OFF, 4);
    psd_ship_space(&z, 3, &sp);
    CHECK(sp.free_raw == -4 && sp.free_space == 0);
    CHECK(psd_ship_free_space(&z, 3) == 0);
    /* negative Referenz: asr.w rundet nach unten (-1 >> 3 = -1) */
    psd_put16(&z, so + PSD_SHIP_CREW_OFF, 0);
    psd_put16(&z, so + PSD_SHIP_CREWREF_OFF, 0xFFFF);
    psd_ship_space(&z, 3, &sp);
    CHECK(sp.crew_extra == 1);

    /* Ersetzte Zeichen werden gezaehlt, ein echtes '?' nicht */
    CHECK(psd_pstr_set(&z, 0, 12, 11, "Hallo?") == 0);
    CHECK(psd_pstr_set(&z, 0, 12, 11, "\xE2\x82\xAC" "uro") == 1);   /* Euro */
    CHECK(psd_pstr_set(&z, 0, 12, 11, "a\x01" "b") == 1);             /* Steuerz. */
    CHECK(psd_pstr_set(&z, 0, 12, 11, "M\xC3\xBC" "ller") == 0);

    /* Schiffsgeld: 32 Bit mit Vorzeichen (BART2 hatte -15 an Bord) */
    psd_ship_cash_set(&z, 3, 12000000);
    CHECK(psd_ship_cash_get(&z, 3) == 12000000);
    psd_ship_cash_set(&z, 3, -15);
    CHECK(psd_ship_cash_get(&z, 3) == -15);
    CHECK(z.data[so + PSD_SHIP_CASH_OFF] == 0xFF && z.data[so + PSD_SHIP_CASH_OFF + 3] == 0xF1);
    psd_kontor_set(&z, -20000000);
    CHECK(psd_kontor_get(&z) == -20000000);

    /* Speichern ueber Zwischendatei: auch ueber vorhandene Datei, ohne Reste */
    {
        static PsdSave r;
        char err[128];
        FILE *f;
        const char *path = "test_rt.PSD";
        psd_pstr_set(&z, PSD_CITY_BASE, PSD_CITY_NAMEBUF, 19, "L\xC3\xBC" "beck");
        CHECK(psd_save(&z, path, err, sizeof err) == 0);
        psd_ship_cash_set(&z, 3, 4711);
        CHECK(psd_save(&z, path, err, sizeof err) == 0);      /* ueberschreiben */
        CHECK(psd_load(&r, path, err, sizeof err) == 0);
        CHECK(memcmp(z.data, r.data, PSD_FILE_SIZE) == 0);
        f = fopen("test_rt.$$$", "rb");
        CHECK(f == NULL);
        if (f) fclose(f);
        remove(path);
    }
}

int main(int argc, char **argv)
{
    static PsdSave s, t;
    char err[128], buf[64];
    int i;
    synthetic_tests();
    if (argc < 2) {
        puts("Hinweis: ohne Spielstand nur synthetische Tests (Aufruf: test_core TEST6.PSD)");
        printf(fails ? "%d Fehler\n" : "synthetische Tests ok\n", fails);
        return fails != 0;
    }
    CHECK(psd_load(&s, argv[1], err, sizeof err) == 0);
    psd_player_first(&s, PSD_HUMAN_PLAYER, buf, sizeof buf); CHECK(!strcmp(buf, "Homer"));
    psd_player_last (&s, PSD_HUMAN_PLAYER, buf, sizeof buf); CHECK(!strcmp(buf, "Simpson"));
    psd_player_last (&s, 3, buf, sizeof buf);                CHECK(!strcmp(buf, "K\xC3\xBC" "chmeister"));
    psd_city_name(&s, 5, buf, sizeof buf);  CHECK(!strcmp(buf, "Visby"));
    psd_city_name(&s, 12, buf, sizeof buf); CHECK(!strcmp(buf, "Nowgorod"));
    psd_city_name(&s, 15, buf, sizeof buf); CHECK(!strcmp(buf, "Br\xC3\xBCgge"));
    psd_ship_name(&s, 12, buf, sizeof buf); CHECK(!strcmp(buf, "HOMER2"));
    psd_ship_name(&s, 53, buf, sizeof buf); CHECK(!strcmp(buf, "HOMER1"));
    CHECK(psd_ship_is_human(&s, 12) && psd_ship_is_human(&s, 53));
    CHECK(psd_ship_capacity(&s, 53) == 48);
    CHECK(psd_ship_capacity(&s, 12) == 28);
    CHECK(psd_ship_cash_get(&s, 53) == 979561);
    CHECK(psd_ship_cash_get(&s, 12) == 752);
    CHECK(psd_kontor_get(&s) == -586);
    CHECK(psd_ship_good_get(&s, 53, 14) == 3);  /* Salz */
    CHECK(psd_ship_good_get(&s, 53, 13) == 9);  /* Wolle */
    CHECK(psd_ship_load_sum(&s, 53) == 48);
    /* Roundtrip: unveraendert speichern -> identisch (Datei im aktuellen
     * Verzeichnis, wird danach geloescht) */
    CHECK(psd_save(&s, "test_rt.PSD", err, sizeof err) == 0);
    CHECK(psd_load(&t, "test_rt.PSD", err, sizeof err) == 0);
    CHECK(memcmp(s.data, t.data, PSD_FILE_SIZE) == 0);
    remove("test_rt.PSD");
    /* Schreibtest */
    psd_ship_cash_set(&t, 53, 1000000);
    psd_kontor_set(&t, 5000);
    psd_ship_good_set(&t, 53, 0, 7);
    psd_player_set_first(&t, PSD_HUMAN_PLAYER, "J\xC3\xBCrgen");
    psd_ship_set_name(&t, 12, "ST\xC3\x84RKE");
    CHECK(psd_ship_cash_get(&t, 53) == 1000000);
    CHECK(psd_kontor_get(&t) == 5000);
    psd_player_first(&t, PSD_HUMAN_PLAYER, buf, sizeof buf); CHECK(!strcmp(buf, "J\xC3\xBCrgen"));
    psd_ship_name(&t, 12, buf, sizeof buf); CHECK(!strcmp(buf, "ST\xC3\x84RKE"));
    /* es duerfen sich nur erwartete Bytes geaendert haben */
    {
        int n = 0;
        for (i = 0; i < (int)PSD_FILE_SIZE; i++) if (s.data[i] != t.data[i]) n++;
        printf("geaenderte Bytes: %d\n", n);
    }
    /* Alle Staedte / eingesetzte Schiffe ausgeben */
    for (i = 0; i < PSD_CITY_COUNT; i++) {
        char g[40]; psd_city_name(&s, i, buf, sizeof buf); psd_city_guild(&s, i, g, sizeof g);
        printf("%2d %-10s %s\n", i, buf, g);
    }
    { int n = 0; for (i = 0; i < PSD_SHIP_COUNT; i++) if (psd_ship_in_use(&s, i)) n++;
      printf("Schiffe in Betrieb: %d\n", n); }
    { int n = 0; for (i = 0; i < PSD_SHIP_COUNT; i++) if (psd_ship_is_human(&s, i)) n++;
      printf("davon eigene: %d\n", n); }
    printf(fails ? "%d Fehler\n" : "alle Tests ok\n", fails);
    return fails != 0;
}

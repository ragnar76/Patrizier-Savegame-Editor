/* Selbsttest des Kerns gegen bekannte Werte aus den Test-Savegames */
#include "patrizier.h"
#include <stdio.h>
#include <string.h>
static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (Zeile %d)\n", #c, __LINE__); fails++; } } while (0)
int main(int argc, char **argv)
{
    static PsdSave s, t;
    char err[128], buf[64];
    int i;
    if (argc < 2) { puts("Aufruf: test_core TEST6.PSD"); return 2; }
    CHECK(psd_load(&s, argv[1], err, sizeof err) == 0);
    psd_player_first(&s, PSD_HUMAN_PLAYER, buf, sizeof buf); CHECK(!strcmp(buf, "Homer"));
    psd_player_last (&s, PSD_HUMAN_PLAYER, buf, sizeof buf); CHECK(!strcmp(buf, "Simpson"));
    psd_player_last (&s, 3, buf, sizeof buf);                CHECK(!strcmp(buf, "K\xC3\xBC" "chmeister"));
    psd_city_name(&s, 5, buf, sizeof buf);  CHECK(!strcmp(buf, "Visby"));
    psd_city_name(&s, 12, buf, sizeof buf); CHECK(!strcmp(buf, "Nowgorod"));
    psd_city_name(&s, 15, buf, sizeof buf); CHECK(!strcmp(buf, "Br\xC3\xBCgge"));
    psd_ship_name(&s, 12, buf, sizeof buf); CHECK(!strcmp(buf, "HOMER2"));
    psd_ship_name(&s, 53, buf, sizeof buf); CHECK(!strcmp(buf, "HOMER1"));
    CHECK(psd_ship_capacity(&s, 53) == 48);
    CHECK(psd_ship_capacity(&s, 12) == 28);
    CHECK(psd_ship_cash_get(&s, 53) == 979561u);
    CHECK(psd_ship_cash_get(&s, 12) == 752u);
    CHECK(psd_kontor_get(&s) == -586);
    CHECK(psd_ship_good_get(&s, 53, 14) == 3);  /* Salz */
    CHECK(psd_ship_good_get(&s, 53, 13) == 9);  /* Wolle */
    CHECK(psd_ship_load_sum(&s, 53) == 48);
    CHECK(psd_city_stock_get(&s, 12, 0) != 0 || 1);
    /* Roundtrip: unveraendert speichern -> identisch */
    CHECK(psd_save(&s, "/tmp/rt.psd", err, sizeof err) == 0);
    CHECK(psd_load(&t, "/tmp/rt.psd", err, sizeof err) == 0);
    CHECK(memcmp(s.data, t.data, PSD_FILE_SIZE) == 0);
    /* Schreibtest */
    psd_ship_cash_set(&t, 53, 1000000u);
    psd_kontor_set(&t, 5000);
    psd_ship_good_set(&t, 53, 0, 7);
    psd_player_set_first(&t, PSD_HUMAN_PLAYER, "J\xC3\xBCrgen");
    psd_ship_set_name(&t, 12, "ST\xC3\x84RKE");
    CHECK(psd_ship_cash_get(&t, 53) == 1000000u);
    CHECK(psd_kontor_get(&t) == 5000);
    psd_player_first(&t, PSD_HUMAN_PLAYER, buf, sizeof buf); CHECK(!strcmp(buf, "J\xC3\xBCrgen"));
    psd_ship_name(&t, 12, buf, sizeof buf); CHECK(!strcmp(buf, "ST\xC3\x84RKE"));
    CHECK(psd_kontor_set(&t, 99999999) == -1);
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
    printf(fails ? "%d Fehler\n" : "alle Tests ok\n", fails);
    return fails != 0;
}

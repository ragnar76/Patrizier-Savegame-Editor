/*
 * patrizier.h - Savegame-Kern fuer "Die Patrizier" (Atari ST, *.PSD)
 *
 * Reines C89/C99 ohne GUI-Abhaengigkeit. Alle Zugriffe erfolgen ueber
 * explizite Byte-Zugriffe (Big-Endian), nie ueber Struct-Overlays. Das
 * Modul laeuft damit unveraendert auf dem 68000 (Atari) und auf Linux.
 *
 * Nur Offsets, die durch Savegame-Vergleiche bestaetigt wurden, sind als
 * "gesichert" markiert; Vermutungen sind als solche gekennzeichnet.
 */
#ifndef PATRIZIER_H
#define PATRIZIER_H

#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Dateiaufbau                                                         */
/* ------------------------------------------------------------------ */

#define PSD_FILE_SIZE      28962u   /* feste Dateigroesse                  */

/* Haendler/Spieler: 12 Records a 44 Bytes, der Mensch ist der letzte   */
#define PSD_PLAYER_BASE    0x36u    /* Vornamen-Laengenbyte Spieler 0      */
#define PSD_PLAYER_STRIDE  44u
#define PSD_PLAYER_COUNT   12
#define PSD_HUMAN_PLAYER   11       /* Index des menschlichen Spielers     */
#define PSD_PLAYER_LAST    12u      /* Nachname liegt 12 Bytes nach Vorname*/
#define PSD_PLAYER_NAMEBUF 12u      /* Laengenbyte + bis zu 11 Zeichen     */

/* Kontor-Guthaben: 32 Bit, Big-Endian, MIT Vorzeichen (kann negativ sein) */
#define PSD_KONTOR_OFF     0x238u

/* Staedte: 16 Records a 424 Bytes */
#define PSD_CITY_BASE      0x246u
#define PSD_CITY_STRIDE    0x1A8u
#define PSD_CITY_COUNT     16
#define PSD_CITY_NAMEBUF   20u      /* Stadtname (Pascal-String)           */
#define PSD_CITY_GUILD_OFF 0x14u    /* Gildenname (Pascal-String)          */
#define PSD_CITY_STOCK_OFF 0x42u    /* 18 Woerter Warenlager der Stadt     */
#define PSD_CITY_KONTOR_OFF 0x148u  /* 18 Woerter Kontorlager des Spielers
                                       in dieser Stadt (bestaetigt mit
                                       K0..K2.PSD: Ware vom Schiff ins
                                       Kontor in Luebeck eingelagert)     */
#define PSD_KONTOR_HINT    25000    /* Kaufdialog rechnet 25000 - Bestand;
                                       ob das die Kontorgrenze ist, ist
                                       noch nicht bestaetigt              */

/* Schiffe: 200 Records a 90 Bytes */
#define PSD_SHIP_BASE      0x1CC8u
#define PSD_SHIP_STRIDE    90u
#define PSD_SHIP_COUNT     200
#define PSD_SHIP_NAMEBUF   18u      /* Laengenbyte + 17 Zeichen            */
#define PSD_SHIP_MAXNAME   16       /* davon nutzen wir sicherheitshalber 16 */
/*
 * Hinweis: Laut Spielcode beginnt ein Schiffs-Record 2 Bytes VOR dem
 * Namen (Basis 0x1CC6 + i*90). Die Offsets hier zaehlen ab dem Namen,
 * im Disassembly sind sie also um 2 groesser.
 */
#define PSD_SHIP_CREW_OFF  0x18u    /* Besatzung (aus Laderaum-Formel)     */
#define PSD_SHIP_CREWREF_OFF 0x1Au  /* /8 = Mindestbesatzung (Formel)      */
#define PSD_SHIP_OWNER_OFF 2u       /* Besitzer: Wort 2 Bytes VOR dem Namen,
                                       Spielerindex + 1, 0 = kein Haendler
                                       (bestaetigt mit START..PEVE.PSD)   */
#define PSD_SHIP_COND_OFF  0x1Cu    /* Zustand? (Vermutung)                */
#define PSD_SHIP_CAP_OFF   0x1Eu    /* Kapazitaet in Last (gesichert)      */
#define PSD_SHIP_RSV_OFF   0x20u    /* belegt Laderaum, Bedeutung unklar   */
#define PSD_SHIP_EXTRA_OFF 0x32u    /* 19. Laderaum-Wort, Bedeutung unklar */
#define PSD_SHIP_LOC_OFF   0x26u    /* Standort, Stadtindex 0..15          */
#define PSD_SHIP_DEST_OFF  0x28u    /* Ziel, Stadtindex 0..15              */
#define PSD_SHIP_CASH_OFF  0x2Eu    /* Bargeld, 32 Bit MIT Vorzeichen      */
#define PSD_SHIP_GOODS_OFF 0x34u    /* 18 Woerter Ladung (gesichert)       */

#define PSD_GOODS_COUNT    18

/* Das Spiel rechnet mit allen 16-Bit-Feldern vorzeichenbehaftet
 * (mulsw/cmpw/asrw). Werte ueber 32767 waeren fuer das Spiel negativ. */
#define PSD_WORD_MAX       32767

/* Geld rechnet das Spiel als 32 Bit mit Vorzeichen (cmpl, Division in
 * 0x3e720). Schiffsgeld kann negativ werden (z. B. Heuer ohne Deckung).
 *
 * Grenzen fuer die Eingabe in der Oberflaeche. Liegt ein geladener Wert
 * darueber, erweitert die Oberflaeche den Bereich bis zu diesem Wert.
 *
 * Bargeld an Bord: Der Kaufdialog (0xd3e0) rechnet die Hoechstmenge als
 * Bargeld / Preis und speichert davon nur die unteren 16 Bit mit
 * Vorzeichen. Ab Bargeld > 32767 * Preis wird die Menge negativ und der
 * Kauf ist gesperrt (beobachtet: 9999957 Bargeld, Pelze zu ~280 in
 * Nowgorod). 300000 bleibt fuer alle Waren ab Preis 10 unter der Grenze. */
#define PSD_CASH_UI_MAX    300000L
#define PSD_BUY_QTY_MAX    32767L   /* Bargeld / Preis darf das nicht uebersteigen */
#define PSD_KONTOR_UI_MIN  (-9999999L)
#define PSD_KONTOR_UI_MAX  9999999L

typedef struct {
    uint8_t data[PSD_FILE_SIZE];
} PsdSave;

/* Warennamen in Menuereihenfolge (Index = Position im Warenarray) */
extern const char *const psd_good_names[PSD_GOODS_COUNT];

/* ------------------------------------------------------------------ */
/* Datei laden / speichern                                             */
/* ------------------------------------------------------------------ */

/* 0 = ok, sonst Fehlertext in err (err darf NULL sein) */
int psd_load(PsdSave *s, const char *path, char *err, size_t errlen);
int psd_save(const PsdSave *s, const char *path, char *err, size_t errlen);

/* psd_save schreibt zuerst "<path>.tmp" und benennt die Datei erst nach
 * erfolgreichem Schreiben um. Ein Fehler zerstoert so nie den alten Stand. */

/* Legt "<path>.bak" an, falls dieses noch nicht existiert. Die .bak haelt
 * also bewusst den Originalzustand vor der ersten Bearbeitung fest.
 * 0 = ok/vorhanden */
int psd_make_backup(const char *path);

/* ------------------------------------------------------------------ */
/* Primitive (Big-Endian)                                              */
/* ------------------------------------------------------------------ */

uint16_t psd_get16(const PsdSave *s, size_t off);
uint32_t psd_get32(const PsdSave *s, size_t off);
void     psd_put16(PsdSave *s, size_t off, uint16_t v);
void     psd_put32(PsdSave *s, size_t off, uint32_t v);

/* ------------------------------------------------------------------ */
/* Strings (Pascal-Strings im Atari-ST-Zeichensatz, Ausgabe als UTF-8) */
/* ------------------------------------------------------------------ */

void psd_pstr_get(const PsdSave *s, size_t off, size_t bufsize,
                  char *out, size_t outsz);
/* Schreibt Laengenbyte + Zeichen und fuellt den Rest des Puffers mit 0.
 * Kuerzt auf maxchars bzw. bufsize-1 Zeichen. Zeichen, die es im
 * Atari-Zeichensatz nicht gibt, werden zu '?'. Rueckgabe: Anzahl dieser
 * ersetzten Zeichen (0 = alles exakt uebernommen). */
int psd_pstr_set(PsdSave *s, size_t off, size_t bufsize, size_t maxchars,
                 const char *utf8);

/* ------------------------------------------------------------------ */
/* Spieler                                                             */
/* ------------------------------------------------------------------ */

void psd_player_first(const PsdSave *s, int idx, char *out, size_t outsz);
void psd_player_last (const PsdSave *s, int idx, char *out, size_t outsz);
/* Rueckgabe wie psd_pstr_set: Anzahl ersetzter Zeichen */
int  psd_player_set_first(PsdSave *s, int idx, const char *utf8);
int  psd_player_set_last (PsdSave *s, int idx, const char *utf8);

int32_t psd_kontor_get(const PsdSave *s);
void    psd_kontor_set(PsdSave *s, int32_t v);   /* ganzer int32-Bereich */

/* ------------------------------------------------------------------ */
/* Staedte                                                             */
/* ------------------------------------------------------------------ */

void     psd_city_name (const PsdSave *s, int city, char *out, size_t outsz);
void     psd_city_guild(const PsdSave *s, int city, char *out, size_t outsz);
uint16_t psd_city_stock_get(const PsdSave *s, int city, int good);
int      psd_city_stock_set(PsdSave *s, int city, int good, uint16_t v); /* 0 ok, -1 > PSD_WORD_MAX */
uint16_t psd_kontor_stock_get(const PsdSave *s, int city, int good);
int      psd_kontor_stock_set(PsdSave *s, int city, int good, uint16_t v); /* 0 ok, -1 > PSD_WORD_MAX */

/* ------------------------------------------------------------------ */
/* Schiffe                                                             */
/* ------------------------------------------------------------------ */

void     psd_ship_name(const PsdSave *s, int ship, char *out, size_t outsz);
int      psd_ship_set_name(PsdSave *s, int ship, const char *utf8); /* ersetzte Zeichen */
int      psd_ship_in_use(const PsdSave *s, int ship); /* Kapazitaet > 0 */
/* Besitzer als Spielerindex 0..PSD_PLAYER_COUNT-1, -1 = keiner/unbekannt */
int      psd_ship_owner(const PsdSave *s, int ship);
/* In Betrieb und im Besitz des menschlichen Spielers */
int      psd_ship_is_human(const PsdSave *s, int ship);

uint16_t psd_ship_capacity(const PsdSave *s, int ship);
void     psd_ship_set_capacity(PsdSave *s, int ship, uint16_t v);
uint16_t psd_ship_condition(const PsdSave *s, int ship);
void     psd_ship_set_condition(PsdSave *s, int ship, uint16_t v);
uint16_t psd_ship_location(const PsdSave *s, int ship);
uint16_t psd_ship_destination(const PsdSave *s, int ship);

int32_t  psd_ship_cash_get(const PsdSave *s, int ship);
void     psd_ship_cash_set(PsdSave *s, int ship, int32_t v);

uint16_t psd_ship_good_get(const PsdSave *s, int ship, int good);
int      psd_ship_good_set(PsdSave *s, int ship, int good, uint16_t v); /* 0 ok, -1 > PSD_WORD_MAX */
uint32_t psd_ship_load_sum(const PsdSave *s, int ship);   /* nur 18 Waren */

/*
 * Laderaum genau so, wie das Spiel ihn berechnet (Routine 0x3b222):
 *   frei = Kapazitaet - Wort(+0x20) - Besatzungszuschlag
 *          - Wort(+0x32) - Summe der 18 Waren
 *   Besatzungszuschlag = (Besatzung - Wort(+0x1A)/8) / 8 + 1, falls > 0
 * Alle Rechnungen in 16 Bit mit Vorzeichen, wie im Spiel.
 */
typedef struct {
    int capacity;    /* +0x1E */
    int reserved;    /* +0x20 */
    int crew_extra;  /* Besatzungszuschlag */
    int extra;       /* +0x32 */
    int goods;       /* Summe der 18 Waren */
    int free_raw;    /* frei, ohne Begrenzung (negativ = ueberladen) */
    int free_space;  /* frei, wie im Spiel auf >= 0 begrenzt */
} PsdShipSpace;

void psd_ship_space(const PsdSave *s, int ship, PsdShipSpace *out);
int  psd_ship_free_space(const PsdSave *s, int ship);

#endif /* PATRIZIER_H */



ich möchte einen savegame editor für das spiel "Die Patrizier" vom Atari ST entwickeln. Ich habe das Spiel kurz angespielt und ein savegame erzeugt. der editor soll zunächst, weil ich nativ mit linux arbeite, unter linux mit gtk laufen und später für den atari portiert werden. soll ich das savegane hier hochladen oder einen hexdump?

Am besten lädst du das Savegame direkt als Datei hoch. Ein Hexdump kann bei der Übertragung Fehler enthalten und ich kann die Binärdatei dann selbst mit Python analysieren (Struktur, Strings, 16-/32-Bit-Werte, Big-Endian wie beim 68000 usw.).

Damit wir die Struktur schnell entschlüsseln können, wäre Folgendes sehr hilfreich:

    Mehrere Savegames mit gezielten Änderungen. Das ist die effektivste Methode für Reverse Engineering. Zum Beispiel:
        Savegame A: direkt nach Spielstart
        Savegame B: nach dem Kauf von 1 Fass Bier (oder einer anderen einzelnen Ware)
        Savegame C: nach einem weiteren Tag/Zug

    Ich kann dann per Diff sehen, welche Bytes sich ändern, und so Geld, Waren, Datum usw. lokalisieren.
    Notiere dir die sichtbaren Werte zum jeweiligen Savegame, z. B. Bargeld, Spielername, Datum, Heimatstadt, Schiffe, Warenbestand. Nach diesen Zahlen (als 16-/32-Bit Big-Endian) suche ich dann in der Datei.
    Dateiinfos: Dateiname und Größe (die lade ich ja mit hoch), und ob das Spiel in einem Emulator (Hatari?) oder auf echter Hardware lief. Falls Hatari: Savegames liegen dann im GEMDOS-Ordner bzw. Disk-Image. Mit mtools oder ähnlichem kommst du an die Datei.

Zur Planung des Editors noch ein paar Hinweise:

    Portierbarkeit auf den Atari: Wenn du die Kernlogik (Laden, Parsen, Schreiben des Savegames) in reinem C ohne GTK-Abhängigkeit schreibst und die GUI davon trennst, kannst du später die GEM-Oberfläche (z. B. mit GEM-AES/VDI oder einer Bibliothek wie Gemlib/Mintlib) dran hängen. Der 68000 ist Big-Endian, daher am besten Structs nicht direkt per fread überstülpen, sondern Felder explizit mit Byte-Zugriffen lesen. Das funktioniert dann auf beiden Plattformen identisch.
    Prüfsummen: Manche Spiele speichern eine Checksumme im Savegame. Das erkennen wir, wenn sich beim Diff mehr Bytes ändern als erwartet.
    Spielversion: Falls es mehrere Versionen gibt (deutsch/englisch, Patch-Stände), sag mir bitte, welche du hast, da sich das Layout unterscheiden kann.

Lade also gern die erste Datei hoch, am besten gleich mit ein oder zwei Varianten, und schreib dazu, welche Werte du im Spiel gesehen hast.
CLAUDE.PSD

das ist das savegame. ich erzeuge noch eins

Ich habe CLAUDE.PSD (28.962 Bytes) analysiert. Es ist unkomprimiert und ohne erkennbaren Container oder Header-Magic, das ist gut für uns.

Formatmerkmale

    Zahlen sind 16-/32-Bit Big-Endian, wie beim 68000 zu erwarten.
    Strings liegen im Atari-ST-Zeichensatz (0x81 = ü, 0x94 = ö).
    Strings sind Pascal-Strings: ein Längenbyte, dann die Zeichen, in festen Puffern. Der Rest des Puffers wird nicht gelöscht. Deshalb findet man Reste wie Homer_h kei oder HOMER2_ier in Vis. Beim Schreiben müssen wir daher Längenbyte setzen und den Puffer sauber auffüllen.

Grobe Struktur
Offset	Inhalt
0x00	Kopf mit mehreren 16-Bit-Werten (001d 0013 002c 0030 0033 …), vermutlich Datum, Zähler und Einstellungen
0x36	12 Händler-Records à 44 Bytes (11 KI-Händler von Johann Wullenwever bis Ludolph König, dann du als „Homer Simpson“). Jeder Record hat Vor- und Nachname, eine laufende Nummer und Flags
0x246	16 Städte à 424 Bytes (0x1A8): Lübeck, Danzig, Rostock, Bremen, Riga, Visby, Stettin, Hamburg, Tönsberg, Bergen, Malmö, London, Nowgorod, Ystad, Stockholm, Brügge. Jeder Record enthält Stadtname und Gildenname, dahinter vermutlich Preise, Bestände und Bevölkerung
0x1CC8	ca. 200 Schiffe à 90 Bytes (0x5A), von PEGASUS bis ST. PAUL. Dein Schiff „HOMER2“ ist Nr. 12
ab 0x6318	Weitere Tabelle mit 24-Byte-Records (ff6c 016c 7530 0006 …, laufende IDs), vermutlich Aufträge, Handelsrouten oder Ähnliches

Zahlenwerte wie Geld und Waren kann ich noch nicht zuordnen, weil mir dafür deine sichtbaren Spielwerte fehlen. Ebenso wenig kann ich sagen, ob es eine Prüfsumme gibt.

Was ich jetzt brauche

    Für CLAUDE.PSD: Bargeld, Datum, Heimatstadt und, falls vorhanden, Rang, Warenbestand, Schiffsdaten (Ladung, Mannschaft, Kanonen).
    Das zweite Savegame mit genau einer Änderung gegenüber dem ersten, z. B. nur 1 Fass Bier gekauft oder nur einen Tag weitergespielt. Beschreib mir bitte, was du getan hast.

Mit dem Diff der beiden Dateien und den Zahlen kann ich Geld, Datum und Waren sehr schnell finden. Dann bauen wir zuerst das reine C-Modul zum Laden und Speichern ohne GTK, damit es später auf dem Atari wiederverwendbar ist.

Spielername: Homer Simpson
Heimatstadt: Visby
Datum: 29. Juni 1355
Bargeld: 47 Taler
Schiffe: Homer1 und Homer2

ich erzeuge nun savegame 2

Mit deinen Werten konnte ich schon einiges zuordnen.

Datum

    Das Datum steckt als Wortpaar 00b4 054b, also Tag im Jahr 180 und Jahr 1355. Der 29. Juni 1355 ist genau der 180. Tag, das passt.
    Das Paar kommt in jedem Stadt-Record mehrfach vor, vermutlich als „zuletzt aktualisiert“-Stempel. Der Spielstand-Kopf 001d 0013 … enthält wohl ebenfalls Datumsteile (0x1d = 29), das klären wir mit dem zweiten Savegame.

Spieler und Schiffe

    Dein Spieler-Record liegt bei 0x21A, direkt nach dem KI-Händler Ludolph König. Er hat Vorname und Nachname als Pascal-Strings, danach das Wort „keine“ (vermutlich Titel oder Gildenrang).
    Die beiden Schiffe haben je einen 90-Byte-Record mit Namen HOMER2 (Nr. 12, Offset 0x2100) und HOMER1 (Nr. 53, Offset 0x2F6A). Die Reste ier in Vis und ge in Lübe im Namenspuffer zeigen, dass die Puffer nicht geleert werden.
    Heimatstadt Visby ist die 6. Stadt in der Liste, also Index 5. Eine Stelle mit Wert 5 gibt es im Spieler-Record (0005 bei 0x240), das ist aber noch nicht bestätigt.

Bargeld
Die 47 Taler habe ich noch nicht sicher gefunden. Als einfache Zahl taucht 47 mehrfach auf, unter anderem im Record von Homer2. Das kann auch eine Zufallsübereinstimmung sein. Wahrscheinlich ist das Geld in einer kleineren Einheit (Pfennig/Schilling) gespeichert oder anders kodiert. Das lässt sich über den Diff eindeutig klären.

Vorschlag für Savegame 2
Kauf oder verkaufe nur eine Ware (z. B. 1 Fass Bier) und notiere dir den Kontostand davor und danach. Das Datum lässt du am besten unverändert. Dann sehe ich im Diff die Bargeldstelle, den Warenbestand beim Schiff und beim Händler sowie eventuelle Prüfsummen.
CLAUDE2.PSD

okay, hier ist die 2. datei. es ist nun der 30. Juni 1355 und ich habe 1 sack salz gekauft und habe nun 4 taler

Der Diff ist aufschlussreich. Das Bargeld habe ich mit hoher Wahrscheinlichkeit gefunden, bei einigem anderen bin ich noch unsicher.

Gesichert

    Beide Dateien haben exakt dieselbe Länge (28.962 Bytes), das Format hat also feste Größe und ist leicht zu schreiben.
    Nur 275 Bytes unterscheiden sich. Der Kopf (0x00–0x35) ist unverändert, das aktuelle Datum steht also nicht dort.
    Wertpaar 47 → 4 bei 0x212E: ein 32-Bit-Big-Endian-Wert, 00 00 00 2F wurde zu 00 00 00 04. Das passt zu deinen Zahlen, und es ist die einzige solche Änderung in der Datei. Dann hätte der Sack Salz 43 Taler gekostet.
    Der Tageszähler liegt als Wortpaar 00b4 054b → 00b5 054b (Tag 180 → 181, Jahr 1355). Er steht direkt vor dem Bargeld bei 0x212A und außerdem im Visby-Record bei 0xB5F.

Wahrscheinlich, aber ungeklärt

    Die Stelle 0x212E liegt im 90-Byte-Record von „HOMER2“. Dass das Bargeld in einem Schiffs-Record liegt, überrascht mich. Entweder gehört der Wert zu einer anderen Struktur, oder meine Record-Grenzen stimmen dort nicht ganz.
    Das Wort bei 0x2150 hat sich von 0 → 1 geändert und könnte der Salzvorrat (1 Sack) im Laderaum sein. Das wäre Slot 15 eines Warenarrays ab 0x2132 (20 Wörter bis 0x2159).
    Einen globalen Datumswert habe ich noch nicht gefunden.
    Die Spielerrecords (Ludolph, Konrad, Homer) ändern sich an mehreren Stellen: ein 32-Bit-Wert (350.000 → ca. 800.000) und ein Index (9/10/11 → 197/198/199). Das wirkt wie Spielzustand oder Zufallswerte, nicht wie dein Bargeld.
    Die vielen weiteren Änderungen in Städten und KI-Schiffen sind Weltsimulation durch den Tageswechsel. Die ignorieren wir.

Test statt Raten
Ob es eine Prüfsumme gibt und ob 0x212E wirklich das Bargeld ist, zeigt ein einfacher Versuch. Setz das Geld auf 1000 Taler und lade den Stand im Spiel:
bash

python3 -c "
d=bytearray(open('CLAUDE2.PSD','rb').read())
d[0x212e:0x2132]=(1000).to_bytes(4,'big')
open('TEST.PSD','wb').write(d)"

Die Originale lässt du unberührt. Wichtig ist: Lässt sich TEST.PSD laden, und zeigt das Spiel 1000 Taler? Falls die Anzeige abweicht (z. B. 10, 100 oder 10000), kennen wir die Einheit. Falls das Spiel den Stand ablehnt, gibt es eine Prüfsumme, die ich dann suche.

Gib mir bitte das Ergebnis, am besten mit einem Hinweis, wie viel Salz im Laderaum von Homer2 und Homer1 liegt. Danach lege ich die Datenstruktur des C-Moduls fest.

okay, das hat funktioniert und ich kann das mit dem geld auch ein bisschen aufdröseln:

    jedes schiff hat einen eigenen bargeldbestand
    es ist möglich geld im kontor einer stadt abzulegen

so habe ich grade mit den 1000 talern folgendes gemacht:

    schiff homer2 zur inspektion gegeben was 4 taler gegostet hat
    990 taler im kontor abgelegt

es verbleiben also auf dem schiff 6 taler

Das passt gut zu meinem Befund: Das Bargeld liegt pro Schiff im Schiffs-Record (Offset +0x2E, 32 Bit Big-Endian) und nicht in einem globalen Spielerfeld. Das erklärt, warum ich es in einem Record gefunden habe, der zu „HOMER2“ gehört.

Das passt auch zu Homer1. Dort steht bei +0x2E der Wert 0x00000347, also 839. Falls du auf Homer1 tatsächlich 839 Taler hattest, ist die Zuordnung bestätigt. Sag mir kurz, ob das stimmt.

Deine Rechnung geht auf: 1000 − 4 (Inspektion) − 990 (Kontor) = 6 Taler auf Homer2.

Was ich als Nächstes brauche
Speichere genau diesen Zustand als neuen Spielstand und lade ihn hoch, am besten als CLAUDE3.PSD. Dazu bitte zwei Angaben:

    In welcher Stadt hast du die 990 Taler abgelegt? Wahrscheinlich Visby, aber bitte bestätige das.
    Hat sich zwischen dem Test mit 1000 Talern und dem neuen Speichern sonst etwas verändert? Ein neuer Tag, ein Kauf, eine Reise, irgendetwas?

Ich erzeuge dann aus CLAUDE2.PSD mit 1000 Talern bei 0x212E wieder die Testdatei und vergleiche sie mit dem neuen Stand. Ich erwarte drei Stellen:

    Homer2-Bargeld: 1000 → 6 bei 0x212E.
    Kontor-Guthaben: 990 bei Visby. Vermutlich steckt das im Stadt-Record (0x1A8 Bytes pro Stadt) oder in einer eigenen Tabelle für die Kontore.
    Ein Feld für die Inspektion des Schiffs (z. B. Zustand oder Datum der letzten Inspektion), das ich dann auch dokumentieren kann.

Damit hätten wir die wichtigsten Geldwerte (Schiffe und Kontore) für den Editor. Danach kommen Warenbestände und Schiffsdaten dran.
TEST2.PSD

ich habe vergessen die savegame hochzuladen

Der Diff zwischen deinem Test (1000 Taler) und TEST2.PSD ist sehr sauber. Es haben sich nur 5 Bytes an 3 Stellen geändert:
Offset	Alt → Neu	Bedeutung
0x2130–0x2131	1000 → 6	Bargeld Homer2. Damit ist das Feld bei 0x212E bestätigt (Rest bleibt 0).
0x023A–0x023B	0 → 990 (0x03DE)	Kontor-Guthaben, ein 16-Bit-Wert
0x0AA1	6 → 7	Zähler im Visby-Record, Bedeutung unklar

Die Zuordnung von Homer1 (839 Taler bei +0x2E) lässt sich damit ebenfalls plausibel annehmen. Bestätige das bitte noch kurz.

Zum Kontor-Guthaben

    Der Wert liegt direkt hinter deinem Spieler-Record, vor dem ersten Stadt-Record (Lübeck beginnt bei 0x246). Dort steht ein kleiner Block aus 16-Bit-Wörtern: 0x236 = 9, 0x23A = 990, 0x23C = 12, 0x242 = 5, die letzte vermutlich deine Heimatstadt Visby (Index 5).
    Bei 0x23A liegt das Wort Nr. 5 ab 0x230. Das wäre passend, wenn es ein Array mit einem Guthaben pro Stadt gibt und Visby der Index 5 ist. Es könnte aber auch einfach „Kontor-Guthaben“ ohne Stadtbezug sein. Das kann ich aus einem einzigen Wert nicht sagen.
    Mit 16 Bit sind maximal 65.535 Taler im Kontor möglich, falls der Wert nicht skaliert ist. Das Schiffs-Bargeld hat 32 Bit.

Zur Inspektion
Außer dem Bargeld hat sich am Schiff Homer2 nichts verändert. Die 4 Taler waren also nur Kosten, und der Zustand war entweder schon perfekt oder wird anderswo gespeichert.

Nächster Test
Um zu klären, ob 0x23A pro Stadt gilt, brauche ich einen Stand mit Kontor-Guthaben in einer zweiten Stadt, zum Beispiel 50 Taler in Lübeck, während in Visby weiterhin 990 liegen. Alternativ reicht es, wenn du in Visby etwas abhebst oder einzahlst und mir die genauen Beträge nennst. Das zeigt aber nicht, ob es mehrere Kontore gibt.

Wenn dir das zu aufwendig ist, können wir auch mit dem Gesicherten anfangen. Dann schreibe ich das C-Modul schon jetzt mit Bargeld pro Schiff und Kontor-Guthaben, und die Warenbestände und Schiffsdaten kommen später als weitere Testrunden dazu.
TEST3.PSD

okay

    das schiff homer2 liegt bis zum 30. juli 1355 auf reede
    das schiff homer1 ist in nowgorod angekommen und hat 2012 taler an board
        es ist erst möglich geld im kontor abzulegen nachdem es gegründet wurde
        neubau für 100 last ist gekauft

Die Differenz zwischen TEST2.PSD und TEST3.PSD ist wegen der vergangenen Spielzeit groß (870 Bytes). Städte und KI-Schiffe sind reine Weltsimulation und für den Editor uninteressant. Die relevanten Stellen sind schnell gefunden.

Bestätigt

    Homer1-Bargeld: bei 0x2F9A steht jetzt 07 DC, das sind 2012. Vorher stand dort 839 (03 47). Die Schiffs-Records enthalten also bei +0x2E ein 32-Bit-Bargeld, bei beiden Schiffen.
    Homer2 liegt bis zum 30. Juli auf Reede. Bei +0x2A ändert sich der Tag von 181 auf 211 (00D3), und der 30. Juli ist der 211. Tag des Jahres. Das Wortpaar „Tag, Jahr“ bei +0x2A/+0x2C ist also kein „aktuelles Datum“, sondern der Zeitpunkt, bis zu dem das Schiff beschäftigt ist (Ankunft oder Reede-Ende).
    Homer1 bestätigt das: In Savegame 1 stand dort der Tag 208 (27. Juli) bei Ziel 12. Das war die Reise nach Nowgorod, Index 12 in der Städteliste. Jetzt, nach der Ankunft, steht Standort 12.

Daraus ergibt sich die vorläufige Schiffs-Record-Struktur (90 Bytes):
Offset	Größe	Bedeutung
+0x00	Pascal-String (18 Bytes)	Name
+0x26	16 Bit	Standort (Stadtindex 0–15)
+0x28	16 Bit	Ziel (Stadtindex)
+0x2A / +0x2C	16 + 16 Bit	Tag im Jahr und Jahr, bis wann das Schiff unterwegs bzw. auf Reede ist
+0x2E	32 Bit	Bargeld
+0x32 …		Warenbestand (noch nicht verifiziert)

Neubau
Der Neubau ist nicht in der Schiffstabelle, sondern in der 24-Byte-Tabelle ab 0x6316. Dort waren alle Slots Platzhalter (ff6c …). Der erste Slot enthält jetzt: Tag 238 / Jahr 1355 (vermutlich Fertigstellung am 26. August), Stadt 12 (Nowgorod) zweimal und 100 (0x64) Last. Das ist eine Auftragstabelle für Neubauten und wohl auch für Handelsaufträge, denn die Anzahl der Slots passt zu einer Warteschlange.

Kontor
Das Kontor-Guthaben bei 0x23A ist von 990 auf 874 gesunken. Du hast nichts abgehoben, die Differenz beträgt 116. Das könnte eine tägliche Gebühr sein (etwa 4 Taler pro Tag über rund 29 Tage). Das ist reine Vermutung. Nowgorod-Kontor gibt es offenbar noch nicht, daher war dort keine Einzahlung möglich.

Noch unklar

    Welche Felder bei +0x13 (Homer2: 52 → 2 → 6) und im Warenbereich was bedeuten.
    Ob das Kontor-Guthaben bei 0x23A nur für Visby gilt oder einen einzelnen Spieler-Wert darstellt. Ein Wortarray mit Stride 2 ab 0x230 scheidet für Nowgorod (Index 12) aus, weil es hinter 0x246 in den Lübeck-Record laufen würde.

Nächster Schritt
Gründe bitte das Kontor in Nowgorod und lege dort einen genau bekannten Betrag ab, z. B. 500 Taler von Homer1. Notiere dir Datum, Betrag und was das Kontor gekostet hat. Dann sehe ich, ob das Guthaben pro Stadt an einer anderen Stelle liegt. Zusätzlich hilft es, wenn du mir sagst, welches Datum im Spiel gerade ist.

    Welche Felder bei +0x13 (Homer2: 52 → 2 → 6) und im Warenbereich was bedeuten.

das schiff homer1 war mit 48 last salz beladen. das habe ich in nowgorod verkauft. davon den kontorkauf bezahlt und reede ist da auch noch drin 3 oder 4 taler

Das hilft sehr. Zusammen mit den Savegames ergibt sich:

Salz-Slot bestätigt

    Homer1: Das Wort bei +0x50 steht in Savegame 1, 2 und TEST2 auf 0x30 = 48, in TEST3 auf 0. Das passt zu den 48 Last Salz, die du in Nowgorod verkauft hast.
    Homer2: Dasselbe Wort ging von 0 auf 1, als du den Sack Salz gekauft hast.
    Die Ladung ist also ein Array aus 16-Bit-Wörtern, Salz liegt bei +0x50. Die Einheit ist die im Spiel angezeigte Menge. Beim Bearbeiten reicht es, die Zahl zu setzen (Maximum 65535). Du hast zwar „1 Sack“ geschrieben, im Record steht aber 1, nicht 1/10 Last o. Ä.

Homer1-Geld
2012 passt zur Rechnung: 839 + Salzverkauf − Kontorkauf − Reede. Dass die Beträge genau so im Record stehen, ist aber nur Plausibilität, nicht Nachweis.

Offene Felder im Schiffs-Record
Offset	Homer2	Homer1	Vermutung
+0x12	52 → 2 → 6	13 → 7	unbekannt, ändert sich ohne Bezug zur Ladung
+0x18	0	9	unbekannt
+0x1A	40	75	unbekannt, evtl. Besatzung oder Kapazität
+0x1C	100	99	evtl. Zustand in %
+0x1E	28	48	bei Homer1 gleich der Salzmenge, bei Homer2 aber 28. Das passt nicht zu „Gesamtladung“
+0x58	1	0	Flag oder Zähler

Aus den Zahlen allein lässt sich das nicht eindeutig zuordnen. Hilfreich wären die Werte, die das Spiel bei beiden Schiffen anzeigt: Kapazität (Last), Zustand, Besatzung/Seeleute, Kanonen, Geschwindigkeit und, falls vorhanden, Schiffstyp. Dann vergleiche ich sie mit den Wörtern oben.

Warenreihenfolge
Das Array enthält vermutlich alle Waren, aber ich kenne die Reihenfolge nicht. Der einfachste Test: Kauf auf Homer2 von jeder Ware eine unterschiedliche Menge (z. B. erste Ware im Menü 1, zweite 2, dritte 3 usw.) und speichere. Notier dir die Reihenfolge der Waren im Kaufmenü. Dann lese ich das ganze Array in einem Schritt aus.

wie kann ich das python kommando von oben auf das schiff homer1 anwenden um geld für einzelnen warenkäufe zu haben?

Homer1 beginnt bei Offset 0x2F6A, das Bargeld liegt bei +0x2E, also bei 0x2F98 (4 Bytes, Big-Endian). Ich habe es an TEST3.PSD geprüft, dort steht 000007dc = 2012. (Die 0x2F9A aus meiner letzten Nachricht waren nur die beiden Bytes, die sich geändert haben. Das Feld selbst beginnt zwei Bytes früher.)

Das Kommando für Homer1, 1000 Taler, auf Basis deines neuesten Stands:
bash

python3 -c "
d=bytearray(open('TEST3.PSD','rb').read())
d[0x2f98:0x2f9c]=(1000).to_bytes(4,'big')
open('TEST4.PSD','wb').write(d)"

Wenn du es für beide Schiffe und beliebige Beträge brauchst, ist ein kleines Skript bequemer. Es sucht das Schiff über den Namen und rechnet den Offset selbst aus:
bash

cat > setcash.py <<'EOF'
#!/usr/bin/env python3
import sys
# Aufruf: setcash.py EINGABE AUSGABE SCHIFFSNAME BETRAG
src, dst, name, amount = sys.argv[1], sys.argv[2], sys.argv[3].upper(), int(sys.argv[4])
d = bytearray(open(src, 'rb').read())
SHIPS, SIZE, COUNT = 0x1CC8, 90, 200
for i in range(COUNT):
    o = SHIPS + i * SIZE
    n = d[o + 1:o + 1 + d[o]].decode('latin-1').upper()
    if n == name:
        d[o + 0x2E:o + 0x32] = amount.to_bytes(4, 'big')
        open(dst, 'wb').write(d)
        print(f'{name}: Schiff {i}, Bargeld bei 0x{o+0x2E:X} auf {amount} gesetzt -> {dst}')
        break
else:
    sys.exit('Schiff nicht gefunden')
EOF
python3 setcash.py TEST3.PSD TEST4.PSD HOMER1 1000

Beachte beim Testen:

    Nimm als Eingabe immer den aktuellsten Stand, nicht einen älteren. Sonst überschreibst du Spielfortschritt.
    Bargeld liegt je Schiff separat. Willst du auf beiden Schiffen Geld, rufst du das Skript zweimal auf: erst TEST3.PSD → TEST4.PSD, dann TEST4.PSD → TEST5.PSD.
    Ein Schiff muss nicht im Hafen liegen, damit das Geld gelesen wird. Zum Kaufen ist es aber nötig, dass es in einer Stadt mit Markt ist (Homer1 liegt in Nowgorod, Homer2 auf Reede in Visby).

Wenn du auf Homer1 jeweils unterschiedliche Mengen jeder Ware kaufst, kannst du mir den Stand direkt für die Warenreihenfolge hochladen. Notiere dir dabei die Reihenfolge der Waren im Kaufmenü.
TEST5.PSD

statt der 1000 habe ich auf 1000000 erhöht und n+1 nummeriert bei 1 angefangen. wenn was nicht verfügbar war habe ich das übersprungen. die menge steht in den screenshots

Der Test war sehr ergiebig. Die Warenliste lässt sich nahezu eindeutig zuordnen.

Warenarray im Schiffs-Record
Ab +0x34 liegen 18 Wörter (16 Bit, Big-Endian), je eine Ware, in der Reihenfolge des Kaufmenüs. Das Muster 1, 2, 3, 0, 4, 0, 0, 5, 0, 0, 6, 7, 8, 9, 3, 0, 0, 0 passt exakt zu deinen Screenshots.
Index	Ware	Offset	Wert in TEST5
0	Getreide	+0x34	1
1	Fleisch	+0x36	2
2	Fisch	+0x38	3
3	Bier	+0x3A	0
4	Honig	+0x3C	4
5	Tuch	+0x3E	0
6	Geschirr	+0x40	0
7	Holz	+0x42	5
8	Wein	+0x44	0
9	Pfeffer	+0x46	0
10	Pelze	+0x48	6
11	Tran	+0x4A	7
12	Roheisen	+0x4C	8
13	Wolle	+0x4E	9
14	Salz	+0x50	3
15	Leder	+0x52	0
16	Hanf	+0x54	0
17	Pech	+0x56	0

Beim Salz hast du mit 3 statt 10 abgeschlossen. Das passt zu einer Kapazität von 48 Last: 1+2+…+9 = 45, plus 3 = 48. Das Wort bei +0x1E (= 48) wäre dann die Ladekapazität des Schiffs. Dazu passt, dass Homer1 in Savegame 1 genau 48 Last Salz geladen hatte. Bei Homer2 steht dort 28.

Bargeld
000f2bff = 994.303, was zur Anzeige im Screenshot passt (die führende „1“ ist der Rand des Geldbeutels). Das Feld ist ein echtes 32-Bit-Feld, die Anzeige sollte also bis in die Millionen funktionieren.

Warenbestand der Stadt
In deinen Screenshots steht neben „Stadt“ der Bestand von Nowgorod nach dem Kauf. Dieselbe Folge (2204, 12, 32, 0, 54, 0, 0, 474, …) liegt im Nowgorod-Record bei 0x1668, also Record-Beginn + 0x42, wieder als 18 Wörter in derselben Reihenfolge. Das heißt: Stadtlager = 18 Wörter bei Stadt-Record + 0x42. Die Preise stecken wohl direkt dahinter (die Änderungen bei 0x167D–0x1685), ich habe sie aber noch nicht zugeordnet. Das ist für den Editor aber nachrangig.

Fehlende Felder im Schiffs-Record

    +0x12, +0x18, +0x1A, +0x1C sind noch nicht bestimmt.
    Wenn du mir Screenshots der Schiffsinfo von Homer1 und Homer2 (Kapazität, Zustand, Besatzung, Kanonen, Typ) schickst, ordne ich sie zu.

Danach habe ich genug für das erste Modul: Bargeld, Waren pro Schiff, Kontor-Guthaben und Stadtlager. Das Kontor in Nowgorod bleibt als offener Punkt. Soll ich schon mit dem C-Modul und der GTK-Oberfläche beginnen und die Schiffsattribute nachziehen, sobald du die Screenshots hast?
TEST6.PSD

homer1

    kogge
    48 last kapzität
    keine kanonen
    9 mann besatzung

homer

    kraier
    28 last kapazität
    keine kanonen
    4 mann besatzung

speicher in novgorod für 14 von 100 last vermietet. 4 taler miete eingenommen

eintritt in eine nowgoroder gilde (st. peter)

Die Angaben passen zu den Daten. Dabei zeigt sich auch, dass ich beim Kontor-Guthaben vorher zu kurz gegriffen hatte.

Korrektur: Kontor-Guthaben ist 32 Bit, mit Vorzeichen
Bei 0x238 steht jetzt ff ff fd b6 statt 00 00 03 6a. Das ist 874 → −586. Das Guthaben ist also ein vorzeichenbehafteter 32-Bit-Wert bei 0x238 und kann negativ werden (Schulden). Das erklärt auch die frühere Änderung 990 → 874. Die Differenz von −1460 seit TEST5 kann ich mir mit der Miete von +4 nicht erklären. War das der Gildeneintritt, und was hat er gekostet?

Gilde
Das Wort bei 0x244 ist von 0000 auf 1000 gesprungen, also Bit 12. Nowgorod hat in der Städteliste Index 12. Wahrscheinlich ist das eine Bitmaske der Gildenmitgliedschaften, ein Bit pro Stadt. Bestätigt ist das erst, wenn du eine zweite Gilde betrittst (Visby wäre Bit 5, also 0020).

Speicher in Nowgorod
Im Nowgorod-Record hat sich bei 0x16E8 ein Wort von 0 auf 14 geändert. Das passt zu den 14 vermieteten Last. Die „100“ (Gesamtspeicher) hat sich nicht geändert und liegt vermutlich woanders oder ist konstant.

Schiffsattribute
Offset	Bedeutung	Beleg
+0x1E	Kapazität in Last	Homer1 48, Homer2 28. Bei den KI-Schiffen kommen 19–58 vor
+0x1C	wahrscheinlich Zustand in %	Homer2 100, Homer1 99, KI-Schiffe 77–101 (sinkt bei vielen Schiffen langsam)
+0x18	Besatzung?	Homer1 9 passt, bei Homer2 steht aber 0 statt 4
+0x1A	unbekannt	75 (Kogge), 40 (Kraier). Bei den KI-Schiffen immer etwa das 1,4–1,6-fache der Kapazität
+0x14	wohl Schiffsnummer	KI-Schiffe: laufende Zahlen 13–53, Homer2 hat 53, Homer1 0
+0x12	unbekannt	schwankt bei allen Schiffen, bei den KI-Schiffen sind es Werte von 1–53

Besatzung und Schiffstyp (Kogge/Kraier) kann ich damit noch nicht sauber zuordnen. Ein Typ-Feld habe ich nicht gefunden. Vermutlich ergibt sich der Typ aus Kapazität und +0x1A. Für den Editor genügt das zunächst: Kapazität und Zustand lassen sich bearbeiten, der Typ wird nur angezeigt.

Weitere Beobachtung
Homer1 hat jetzt 979.561 Taler, Homer2 752. Auch das Gilde-/Kontor-Ereignis hat also die Schiffskasse beeinflusst, oder du hast zwischendurch etwas gekauft/verkauft.

Stand für den Editor
Gesichert und editierbar:

    Bargeld pro Schiff (32 Bit, +0x2E)
    Waren pro Schiff (18 Wörter ab +0x34)
    Kapazität (+0x1E)
    Kontor-Guthaben (32 Bit signed, 0x238)
    Warenlager der Stadt (18 Wörter, Stadt-Record + 0x42)
    Spieler- und Schiffsnamen als Pascal-Strings

Offen sind Besatzung, Zustand, Typ, Gilden und Speicher. Reicht dir das als erste Ausbaustufe? Dann schreibe ich als Nächstes den C-Kern (laden, Felder lesen/schreiben, speichern) und darauf die GTK-Oberfläche.

das reicht erstmal. damit kann ich genügend werte ändern ohne lange warten zu müssen

Ich baue gerade den Editor: zuerst den GUI-unabhängigen C-Kern (patrizier.h ist fertig), danach die GTK-Oberfläche und einen Testlauf gegen deine Savegames. Als Nächstes kommt patrizier.c.

Der Spieler-Reiter zeigt Homer Simpson und das Kontor mit −586, also die richtigen Werte. Jetzt der Schiffe-Reiter:

Weiter

Der Editor ist fertig und läuft. Ich habe ihn unter einem virtuellen Display gegen deine TEST6.PSD getestet. Der Kern-Selbsttest läuft durch, und Laden, Bearbeiten und Speichern über die Oberfläche funktionieren. Gegen das echte Spiel habe ich nichts getestet, das musst du selbst prüfen.

Bauen und starten (psdedit.zip entpacken)
bash

sudo apt install libgtk-3-dev build-essential   # falls noch nicht vorhanden
make
./psdedit CLAUDE.PSD          # oder ohne Argument und über „Öffnen…“
make test SAVE=TEST6.PSD      # Selbsttest des Kerns

Aufbau

    patrizier.h und patrizier.c sind der Kern in reinem C ohne GUI. Alle Zugriffe laufen über Byte-Zugriffe in Big-Endian, nichts wird als Struct über die Datei gelegt. Die Zeichensatz-Umwandlung (Atari ST ↔ UTF-8) ist an einer Stelle gekapselt. Für den Atari-Port ersetzt du nur main_gtk.c durch eine GEM-Oberfläche.
    main_gtk.c ist die GTK3-Oberfläche mit den Reitern Spieler, Schiffe und Städte.
    test_core.c prüft den Kern gegen deine bekannten Werte (Homer1 979.561 Taler, Kontor −586 usw.).

Was sich bearbeiten lässt

    Spieler: Vor- und Nachname (bis 11 Zeichen) und das Kontor-Guthaben, auch negativ.
    Schiffe: Name, Bargeld, Kapazität, Zustand und alle 18 Warenmengen. Das Fenster zeigt die Summe und warnt, wenn die Ladung die Kapazität übersteigt.
    Städte: das Warenlager aller 16 Städte.

Was du wissen solltest

    Beim Speichern entsteht automatisch eine .bak-Kopie der Originaldatei, aber nur beim ersten Mal. Arbeite trotzdem zuerst mit Kopien.
    Die Obergrenze für Bargeld und Kontor habe ich auf 9.999.999 gesetzt, weil ich nicht weiß, wie das Spiel größere Zahlen anzeigt. 1.000.000 hat bei dir funktioniert.
    „Zustand“ ist mit dem Zusatz „ungeprüft“ beschriftet, weil das Feld nur vermutet ist.
    Die Schiffsliste zeigt alle Schiffe in Betrieb, auch die der KI-Händler. Einen Besitzer-Eintrag habe ich noch nicht gefunden. Such deine Schiffe am Namen oder Standort.
    Bei dem Klicktest habe ich versehentlich bei HOMER2 die Kapazität auf 5 gesetzt. Das betraf nur die Testkopie in /tmp, deine Uploads sind unverändert.
    Der Editor erwartet exakt 28.962 Bytes mit Lübeck als Stadt 0, sonst lehnt er die Datei ab.

Nicht enthalten sind Gilden, Speicher und Besatzung, weil die Felder noch nicht gesichert sind. Wenn du magst, testen wir als Nächstes die Gilden-Bitmaske mit einer zweiten Gilde und suchen den Besitzer-Eintrag der Schiffe.
Psdedit
ZIP
MARGE.PSD

okay, ich habe nun ein neues spiel zum testen gestartet und die schiffe sowie den kontor in bremen mit reichlich geld ausgestattet. bin mit beiden schiffen nach nowgorod gesegelt und habe das geladene salz (192 last - wert des schiffs verändert) verkauft und wollte pelze dafür kaufen. leider kann ich max. nur 4 pelze kaufen. kann es sein dass das vorhandene geld noch woanders gespeichert wird?

Das Geld liegt nur an den beiden Stellen, die wir kennen: bei jedem Schiff in der eigenen Kasse und im Kontor-Guthaben. In allen bisherigen Vergleichen hat sich bei Kauf, Verkauf, Einzahlung und Mieteinnahmen nirgends sonst ein Geldwert geändert. Dein Problem erklärt MARGE.PSD aber noch nicht.

Was in der Datei steht

    Das Datum ist der 29. Juni 1355, der Frachtraum ist leer und MARGE1 liegt noch in Lübeck. Das ist also der Stand vor der Reise nach Nowgorod. Den Stand mit den 4 Pelzen brauche ich noch.
    MARGE1 (Slot 53) hat Kapazität 192 und 9.999.999 Taler. Das Kontor hat ebenfalls 9.999.999.
    Das zweite Schiff ST. PAUL (Slot 12, Kapazität 28, in Bremen) hat nur 246 Taler. Dort ist kein zusätzliches Geld eingetragen. Hast du es nach dem Speichern dieses Stands noch aufgestockt?
    Nowgorod hatte in diesem Stand 335 Pelze auf Lager. Das Lager war es zu diesem Zeitpunkt also nicht.

Meine Vermutung zur Begrenzung auf 4 Pelze
Gekauft wird immer von der Kasse des Schiffs, in dem du gerade bist, nicht vom Kontor. Dass das Spiel das Maximum an einer Obergrenze berechnet, ist reine Spekulation von mir, aber 9.999.999 ist der größte Wert, den die Anzeige schafft. Nach dem Salzverkauf lag die Schiffskasse noch darüber. Gut möglich, dass das Spiel dann mit einer zu kleinen Zahl rechnet und eine falsche Höchstmenge ausgibt. 1.000.000 Taler hat bei dir im früheren Test funktioniert, die KI-Schiffe haben höchstens 500.000.

Zwei Tests

    Setz in einer Kopie von MARGE.PSD das Bargeld von MARGE1 auf 500.000 und wiederhole dieselbe Reise und denselben Kauf. Wenn dann mehr als 4 Pelze gehen, lag es an der Obergrenze, und ich senke den Maximalwert im Editor.
    Schick mir den Spielstand, in dem du nur 4 Pelze kaufen kannst, und einen Screenshot des Warenbuchs in Nowgorod. In der Spalte „Stadt“ siehst du, wie viele Pelze die Stadt gerade hat. Falls dort nur 4 steht, liegt es am Lager und nicht am Geld.


Claude ist eine KI und kann Fehler machen. Bitte überprüfe die Antworten.

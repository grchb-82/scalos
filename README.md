# DODENA Smart Scale

Bestands- und Verbrauchserfassung für Vollwaschmittel, Colorwaschmittel, Hygienespüler und Weichspüler.
Vier unabhängige Wägeplattformen für je zwei 1,2-Liter-Flaschen, lokale Anzeige im LCARS-Stil und Anbindung an Home Assistant über ESPHome und Thread, ohne WLAN, Matter oder Cloud.

## Hardware

- Waveshare ESP32-C6-LCD-1.47 (ohne Touch)
- 4 × Wägezelle 10 kg mit HX711
- USB-C-Netzteil 5 V
- Thread Border Router im Heimnetz

| Plattform | HX711 DT | HX711 SCK |
|---|---|---|
| 1 Vollwaschmittel | GPIO 0 | GPIO 1 |
| 2 Colorwaschmittel | GPIO 2 | GPIO 3 |
| 3 Hygienespüler | GPIO 18 | GPIO 19 |
| 4 Weichspüler | GPIO 20 | GPIO 23 |

Alle HX711 an **3V3** und GND anschließen, nicht an 5V: Die GPIOs des ESP32-C6 vertragen nur 3,3 V.
Intern belegt und nicht verwendbar sind GPIO 6, 7, 14, 15, 21, 22 (Display), GPIO 8 (LED) und GPIO 9 (BOOT-Taster).

## Installation

Voraussetzung ist ESPHome 2026.12.0 oder neuer.

1. `dodena-smart-scale.yaml` und den Ordner `dodena_smart_scale` in das ESPHome-Konfigurationsverzeichnis kopieren, in Home Assistant `/config/esphome`.
2. Die beiden Einträge aus `secrets.yaml.example` in die `secrets.yaml` übernehmen und ausfüllen.
3. Firmware beim ersten Mal über USB-C installieren. Spätere Updates laufen über Thread.
4. In Home Assistant das gefundene ESPHome-Gerät hinzufügen und den API-Schlüssel eingeben.

Die Firmware läuft auch ohne angeschlossene Wägezellen. Das Display zeigt dann „Sensorfehler“.

## Kalibrierung

Je Plattform einmal, in Home Assistant auf der Geräteseite:

1. Plattform leeren, etwa 5 Sekunden warten und **Tarieren** drücken.
2. Gewicht eines bekannten Gegenstands (mindestens 200 g, besser 1 bis 3 kg) bei **Referenzgewicht** eintragen.
3. Gegenstand auflegen, etwa 5 Sekunden warten und **Kalibrieren** drücken.
4. Gegenstand abnehmen. Erst danach die Flaschen einzeln aufstellen, mit etwa 30 Sekunden Abstand.
5. **Leergewicht Flasche** mit einer gewogenen leeren Flasche abgleichen und **Flaschenanzahl** prüfen.

Unter **Letztes Ereignis** steht, ob der Schritt angenommen wurde.

## Verhalten

| Vorgang | Reaktion |
|---|---|
| Flasche entnommen | Status „Entnommen“, der Bestand bleibt stehen |
| Mit 10 bis 150 g weniger zurückgestellt | Verbrauch wird erfasst |
| Mit mindestens 50 g mehr zurückgestellt | Nachfüllung |
| Zusätzliche Flasche steht 20 Sekunden ruhig | Flaschenanzahl steigt |
| Flasche bleibt weg | Nach 12 Stunden oder über **Entnahme bestätigen** gilt sie als entfernt |
| Bestand unter der Nachbestellgrenze | Rote Anzeige, LED pulsiert, Meldung in Home Assistant |
| Langsame Drift oder Neustart | Kein Verbrauch |

Der BOOT-Taster schaltet das Display ein und aus. Es wacht auch auf, wenn eine Flasche bewegt wird.

### Grenzen

- Stehen zwei Flaschen auf einer Plattform und eine davon ist fast leer (gesamt unter 150 g), kann ihr Fehlen als Verbrauch zählen, wenn beide entnommen und nur die andere zurückgestellt wird.
- Die Dichte ist voreingestellt (1,05 bzw. 1,00 g/mL) und je Produkt einstellbar.

## Anpassung

Verdrahtung, Produkte und Stationsgrößen stehen in `dodena-smart-scale.yaml`.

- Bild steht auf dem Kopf: `display_rotation` auf `270`
- Warn-LED leuchtet grün statt rot: `led_channel_colors` auf `GRB`

| Pfad | Inhalt |
|---|---|
| `dodena_smart_scale/packages` | ESPHome-Bausteine: Board, Netzwerk, Wägeplattform, Display, LED, Diagnose |
| `dodena_smart_scale/components/dodena_scale` | Messlogik (`scale_logic`) und ESPHome-Anbindung (`dodena_scale`) |
| `dodena_smart_scale/display` | LCARS-Ansicht |
| `dodena_smart_scale/fonts` | Schrift Antonio, SIL Open Font License |

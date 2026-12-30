# DODENA ZIGARIA

Bestands- und Verbrauchserfassung für Vollwaschmittel, Colorwaschmittel, Hygienespüler und Weichspüler.
Vier unabhängige Wägeplattformen für je zwei 1,2-Liter-Flaschen, lokale Anzeige im LCARS-Stil und Anbindung an Home Assistant über ESPHome und Thread, ohne WLAN, Matter oder Cloud.
Zugleich ist die Waage ein Bluetooth-Anker für die Ortung von [AKUDIKO](https://github.com/grchb-82/akudiko).

ZIGARIA hieß früher DODENA SCALOS und DODENA Smart Scale.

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

1. `zigaria.yaml` und den Ordner `zigaria` in das ESPHome-Konfigurationsverzeichnis kopieren, in Home Assistant `/config/esphome`.
2. Die beiden Einträge aus `secrets.yaml.example` in die `secrets.yaml` übernehmen und ausfüllen.
3. Firmware beim ersten Mal über USB-C installieren. Spätere Updates laufen über Thread.
4. In Home Assistant das gefundene ESPHome-Gerät hinzufügen und den API-Schlüssel eingeben.

Die Firmware läuft auch ohne angeschlossene Wägezellen. Das Display zeigt dann „Sensorfehler“.

### Umstieg von SCALOS oder Smart Scale

Kalibrierung, Bestand, Verbrauch und die Entitäten in Home Assistant bleiben erhalten.

1. Eigene Werte aus der bisherigen YAML-Datei, z. B. Pins, Dichte oder `display_rotation`, in `zigaria.yaml` übernehmen. Die bisherigen Angaben unter `key` gehören unverändert zu `scale_1_id` bis `scale_4_id`.
2. Für die erste Installation über Thread den bisherigen Gerätenamen am Ende von `zigaria.yaml` angeben, nach der Installation den Abschnitt wieder entfernen:

   ```yaml
   openthread:
     use_address: dodena-smart-scale.local
   ```
3. Danach die alte YAML-Datei und den Ordner `dodena_smart_scale` löschen.
4. Für AKUDIKO die Integration ab Version 0.7.7 verwenden, ältere Versionen finden den Bestand der umbenannten Waage nicht.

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

## Bluetooth-Anker für AKUDIKO

In den Optionen der AKUDIKO-Integration „Weiterer Anker (z. B. Waage)“ öffnen, die Waage wählen und Bereich und Deck angeben. Für die Positionsbestimmung X, Y und Z in Metern eintragen und „Vermessen“ einschalten.

Die Beacons werden nur in der Integration registriert, sie überträgt die Liste an die Waage. Gemessen wird fast ununterbrochen in Abschnitten von 10 Sekunden, nach jedem geht ein Messwert an Home Assistant. Ohne registrierten Beacon oder mit ausgeschaltetem Schalter **AKUDIKO Anker Messung** wird nicht gemessen. Andere Bluetooth-Geräte werden weder gespeichert noch gemeldet.

Die Namen der Entitäten mit „AKUDIKO“ nicht in der Firmware ändern, daran erkennt die Integration den Anker.

### iPhones

An einem AKUDIKO angelernte iPhones misst die Waage ebenfalls, einzustellen ist nichts. Die Integration überträgt die Schlüssel innerhalb etwa einer halben Minute. Den Stand zeigt die Entität **AKUDIKO iPhone Schluessel**:

| Anzeige | Bedeutung |
|---|---|
| `keine` | Kein iPhone registriert, oder die Integration ist älter als 0.7.7 |
| `fehlen` | Schlüssel sind angefordert |
| Zeichenfolge, z. B. `3f9a1c07be52` | Schlüssel sind vorhanden, iPhones werden gemessen |

Die Schlüssel werden für die Waage versiegelt, stehen dort nur im Arbeitsspeicher und erscheinen weder in Entitäten noch in Protokollen. Wird die Einwilligung in AKUDIKO entfernt, löscht die Waage sie. Viele iPhones senden gesperrt kaum noch oder gar nicht; dann fehlt der Messwert.

### Thread

Thread und Bluetooth teilen sich eine Antenne. Die Waage nimmt deshalb nur als Endgerät am Thread-Netz teil und leitet keine Daten für andere Geräte weiter. Sie braucht guten Empfang zu einem Thread-Router oder Border Router.

Nach Beacons lauscht sie etwa 55 % der Zeit. Der Rest bleibt für Thread, damit Bestand und Verbrauch zuverlässig ankommen. Wägung und Display arbeiten unabhängig davon. Reißt die Verbindung zu Home Assistant wiederholt ab und hilft ein besserer Thread-Empfang nicht, unter `substitutions:` in `zigaria.yaml` einen kleineren Wert als die üblichen 36 ms eintragen:

```yaml
  scan_window: 24ms
```

### Update auf eine neue Version

Den Ordner `zigaria` ersetzen und die Firmware installieren. `zigaria.yaml` bleibt dabei, wie sie ist. Die Version steht in `zigaria/firmware.yaml`.

**Einmalig beim Umstieg von einer Version vor 0.4.1:** `zigaria.yaml` ersetzen und eigene Werte übernehmen. Die Angaben der vier Plattformen stehen jetzt oben unter `substitutions:`:

| Bisher bei `scale_1` | Jetzt |
|---|---|
| `key` | `scale_1_id`, **unverändert übernehmen**, sonst geht die Kalibrierung verloren |
| `product`, `label` | `scale_1_product`, `scale_1_label` |
| `dout_pin`, `sck_pin` | `scale_1_dout_pin`, `scale_1_sck_pin` |
| `density`, `dose_ml` | `scale_1_density`, `scale_1_dose_ml` |

### Firmware direkt von GitHub

Statt den Ordner zu ersetzen, kann ESPHome bei jedem Installieren den aktuellen Stand laden. Dafür in `zigaria.yaml` die Zeile `firmware: !include zigaria/firmware.yaml` durch den auskommentierten Abschnitt darunter ersetzen:

```yaml
packages:
  firmware:
    url: https://github.com/grchb-82/scalos
    ref: main
    path: zigaria
    files: [firmware.yaml]
    refresh: 0s
```

Um bei einem Stand zu bleiben, bei `ref` den vollständigen Commit-Hash eintragen.

## Anpassung

Verdrahtung, Produkte und Stationsgrößen stehen in `zigaria.yaml`.

- Bild steht auf dem Kopf: `display_rotation` auf `270`
- Warn-LED leuchtet grün statt rot: `led_channel_colors` auf `GRB`

| Pfad | Inhalt |
|---|---|
| `zigaria/firmware.yaml` | Version und Liste der Bausteine |
| `zigaria/packages` | ESPHome-Bausteine: Board, Netzwerk, Wägeplattform, Display, LED, Anker, iPhones, Diagnose |
| `zigaria/anchor` | Beacon-Liste, Erkennung und Verschlüsselung für iPhones |
| `zigaria/components/dodena_scale` | Messlogik (`scale_logic`) und ESPHome-Anbindung (`dodena_scale`) |
| `zigaria/display` | LCARS-Ansicht |
| `zigaria/fonts` | Schrift Antonio, SIL Open Font License |

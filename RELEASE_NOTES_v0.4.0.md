# DODENA ZIGARIA v0.4.0

## New

- **Listening for beacons most of the time.** The scale now searches for beacons and paired iPhones about 55 % of the time, up from 8 %, and reports a value every 10 seconds. The remaining time is reserved for Thread, so that stock and consumption arrive reliably.
- **Adjustable share of the radio.** `scan_window` in `zigaria.yaml` leaves more time for Thread if the connection to Home Assistant is weak.
- The button "AKUDIKO Schnellmessung" is gone, because the scale always measures at this pace.

## Upgrade notes

1. Replace the folder `zigaria`.
2. Set the version in `zigaria.yaml` to 0.4.0.
3. Install the firmware.
4. Optional: exclude the entity "AKUDIKO Anker Messwerte" from the recorder of Home Assistant, because it now changes every 10 seconds.

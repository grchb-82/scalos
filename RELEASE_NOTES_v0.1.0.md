# DODENA Smart Scale v0.1.0

First release of the firmware for the Waveshare ESP32-C6-LCD-1.47.

## Fixes to the initial configuration draft

- Pin notes corrected: GPIO 2 is not a strapping pin on the ESP32-C6, so all four scales use the planned wiring.
- The device keeps running when Home Assistant is unreachable instead of restarting periodically.
- Over-the-air updates are encrypted with the API key; no separate password is needed.
- A missing HX711 is reported as a sensor fault instead of producing random readings.

## Features

- Four independent weighing platforms, each for up to two 1.2 L bottles
- Stock in grams and millilitres, fill level, remaining washes, last withdrawal, total consumption and average dose per product
- Distinguishes withdrawals, refills, added bottles and removed bottles; slow drift and restarts are not counted as consumption
- Taring and calibration from Home Assistant, with rejection of unstable or implausible readings
- Calibration, stock and consumption survive restarts
- Adjustable bottle tare, density, maximum stock, reorder level and dose per product
- LCARS-style stock view on the built-in display with configurable screen timeout
- Reorder warning on the display, the RGB LED and in Home Assistant
- BOOT button toggles the display
- ESPHome over Thread with encrypted API, without Wi-Fi or Matter

## Installation

Requires ESPHome 2026.12.0 or newer and a Thread border router. The first installation is done via USB-C. See `README.md` for wiring and calibration.

## Known limitation

If two bottles share a platform and one of them weighs less than 150 g in total, removing both and returning only the other one can be counted as consumption.

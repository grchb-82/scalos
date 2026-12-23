# Commit title

feat: add DODENA Smart Scale firmware v0.1.0

# Commit note

Add ESPHome firmware for the Waveshare ESP32-C6-LCD-1.47 with four HX711 scales over Thread.

- Correct the strapping pin notes and keep the planned wiring
- Keep running without Home Assistant and encrypt OTA updates
- Report a missing HX711 as a sensor fault
- Add scale logic for withdrawals, refills and added or removed bottles
- Add taring, calibration and per-product settings in Home Assistant
- Add persistent calibration, stock and consumption data
- Add LCARS stock view, screen timeout and BOOT button control
- Add reorder warning via display, RGB LED and Home Assistant

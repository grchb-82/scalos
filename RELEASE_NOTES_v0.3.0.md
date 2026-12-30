# DODENA ZIGARIA v0.3.0

DODENA SCALOS, formerly DODENA Smart Scale, is now called DODENA ZIGARIA.

## Fixed

- **Thread and Bluetooth together.** The scale joins Thread as an end device only. As a Thread router, the ESP32-C6 cannot search for beacons reliably.

## New

- **Bluetooth anchor for AKUDIKO.** The scale measures the signal strength of all beacons that are registered in the AKUDIKO integration, with a fixed MAC address or as an iBeacon.
- **iPhones as beacons.** iPhones that were paired with an AKUDIKO are measured as well. Their keys are encrypted for the scale, kept in memory only and deleted when the consent is removed.
- **New name** on the display, in ESPHome and in Home Assistant.

## Upgrade notes

1. Update the AKUDIKO integration to 0.7.7 or newer and restart Home Assistant. Older versions do not find the stock of the renamed scale.
2. Copy `zigaria.yaml` and the folder `zigaria`, and transfer your own values from the previous YAML file. Do not change the entries `key`: calibration, stock and consumption are stored under them.
3. For the first installation over Thread, add the previous device name at the end of `zigaria.yaml`, and remove it afterwards:

   ```yaml
   openthread:
     use_address: dodena-smart-scale.local
   ```
4. Delete the previous YAML file and its folder.
5. Add the scale in the options of AKUDIKO under "Weiterer Anker".

## Known limitations

- Many iPhones send little or nothing while they are locked, so their location may be outdated until they are used again.
- If two bottles share a platform and one of them weighs less than 150 g in total, removing both and returning only the other one can be counted as consumption.

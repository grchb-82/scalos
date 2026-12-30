# Commit title

feat: rename to DODENA ZIGARIA and measure beacons and iPhones (v0.3.0)

# Commit note

Rename the scale to ZIGARIA and make it a Bluetooth anchor for AKUDIKO.

- Join Thread as an end device, because a router cannot share the radio with Bluetooth scans
- Rename the project, the device, the files and the title of the display
- Measure the beacons registered in the AKUDIKO integration
- Recognize iPhones that were paired with an AKUDIKO, with keys sealed for this device and kept in memory only
- Give the main loop a stack of 16 KB for the decryption
- Add a .gitignore for secrets.yaml

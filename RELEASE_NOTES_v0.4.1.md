# DODENA ZIGARIA v0.4.1

## Changed

- **The file of the device stays as it is.** `zigaria.yaml` now only contains the wiring, the products and the values of the station. The version and the list of building blocks are in `zigaria/firmware.yaml`, so an update no longer needs any change in `zigaria.yaml`.
- **One place for all platforms.** Pins, product, density and dose of the four platforms are plain values such as `scale_1_dout_pin` at the top of the file.
- **Firmware from GitHub.** `zigaria.yaml` can load the current firmware directly from this repository. The section for it is included as a comment.

## Upgrade notes

1. Replace the folder `zigaria` and the file `zigaria.yaml`.
2. Transfer your own values once. The former `key` of every platform is now `scale_1_id` to `scale_4_id`. Keep these values, because the calibration is stored under them.
3. Install the firmware.

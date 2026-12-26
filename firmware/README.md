# Build Snap32 Preview · Experimental

This sketch builds the MobilKamera 4.1-based preview. The [4.5 Lite prototype](../README.md#which-version-is-this) runs a separate build. Keep a working Lite installation in place unless you have a tested recovery path.

Target AI Thinker ESP32-CAM with PSRAM and Arduino-ESP32 2.0.17. The original sketch directory name keeps Arduino tooling compatible. Run from this folder with Python 3 and Arduino CLI installed.

```sh
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@2.0.17 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
python configure.py
arduino-cli compile --fqbn esp32:esp32:esp32cam MobilKamera
```

Run configure.py once. On Windows use py -3 instead of python if needed. It creates private random AP and OTA passwords in MobilKamera/Secrets.h and refuses to overwrite them. Keep that file and compiled images private. In Arduino IDE open MobilKamera/MobilKamera.ino and select AI Thinker ESP32-CAM.

Keep partitions.csv alongside the sketch. Each OTA application slot is 1,966,080 bytes. Check the actual installed partition map before updating. An application-only OTA upload cannot replace the partition table. Test on a spare board first. For initial installation use a compatible serial programmer and the IDE upload function. Disconnect the programmer from GPIO1 and GPIO3 before testing the LCD.

## Operation

Hold for five seconds and release to toggle Wi-Fi. Join Snap32 and open http://192.168.4.1 on a trusted device. Other connected clients may access photos and controls. Turn Wi-Fi off after use. A failed button task starts Wi-Fi for recovery.

## Development

Run `bash test.sh` on Linux with g++. Edit app.html and run `python embed.py` here to rebuild the embedded UI and demo.html. demo.js supplies simulated responses only in the demo. The physical workload menu is on the camera. Legacy protocol fields retain the 4.1 identifiers.

The new display path uses software SPI with idle-high clock. Confirm panel timing and orientation on your specific ST7789 before relying on this build.

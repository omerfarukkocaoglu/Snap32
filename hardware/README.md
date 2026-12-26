# R6.9 hardware

![Prototype wiring](../assets/inside.webp)

| Qty | Part | Fit reference |
|---:|---|---|
| 1 | AI Thinker ESP32-CAM with PSRAM and OV3660 | microSD socket faces up |
| 1 | ST7789 SPI LCD, 1.3 inch, 240 × 240, seven pins | 27.78 × 39.22 mm board |
| 1 each | 18650 cell and holder | Holder envelope 78.3 × 21 × 18 mm |
| 1 | USB-C single-cell charger with adjustable boost | 23.6 × 18 mm footprint |
| 1 each | Rocker switch and tactile shutter | 19 × 12 mm nominal switch body, 12 × 12 mm button |
| 1 set | LCD reset and backlight passives, insulated wire | Verify actual board revision and resistor values |
| 10 + 1 | M2 × 6 mm screws | Last screw locks the battery door |
| Optional | microSD | One-bit SD_MMC |

## Signal reference for this source

| Board signal | Function |
|---|---|
| U0R / GPIO3 | LCD SCL, serial clock |
| U0T / GPIO1 | LCD SDA, serial data out |
| GPIO12 | LCD DC |
| GPIO13 | Shutter to ground, internal pull-up |
| GPIO4 | Onboard flash LED |
| GPIO14 / 15 / 2 | SD clock / command / D0 |
| 3V3 / GND | Prototype display supply and common reference |

RES uses external reset timing. BLK is wired externally. Neither has a dedicated control GPIO. The LCD shares the serial programming pins. Isolate the display and serial adapter from one another during programming. The USB-C port on this enclosure belongs to the power module.

The photograph is an assembly reference. Passive values, cell protection, charge current and converter limits require independent verification for your parts. The adjustable module and a charger-only board are not interchangeable. This document does not specify a battery charging circuit.

[Print guide and assembly viewer](../mechanical/README.md)

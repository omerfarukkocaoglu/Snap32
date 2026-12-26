# Pocket camera enclosure · R6.9

[Assembly STEP](step/R69_Montaj.step) · [LCD assembly](step/R69_LCD.step) · [Turkish build guide](BASLA.txt) · [Design checks](KONTROL.txt)

![LCD mounting](images/01_LCD_Montaj.jpg)

## Choose a print path

Start with **one** PLA or PETG test plate in [00_Basla](print/00_Basla). Test the SD slot and display fit before printing the main shell. The remaining plates are alternatives, not additional parts. Open the 3MF as a project in Bambu Studio and check the plate, material and supports before printing.

| File prefix | Use |
|---|---|
| 00 | Test section only |
| 01 + 06 | Matched enclosure and ESP32-CAM retainer. Keep the microSD socket at the top. |
| 02 | Display cover |
| 03 | Sliding battery door |
| 04 | Shutter cap |
| 05 | USB-C board retainer |
| 07 or 07B | LCD bridge. Fit 07 first for a nominal 1.6 mm PCB. Try 07B for 1.2 mm only if loose. |

Never force a bridge down with screws. Use [full plates](print/08_Tam_Set) only after confirming fit. The suffixes 16 and 12 refer to PCB thickness, not layer height.

## Build notes

- Bambu Lab A1, 0.4 mm nozzle, 0.20 mm layers, four walls, 20% gyroid, 100% scale.
- Nominal body envelope 88.80 × 67.60 × 26.95 mm. Holder envelope 78.3 × 21 × 18 mm. USB-C board footprint 23.6 × 18 mm for the TP4056 Boost variant.
- Ten M2 × 6 mm screws plus an optional battery door screw. Pilot holes are unthreaded, nominal Ø1.92 mm.
- Disconnect USB and remove the cell before fitting parts. Install the shutter cap from inside, then the switch, USB board, camera, display and rear cover. Check cable clearance before closing. Insert the cell last.

![Camera retainer](images/03_ESP.jpg)

## Viewing the assembly

Open [the interactive assembly](R69_Montaj.html) or [display detail](R69_LCD.html) locally after downloading. GitHub's source view does not run these pages. For the original print guide use BASLA.txt, with plate folders now under print/.

Dimensions are design values. The CAD check report is not a physical validation of every material or display variant.

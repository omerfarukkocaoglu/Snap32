# Verification record

## 4.5 Lite · Stable on the reference unit

Maker-reported use without microSD on the assembled camera. Still capture, viewing a captured frame on the LCD, and opening the local web interface worked. The maker reported no current issues. These observations do not establish a repeatable stress test, power figures or SD compatibility.

## Preview · Experimental

[Build and host test log](https://github.com/omerfarukkocaoglu/Snap32/actions/runs/51932043471). No physical results from Lite carry over to Preview.

Host checks passed for gesture boundaries, timer wraparound, mock SD/film recovery, simulated OTA errors, settings recovery and workload selection. JavaScript syntax was checked with Node. These checks do not exercise the physical board.

## Before tagging a release

- [ ] Complete the ESP32 compile job and record application size. Confirm the target partition table.
- [ ] Cold boot ten times with the display connected. Check LCD colour, orientation, wake and initial Wi-Fi state.
- [ ] Select each profile, power cycle and confirm the label persists. Repeat with SD present and absent.
- [ ] Use the same scene, resolution, card and Wi-Fi state for all runs. Count completed frames for 60 seconds. Record shutter-to-review latency across ten shots.
- [ ] Compare ten stored JPEGs with their LCD previews and phone downloads. Confirm timers, effects, motion and gallery navigation.
- [ ] Test update and recovery on spare hardware. Never publish a binary containing private credentials.

| Mode | Frames / 60 s | Median shutter-to-review | Resets | Notes |
|---|---|---|---|---|
| Low | pending | pending | pending | |
| Medium | pending | pending | pending | |
| High | pending | pending | pending | |

For a reproducible bug report include the commit, display revision, SD presence, workload, Wi-Fi state and exact gesture sequence. Remove passwords and personal photos.

## First physical microSD trial • pending

Record card model, capacity, filesystem, firmware commit and power source. Use a blank test card. Start with a card-free capture as a baseline. Switch off before inserting or removing media.

1. Confirm mount and free space after a cold start.
2. Take ten photos and confirm distinct filenames. Review the first and last on the camera.
3. Restart after writing finishes. Check gallery persistence and take another photo without overwriting earlier shots.
4. Open all eleven files on a computer. Check dimensions, JPEG decoding and photo order.
5. Power down, remove the card and verify card-free shooting again. Report only the specific combination tested.

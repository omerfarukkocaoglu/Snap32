# Snap32

**A pocket camera with one shutter button, a printed enclosure and an optional phone interface.**
 
**[Open Snap32 · Türkçe / English](https://omerfarukkocaoglu.github.io/Snap32/Snap32.html)**

Explore the interactive 3D assembly, photo gallery and simulated phone interface in your browser. [Download the complete ZIP](https://github.com/omerfarukkocaoglu/Snap32/archive/refs/heads/main.zip) and open Snap32.html for offline use.


[Türkçe](docs/TR.md) · [Firmware](firmware/README.md) · [Electronics](hardware/README.md) · [CAD & printing](mechanical/README.md) · [Test plan](docs/checks.md)

![Snap32 with USB-C, shutter and microSD slot](assets/top.webp)

Compose on the rear LCD, take a photo and review it without a phone. Turn on the camera’s own Wi-Fi network when you want a larger screen. Snap32 pairs an AI Thinker ESP32-CAM with a 240 × 240 display and a single removable 18650 cell.

## Which version is this?

| Version | Evidence | Availability |
|---|---|---|
| **Snap32 4.5 Lite · Stable** | The maker uses this build on the photographed camera. Capture, LCD review and local Wi-Fi access have worked without a microSD card. | Prototype only. No public source or flashable image for this build. |
| **Snap32 Preview · Experimental** | [Host tests and ESP32 compilation passed](https://github.com/omerfarukkocaoglu/Snap32/actions/runs/51932043471). The new LCD driver and three workload profiles still need physical testing. | [Source and build instructions](firmware/README.md) based on MobilKamera 4.1. |

The repository ZIP and phone demo correspond to **Preview**. Building this source will not reproduce 4.5 Lite. The working unit stays on Lite. See the [test record](docs/checks.md).

| Front | Rear |
|---|---|
| ![Lens and flash](assets/angle.webp) | ![Display, switch and battery door](assets/rear.webp) |

**Storage status** · The prototype has been used without a microSD card. The slot and firmware support are present. On-device saving, playback and recovery from card are unverified. No capacity has been validated.

## Preview · Pick a viewfinder workload

Hold the shutter for two seconds and release. Tap once to highlight **Yuk**. Hold for two seconds and release to cycle. Triple-tap to return to shooting. Your choice is saved on the camera.

| Profile | LCD label | Rest after a preview | Use |
|---|---|---:|---|
| Low | Dusuk | 900 ms | Static scenes |
| Medium · default | Orta | 400 ms | Everyday shooting |
| High | Yuksek | 150 ms | Following movement |

The scheduler waits after each preview. Rendering time adds to that interval. These settings control preview work and motion sampling, with no change to still resolution or CPU clock. Actual FPS, battery runtime and CPU percentages have not been measured.

## Try it

1. Open [firmware/demo.html](https://omerfarukkocaoglu.github.io/Snap32/firmware/demo.html) in your browser. The interactive phone interface uses simulated data. It cannot change a real camera.
2. Check the [parts and pin assignments](hardware/README.md). Start with a test plate before printing a full set.
3. [Build with your own credentials](firmware/README.md). Start on Medium and follow the [bench checklist](docs/checks.md).

## Inside the build

![Open enclosure with display bridge, boost board, switch and camera](assets/inside.webp)

A separate bridge holds the display against the rear panel. Another keeps the camera aligned with the lens opening. The battery door opens independently, leaving both boards in place.

| [Lens alignment](assets/front.webp) | [Playback on the prototype](assets/lcd.webp) |
|---|---|
| ![Front elevation](assets/front.webp) | ![Photo review on LCD](assets/lcd.webp) |

## Firmware map

- **Kamera.h** runs the main loop and local HTTP routes. **Profile.h** controls the preview interval.
- **Tus.h** recognises gestures. **Menu.h** maps them to capture, gallery, film and settings.
- **Cekim.h** handles shooting. **KameraDepo.h** and **Film.h** manage storage and roll state.
- **app.html** is the phone UI. **embed.py** generates the compressed page and standalone demo.

Built by [Ömer Faruk Kocaoğlu](https://github.com/omerfarukkocaoglu). Design inspiration includes [figicam](https://github.com/AppleJuiceIzy/figicam).

## License

Original firmware, web UI, scripts and tests use the [MIT License](LICENSE). Original mechanical designs, print files, photographs and project guides use [CC BY 4.0](LICENSE-CC-BY-4.0.txt). Third-party materials retain their own terms.

Suggested credit — Snap32 by [Ömer Faruk Kocaoğlu](https://github.com/omerfarukkocaoglu), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Indicate any changes when sharing adaptations.

[Contributing](CONTRIBUTING.md) · [Validation checklist](docs/checks.md)

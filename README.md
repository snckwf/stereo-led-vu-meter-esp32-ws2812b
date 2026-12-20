# Stereo LED VU meter with ESP32, 4 WS2812B 8×8 panels, spectrum analyzer and beat-synced light shows

> 📖 **Full article with step-by-step explanations (in Italian):**  
> **[Stereo LED VU meter with ESP32 - www.emgi.it](https://www.emgi.it/2026/12/08/vu-meter-stereo-led-esp32-ws2812b/)**
>
> More electronics, Arduino, ESP32, Home Assistant and 3D printing projects at **[www.emgi.it](https://www.emgi.it)**

![Stereo LED VU meter with ESP32](images/cover.png)

> 🚧 **Work in progress.** The enclosure is finished and checked in CAD (no collisions, assembly order verified, no supports needed) and the firmware compiles without errors, but the VU meter **has not been printed or tested on real hardware yet**. Images are renders and drawings. Photos, a video and any fixes will follow.

A 30 cm **stereo VU meter** with **four WS2812B 8×8 panels** side by side (a **32×8** pixel bar) behind a white diffuser printed together with the front. An **ESP32** reads the audio with a real **PCM1808** 24-bit I2S ADC from the RCA line output of a DAC (in my case a Raspberry Pi 4 with an ES9023 HiFi DAC), or with **two INMP441 I2S microphones** for ambient music. Power supply, 230 V socket and switch are inside the enclosure, in a closed compartment separated from the low-voltage electronics.

## What it does

- **15 bar modes**: stereo block, staircase, mirror, mono, history, analog needles, scrolling oscillogram, columns from the centre
- **spectrum analyzer** (like Audacity's): 32 bands from 40 Hz to 16 kHz, stereo spectrum and scrolling spectrogram
- **9 beat-synced light shows**: kick detection, BPM estimate (60–180) with phase lock; flash, waves, fireworks, scanner, plasma, fire; an automatic show changes every 32 beats
- **2-second peak hold** in every bar mode
- **6 colour themes** for every mode: classic green-yellow-red, ice, fire, retro amber, synthwave, rainbow
- **two sources**: RCA line or microphones, each with its own slow **auto-gain**
- **three buttons**: MODE, THEME, SOURCE; long press for brightness; settings saved in NVS
- idle animation after 30 s of silence, software LED current limit at 4 A, **no WiFi**

## Hardware

| Part | Qty | Notes |
|---|---|---|
| ESP32 DevKit WROOM-32D (38 pin) | 1 | WiFi off |
| WS2812B 8×8 panel (65×65 mm) | 4 | one data line each, not chained |
| PCM1808 I2S ADC module | 1 | stereo 24 bit, 48 kHz |
| 74AHCT125 (DIP-14) + socket | 1 | 3.3 V → 5 V level shifter for the data lines |
| INMP441 I2S microphone (round module, 14 mm diameter, 2 mm thick) | 2 | ambient stereo input |
| 12×12 tactile button with cap | 3 | MODE, THEME, SOURCE |
| 5 V 5 A power supply (95×52×30 mm) | 1 | in the 230 V compartment |
| 230 V panel socket + T1A fuse, KCD1-101 rocker switch | 1 | switch on the live wire |
| Dual RCA panel socket | 1 | line input L/R |
| Resistors 15 kΩ ×2, 10 kΩ ×2, 330 Ω ×4; capacitors 1000 µF, 100 nF ×3 | – | input divider, data line series resistors, decoupling |
| M3 heat-set inserts / M3 screws | 21 / 21 | full list in the assembly guide |
| PETG | ~360 g | whole enclosure (230 V inside: no PLA) |
| TPU (95A) | ~1 g | 2 microphone gaskets (replace the 1 mm foam) |

## Wiring

| Signal | ESP32 | Notes |
|---|---|---|
| PCM1808 SCKI (MCLK 12.288 MHz) | GPIO0 | also the boot pin: the PCM1808 only reads it |
| PCM1808 BCK / LRCK / DOUT | GPIO26 / GPIO25 / GPIO33 | FMT, MD0, MD1 to GND (I2S, slave) |
| Panel data 1 / 2 / 3 / 4 | GPIO16 / 17 / 18 / 19 | → 74AHCT125 → 330 Ω → DIN |
| INMP441 SCK / WS / SD (both) | GPIO14 / GPIO13 / GPIO4 | L/R pin: left mic to GND, right mic to 3.3 V |
| Buttons MODE / THEME / SOURCE | GPIO32 / GPIO27 / GPIO23 | to GND, internal pull-up |

Line input, per channel: RCA → 15 kΩ → PCM1808 input, 10 kΩ from the input to ground (2 Vrms → 0.8 Vrms).
Diagrams: [`docs/`](docs/). ⚠️ **230 V**: fuse and switch on the live wire, earth to the power supply, insulated connectors. If you are not familiar with mains voltage, ask an electrician.

## Enclosure

300×85×85 mm, designed in FreeCAD with a parameter sheet, split into **five parts** (front, base, top, back with divider, 230 V cover) plus small parts. Every part prints in under 4.5 h, **no supports**; about 360 g of PETG and 16 h in total. Joints have a 2 mm lip so no LED light leaks through the seams.

The STL files are split in two folders: pick the one for your printer.

- **[`stl/single-colour/`](stl/single-colour/)**: every part for a single-colour printer (`frontale.stl` with the diffuser, `coperchio.stl` with engraved labels).
- **[`stl/multi-colour/`](stl/multi-colour/)**: for a multi-colour printer (e.g. Kobra 3 Max with ACE Pro). **`frontale_multicolore.3mf`** and **`coperchio_multicolore.3mf`** are ready-made projects: one object each, parts already assigned, **filament 1 = black** (body), **filament 2 = white** (diffuser, 3 mm microphone rings, MODE/THEME/SOURCE labels). The white parts are **0.6 mm flush inlays** on the bed side, so the second colour is only in the first 3 layers. The 3MF files carry Kobra 3 Max 0.4 / 0.20 mm settings with PLA+; change printer and filament (e.g. PETG) as you like, then map filament 1 and 2 to your black and white spools. The separate `*_parte_*.stl` files are also there, already aligned, to import as one multi-part object.

Both folders contain the same common parts:

| File | Part |
|---|---|
| `frontale.stl` / `frontale_multicolore.3mf` | front with 32×8 pixel grid and diffuser |
| `coperchio.stl` / `coperchio_multicolore.3mf` | top with buttons and labels |
| `base.stl`, `retro.stl`, `chiusura_230v.stl` | base, back with divider, 230 V cover |
| `barretta_pannelli.stl` ×2, `ferma_microfono.stl` ×2 | panel clamps, microphone holders |
| `guarnizione_microfono_tpu.stl` ×2 | **TPU** gasket between front and INMP441 (14 mm disc, 1 mm, 3 mm hole), replaces the foam |
| `step/vu_meter_case.step` | full assembly |

PETG, 0.20 mm layers, 3 perimeters, 15–20 % gyroid, no supports, 5 mm brim. The step-by-step **assembly guide** (15 steps from the 3D model, screws, diagrams, first power-on) is in [`docs/`](docs/) (in Italian: download it and open it in the browser).

![Exploded view](images/exploded.png)
![Two-colour version](images/two-colour.png)

## Firmware

`firmware/vu_meter_stereo/`: ESP32 core 4.0, libraries **FastLED** and **arduinoFFT**, board *ESP32 Dev Module*. Core 0 reads I2S audio (RMS, peak, noise gate, auto-gain) and runs a 1024-point FFT with L in the real part and R in the imaginary part (one FFT, both spectra); core 1 draws at 80 fps on four RMT channels.
Serial 115200: `c` levels/gain/BPM/fps, `m<n>` mode, `t<n>` theme, `s` source. Hold MODE at power-on for the panel test.
Settings in `config.h`: panel table `PANNELLI` (GPIO, X/Y, rotation, serpentine), `SCAMBIA_LR_*` (swap L/R), `BASE_MIC_DB`, `GATE_*_DBFS`.

> Code comments, file names and on-screen texts are in Italian (e.g. `pannelli` = panels, `pulsanti` = buttons, `ritmo` = rhythm, `temi` = themes).

💡 **You don't need to know how to program: ask Claude.** Attach the firmware to a chat with Claude and ask for help compiling, uploading and fixing the panel table, one step at a time.

Last modified: 19/12/2026

## License

- Code: [MIT](LICENSE)
- 3D models, diagrams, guides and images: [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/)

---

**Author:** Massimiliano Sandrin - **[eMGi.it](https://www.emgi.it)** · Questions and comments below the article on the website.

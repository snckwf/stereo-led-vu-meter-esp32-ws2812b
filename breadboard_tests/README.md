# Breadboard tests

Four small sketches to try the electronics one block at a time, before loading the full VU meter firmware. Pins, drivers and libraries are the same as in the firmware.

| Sketch | What it tests | Extra library |
|---|---|---|
| [01_pcm1808_line_in](01_pcm1808_line_in/01_pcm1808_line_in.ino) | PCM1808 line input on I2S0 | none |
| [02_ws2812b_panel](02_ws2812b_panel/02_ws2812b_panel.ino) | one 8×8 panel through the 74AHCT125 | FastLED 3.10.10 |
| [03_inmp441_mics](03_inmp441_mics/03_inmp441_mics.ino) | two INMP441 microphones on I2S1 | none |
| [04_buttons](04_buttons/04_buttons.ino) | MODE, THEME and SOURCE buttons | none |

**Status:** all four compile with arduino-cli for `esp32:esp32:esp32`, core 4.0.0-alpha1. None has been run on hardware yet: the "what you should see" sections are what the code and the datasheets predict, not measurements.

## Safety and power

- **No 230 V on the bench.** Use only USB, or a 5 V supply that is already closed in its own case. Do not use the open 5 V 5 A supply of the project.
- Tests 1, 3 and 4: the USB cable is enough.
- Test 2: power the panel and the 74AHCT125 from a closed 5 V supply of at least 1 A. Do not take the panel's 5 V from the DevKit.
- With both USB and the external supply connected, join only the **GND**. Do not connect the external +5 V to the DevKit VIN pin.
- Change the wiring with everything unplugged.

## Before you start: GPIO0 on 30-pin boards

The PCM1808 clock comes out of **GPIO0**. The HW-394 and the other common 30-pin DevKits [do not have GPIO0 on the header](https://www.espboards.dev/esp32/esp32-hw-394/): it only goes to the BOOT button. There are two ways out:

- solder a short wire to the GPIO0 side of the BOOT button. With the board unplugged, find it with a multimeter: of the two sides of the button, it is the one **not** connected to GND;
- use a 38-pin DevKitC, which has GPIO0 on the header.

With the wire on GPIO0:

- **do not press BOOT while test 1 is running**: it shorts the clock output to GND;
- if the upload fails or the board does not start, disconnect the wire, upload, then connect it again with the board unplugged;
- some boards have a capacitor on GPIO0. Espressif [says](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html) that C15 on early DevKitC V4 boards can force download mode or spoil a clock on GPIO0, and that it can be removed.

## How to compile and upload

Arduino IDE: open the `.ino`, board **ESP32 Dev Module**, serial monitor at **115200**.

With arduino-cli, from this folder (change `COM5` to your port):

```
arduino-cli compile --fqbn esp32:esp32:esp32 01_pcm1808_line_in
arduino-cli upload  --fqbn esp32:esp32:esp32 -p COM5 01_pcm1808_line_in
arduino-cli monitor -p COM5 -c baudrate=115200
```

---

## Test 1: PCM1808

| PCM1808 | To |
|---|---|
| SCKI (MCLK) | GPIO0, wire under 5 cm |
| BCK | GPIO26 |
| LRCK | GPIO25 |
| DOUT | GPIO33 |
| FMT, MD0, MD1 | GND |
| VCC (analogue) | 5 V (DevKit VIN, from USB) |
| VDD (digital) | 3.3 V |
| GND / AGND | GND |

100 nF between VCC and GND and between VDD and GND, close to the module. Audio input, the same for L and R: RCA centre → **15 kΩ** → VIN, and **10 kΩ** from VIN to AGND. RCA ground to AGND.

**What you should see**, two lines per second:

```
L  -18.3 dBFS pk   -7.9 DC +0.05% | R  -18.9 dBFS pk   -8.4 DC +0.04% | 48000 Hz
```

1. No music: both channels below **-72 dBFS**, the firmware's noise gate.
2. Music: L and R move with it. Left only: only L rises. Right only: only R.
3. Full-scale 1 kHz tone from the 2.1 Vrms DAC: about **-3 dBFS**, never `CLIP`. (The divider loaded by the PCM1808's 60 kΩ gives about 0.76 Vrms; full scale is 3 Vpp, 1.06 Vrms.)

**If it does not work**

| You see | Check |
|---|---|
| `NO DATA (stuck at 0x000000)` | MCLK on SCKI, 3.3 V on VDD, 5 V on VCC, DOUT on GPIO33 |
| `NO DATA (stuck at 0xFFFFFF)` | DOUT shorted to 3.3 V |
| Loud noise with no music | FMT, MD0, MD1 all to GND; BCK and LRCK not swapped; shorter MCLK wire; AGND connected |
| Level stays low, or only hum | 15 kΩ and 10 kΩ swapped, RCA ground missing |
| `CLIP` | divider missing |
| L and R swapped | swap the inputs, or set `SCAMBIA_LR_LIN = true` in the firmware's `config.h` |
| The board does not start, or stays in download mode | see the GPIO0 section; close and reopen the serial monitor |

With an oscilloscope: LRCK 48 kHz, BCK 3.072 MHz. For MCLK expect **24.576 MHz** (512 × 48 kHz) and not the nominal 12.288 MHz: from the ESP-IDF source, with the APLL the ESP32 puts the APLL itself on GPIO0. The PCM1808 in slave mode accepts both.

---

## Test 2: one WS2812B panel through the 74AHCT125

| 74AHCT125 | To |
|---|---|
| pin 14 (VCC) | 5 V of the external supply |
| pin 7 (GND) | GND |
| pin 1 (1OE) | GND |
| pin 2 (1A) | GPIO16 |
| pin 3 (1Y) | 330 Ω → panel **DIN** |
| pins 4, 10, 13 (other OE) | GND |
| pins 5, 9, 12 (unused inputs) | GND |
| pins 6, 8, 11 (unused outputs) | not connected |

100 nF between pins 14 and 7. Panel: 5 V and GND straight from the supply, with 470 µF across them (mind the polarity). **GND of the ESP32 and of the supply joined.**

Brightness is 12 out of 255, with FastLED's estimate limited to 300 mA.

**What you should see**, repeated:

1. Whole panel red, then green, then blue, 2 s each, all 64 LEDs the same.
2. LED 0 in red and a white LED that walks over the others. With the firmware's settings LED 0 is at the **top left** and every row goes from left to right.
3. A green **F**, upright and not mirrored.
4. All off for 2 s.

**If it does not work**

| You see | Check |
|---|---|
| Nothing lit | wire on DIN and not DOUT, 5 V on the panel, GND joined, pin 1 to GND |
| Random colours or flicker | GND joined, 330 Ω close to the 74AHCT125, short data wire, 5 V on pin 14 |
| Red and green swapped | the panel is not GRB: change `GRB` here and in `matrix.cpp` |
| Lit up to a certain LED | that LED or the one before it is faulty |
| The F is turned | set `ROTATION` to 90, 180 or 270 |
| The scan zigzags, the F is broken up | set `SERPENTINE = true` |
| `WARNING: RMT cannot be selected` | FastLED version different from 3.10.10 |

Copy the `ROTATION` and `SERPENTINE` values that work into the `PANNELLI` table in the firmware's `config.h`. Then repeat with each of the other panels, and with the other lines by changing `PANEL_GPIO`: 17 (pins 5 → 6), 18 (pins 9 → 8), 19 (pins 12 → 11). Remove that input's wire to GND first.

---

## Test 3: two INMP441 microphones

| INMP441 | Left | Right |
|---|---|---|
| VDD | 3.3 V | 3.3 V |
| GND | GND | GND |
| SCK | GPIO14 | GPIO14 |
| WS | GPIO13 | GPIO13 |
| SD | GPIO4 | GPIO4 |
| **L/R** | **GND** | **3.3 V** |

**3.3 V only: 5 V destroys them.** Wires up to about 20 cm.

**What you should see**, two lines per second, in the same format as test 1:

1. Quiet room: low, steady levels. The firmware's noise gate is **-66 dBFS**: if the quiet room is above that, write the value down, because `GATE_MIC_DBFS` will need changing.
2. Talking about 30 cm away: roughly -55 to -40 dBFS.
3. Tapping gently next to one microphone: that channel jumps more than the other.

**If it does not work**

| You see | Check |
|---|---|
| `NO DATA` on both | 3.3 V, GND, SCK, WS, SD |
| `NO DATA` or odd values on one only | that microphone's L/R pin and SD wire |
| L and R always the same | both L/R pins at the same level, or one microphone not connected |
| Constant high noise | SCK and WS swapped, long wires, SD loose |
| Tapping left moves R | swap the L/R wires, or set `SCAMBIA_LR_MIC = true` in `config.h` |

---

## Test 4: buttons

| Button | Between |
|---|---|
| P1 MODE | GPIO32 and GND |
| P2 THEME | GPIO27 and GND |
| P3 SOURCE | GPIO23 and GND |

No resistors. On 4-pin buttons use two **diagonal** pins.

**What you should see:** at start-up the three buttons are `free`. Then:

```
P1 MODE    PRESSED   (bounces 2)
P1 MODE    released  (bounces 0) after 180 ms
           -> firmware: next mode
```

Try a short press on each one, a long press (over 0.6 s) on P1 and P2, and P1 + P2 held for 3 s. The `-> firmware:` line says what the VU meter will do.

**If it does not work**

| You see | Check |
|---|---|
| `PRESSED or shorted to GND` at start-up | button turned by 90°, or wire on the wrong row |
| Nothing when pressing | GND on the button, right GPIO |
| The name of another button | wires swapped |
| Two presses from one | worn button: contact bounce longer than the 30 ms filter |
| `disturbance` lines with nobody touching | loose wire, or button wires next to the LED data wire |

---

## Still to be checked on the hardware

- [ ] GPIO0: access on the real board, start-up and upload with the clock wire connected
- [ ] MCLK on GPIO0: frequency and shape
- [ ] PCM1808: noise with no signal, level at full scale, left and right
- [ ] Panels: colour order, rotation, zigzag, on all four
- [ ] 74AHCT125: all four channels
- [ ] Microphones: noise in a quiet room, left and right
- [ ] Buttons: bounces under 30 ms

These sketches test one block at a time. LEDs and audio together, the four panels at full brightness and the 230 V part are left to the full firmware and the finished build.

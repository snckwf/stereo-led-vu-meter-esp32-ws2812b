// =====================================================================
//  Breadboard test 2 - one WS2812B 8x8 panel through a 74AHCT125
//  Board: ESP32 DevKit WROOM-32D   FQBN: esp32:esp32:esp32
//  Library: FastLED (RMT driver, GRB order, as in stereo_vu_meter/matrix.cpp)
//
//  GPIO16 -> 74AHCT125 pin 2 (1A), pin 3 (1Y) -> 330 ohm -> panel DIN
//  Panel and 74AHCT125 at 5 V from a closed power supply, NOT from the DevKit.
//  GND in common between supply, ESP32, 74AHCT125 and panel.
//  Serial monitor: 115200
// =====================================================================
#include <Arduino.h>
#include <FastLED.h>

// ---- same values as the PANNELLI table in config.h ----
constexpr uint8_t  PANEL_GPIO = 16;       // panel 1; then 17, 18, 19 for the other lines
constexpr uint16_t ROTATION   = 0;        // 0, 90, 180, 270
constexpr bool     SERPENTINE = false;    // true = zigzag rows

// ---- bench limits, much lower than in the firmware ----
constexpr uint8_t  BRIGHTNESS = 12;       // out of 255 (level 2 of 8 in the firmware)
constexpr uint32_t MAX_MA     = 300;      // FastLED estimate, at 5 V

constexpr int NUM_LEDS = 64;
CRGB leds[NUM_LEDS];

// Letter F, rows from the top: it looks wrong if the panel is turned or mirrored
constexpr uint8_t LETTER_F[8] = {
  0b00000000,
  0b00111110,
  0b00100000,
  0b00111100,
  0b00100000,
  0b00100000,
  0b00100000,
  0b00000000,
};

// Logical pixel (x from the left, y from the bottom) -> LED index.
// Same calculation as calcolaMappa() in matrix.cpp.
int ledIndex(int x, int y) {
  int fromTop = 7 - y;
  int col, row;
  switch (ROTATION) {
    case 90:  col = fromTop;     row = 7 - x;       break;
    case 180: col = 7 - x;       row = 7 - fromTop; break;
    case 270: col = 7 - fromTop; row = x;           break;
    default:  col = x;           row = fromTop;     break;
  }
  if (SERPENTINE && (row & 1)) col = 7 - col;
  return row * 8 + col;
}

void showColour(const CRGB &c, const char *name) {
  Serial.printf("Whole panel %s\n", name);
  fill_solid(leds, NUM_LEDS, c);
  FastLED.show();
  delay(2000);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.printf("Test 2: WS2812B panel on GPIO%u\n", PANEL_GPIO);

  FastLED.addLeds<WS2812B, PANEL_GPIO, GRB>(leds, NUM_LEDS);
  // RMT only, as in the firmware: I2S0 and I2S1 are needed by the audio.
  // To be called after addLeds: before it, FastLED 3.10.10 has not registered the driver yet.
  bool rmtOnly = FastLED.setExclusiveDriver(fl::Bus::RMT);
  Serial.printf("FastLED driver: %s\n", rmtOnly ? "exclusive RMT" : "WARNING: RMT cannot be selected");
  FastLED.setMaxPowerInVoltsAndMilliamps(5, MAX_MA);
  FastLED.setDither(DISABLE_DITHER);
  FastLED.setBrightness(BRIGHTNESS);
  FastLED.clear(true);
}

void loop() {
  // 1. colours: check the GRB order and that all 64 LEDs light up
  showColour(CRGB(255, 0, 0), "RED");
  showColour(CRGB(0, 255, 0), "GREEN");
  showColour(CRGB(0, 0, 255), "BLUE");

  // 2. one LED at a time in wiring order: shows where LED 0 is and if the rows zigzag
  Serial.println(F("Scan from LED 0 to LED 63, LED 0 in red"));
  for (int i = 0; i < NUM_LEDS; i++) {
    FastLED.clear();
    leds[0] = CRGB(255, 0, 0);
    if (i > 0) leds[i] = CRGB(255, 255, 255);
    FastLED.show();
    delay(120);
  }

  // 3. orientation with the firmware mapping
  Serial.println(F("Letter F: it must be upright and not mirrored"));
  FastLED.clear();
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 8; x++)
      if (LETTER_F[7 - y] & (0x80 >> x)) leds[ledIndex(x, y)] = CRGB(0, 255, 0);
  FastLED.show();
  delay(4000);

  // 4. all off: no LED must stay lit or flicker
  Serial.println(F("All off"));
  FastLED.clear(true);
  delay(2000);
}

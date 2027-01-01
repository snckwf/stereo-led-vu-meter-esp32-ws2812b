// =====================================================================
//  Breadboard test 4 - the three buttons: MODE, THEME, SOURCE
//  Board: ESP32 DevKit WROOM-32D   FQBN: esp32:esp32:esp32
//  Libraries: none
//  Same pins and times as stereo_vu_meter (config.h, buttons.cpp).
//
//  Each button between the GPIO and GND, no resistors (internal pull-ups):
//  P1 MODE -> GPIO32    P2 THEME -> GPIO27    P3 SOURCE -> GPIO23
//  Serial monitor: 115200
// =====================================================================
#include <Arduino.h>

constexpr uint32_t DEBOUNCE_MS   = 30;
constexpr uint32_t LONG_PRESS_MS = 600;
constexpr uint32_t COMBO_MS      = 3000;

struct Button {
  uint8_t pin;
  const char *name;
  const char *shortAction;      // what the firmware does, nullptr = nothing
  const char *longAction;
  bool pressed;                 // after the debounce
  bool raw;
  bool longDone;
  bool inCombo;                 // P1 and P2 pressed together: no single event
  uint32_t msChange, msPressed;
  uint32_t edges;               // raw transitions since the last stable state
};

Button buttons[3] = {
  { 32, "P1 MODE",   "next mode",         "brightness -", false, false, false, false, 0, 0, 0 },
  { 27, "P2 THEME",  "next theme",        "brightness +", false, false, false, false, 0, 0, 0 },
  { 23, "P3 SOURCE", "source LINE <-> MIC", nullptr,      false, false, false, false, 0, 0, 0 },
};
uint32_t msCombo = 0;
bool comboDone = false;
// P1 or P2 held at start-up: the firmware ignores both until both are released
bool waitRelease = false;

void service(Button &b, uint32_t ms) {
  bool now = digitalRead(b.pin) == LOW;
  if (now != b.raw) {
    b.raw = now;
    b.msChange = ms;
    b.edges++;
  }
  if (b.raw == b.pressed) {
    if (b.edges && ms - b.msChange >= DEBOUNCE_MS) {
      Serial.printf("%-9s  disturbance: %lu edges, no press\n", b.name, (unsigned long)b.edges);
      b.edges = 0;
    }
  } else if (ms - b.msChange >= DEBOUNCE_MS) {
    b.pressed = b.raw;
    uint32_t bounces = b.edges - 1;
    b.edges = 0;
    if (b.pressed) {
      b.msPressed = ms;
      b.longDone = false;
      b.inCombo = waitRelease && b.longAction;     // P1 and P2 only
      Serial.printf("%-9s  PRESSED   (bounces %lu)\n", b.name, (unsigned long)bounces);
    } else {
      Serial.printf("%-9s  released  (bounces %lu) after %lu ms\n", b.name, (unsigned long)bounces,
                    (unsigned long)(ms - b.msPressed));
      if (!b.longDone && !b.inCombo) Serial.printf("           -> firmware: %s\n", b.shortAction);
    }
  }
  if (b.pressed && b.longAction && !b.longDone && !b.inCombo && ms - b.msPressed >= LONG_PRESS_MS) {
    b.longDone = true;
    Serial.printf("           -> firmware: %s (repeats while held)\n", b.longAction);
  }
}

void serviceCombo(uint32_t ms) {
  Button &p1 = buttons[0], &p2 = buttons[1];
  if (waitRelease) {
    if (!p1.pressed && !p2.pressed) waitRelease = false;
    msCombo = ms;
    return;
  }
  if (!(p1.pressed && p2.pressed)) {
    msCombo = ms;
    comboDone = false;
    return;
  }
  p1.inCombo = p2.inCombo = true;
  if (!comboDone && ms - msCombo >= COMBO_MS) {
    comboDone = true;
    Serial.println(F("P1 + P2 for 3 s\n           -> firmware: auto-gain <-> fixed scale"));
  }
}

void setup() {
  Serial.begin(115200);
  for (Button &b : buttons) pinMode(b.pin, INPUT_PULLUP);
  delay(300);
  Serial.println();
  Serial.println(F("Test 4: buttons. State at start-up:"));
  for (Button &b : buttons) {
    bool low = digitalRead(b.pin) == LOW;
    b.raw = b.pressed = low;
    b.msChange = b.msPressed = millis();
    Serial.printf("  %-9s GPIO%u  %s\n", b.name, b.pin, low ? "PRESSED or shorted to GND" : "free");
  }
  waitRelease = buttons[0].pressed || buttons[1].pressed;
  buttons[0].inCombo = buttons[1].inCombo = waitRelease;
}

void loop() {
  uint32_t ms = millis();
  for (Button &b : buttons) service(b, ms);
  serviceCombo(ms);
}

// =====================================================================
//  STEREO VU METER 32x8 - ESP32 firmware
//  Date: 29/11/2026
//  Project: https://www.emgi.it
//  Board: ESP32 DevKit WROOM-32D   FQBN: esp32:esp32:esp32   esp32 core 4.0.0-alpha1 (ESP-IDF 6.0)
//  Libraries: FastLED (4 RMT lines), arduinoFFT, Preferences, IDF i2s_std driver
//
//  WIRING
//  | Signal                          | ESP32  | Notes                                       |
//  |---------------------------------|--------|---------------------------------------------|
//  | PCM1808 SCKI (MCLK 24.576 MHz)  | GPIO0  | I2S0, APLL, 512 x 48 kHz; short wire        |
//  | PCM1808 BCK                     | GPIO26 |                                             |
//  | PCM1808 LRCK                    | GPIO25 |                                             |
//  | PCM1808 DOUT                    | GPIO33 | I2S0 data input                             |
//  | PCM1808 FMT, MD0, MD1           | GND    | I2S format, PCM1808 slave                   |
//  | INMP441 SCK (both)              | GPIO14 | I2S1                                        |
//  | INMP441 WS  (both)              | GPIO13 |                                             |
//  | INMP441 SD  (both)              | GPIO4  | L/R left mic = GND, right = 3.3 V           |
//  | Panel 1 DIN                     | GPIO16 | -> 74AHCT125 1A/1Y -> 330 ohm -> DIN        |
//  | Panel 2 DIN                     | GPIO17 | -> 74AHCT125 2A/2Y -> 330 ohm -> DIN        |
//  | Panel 3 DIN                     | GPIO18 | -> 74AHCT125 3A/3Y -> 330 ohm -> DIN        |
//  | Panel 4 DIN                     | GPIO19 | -> 74AHCT125 4A/4Y -> 330 ohm -> DIN        |
//  | P1 MODE                         | GPIO32 | to GND, INPUT_PULLUP                        |
//  | P2 THEME                        | GPIO27 | to GND, INPUT_PULLUP                        |
//  | P3 SOURCE                       | GPIO23 | to GND, INPUT_PULLUP                        |
//
//  Buttons: P1 short = mode+, P1 long = brightness -, P2 short = theme+, P2 long = brightness +,
//            P3 short = source LIN <-> MIC, P1+P2 held 3 s = auto-gain <-> fixed scale.
//  P1 pressed at power-up = panel test.
//  Serial 115200: c = calibration on/off, m<n> = mode, t<n> = theme, s = source, h = help.
//
//  Architecture: audio task on core 0 (I2S DMA, levels, FFT, hits/BPM);
//  graphics in the loop on core 1 at ~80 fps, data exchanged under spinlock.
// =====================================================================
#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "audio.h"
#include "matrix.h"
#include "themes.h"
#include "modes.h"
#include "light_shows.h"
#include "buttons.h"
#include "memory.h"

// ---------------- general state ----------------
Impostazioni imp;
DatiAudio audio;
uint8_t modoEffettivo = 0;     // mode actually drawn (different from imp.modo in the show)
uint32_t usUltimoFrame = 0;
uint32_t msUltimoFrame = 0;
uint32_t contaFrame = 0, fpsMisurati = 0, msFps = 0;

// calibration over serial
bool calibrazione = false;
uint32_t msCalibrazione = 0;
char rigaSeriale[16];
uint8_t lungRiga = 0;
uint32_t msUltimoCarattere = 0;

// start-up test
enum FaseTest : uint8_t { TEST_NO, TEST_COLORI, TEST_SCANSIONE };
FaseTest faseTest = TEST_NO;
uint32_t msTest = 0;
int xTest = 0;

// ---------------- utilities ----------------
void applicaFFT() { audioImpostaFFT(imp.modo >= 13); }

void cambiaModo(uint8_t m, uint32_t ms) {
  imp.modo = (m < 1 || m > NUM_MODI) ? 1 : m;
  applicaFFT();
  char t[6];
  snprintf(t, sizeof(t), "M%u", imp.modo);
  overlayTesto(t, ms);
  memoriaModificata(imp, ms);
  Serial.printf("Mode %u: %s\n", imp.modo, modoNome(imp.modo));
}

void cambiaTema(uint8_t t, uint32_t ms) {
  imp.tema = t % NUM_TEMI;
  temiImposta(imp.tema);
  char s[6];
  snprintf(s, sizeof(s), "T%u", imp.tema + 1);
  overlayTesto(s, ms);
  memoriaModificata(imp, ms);
  Serial.printf("Theme %u: %s\n", imp.tema + 1, temaNome(imp.tema));
}

void cambiaLuminosita(int delta, uint32_t ms) {
  int l = (int)imp.luminosita + delta;
  l = l < 0 ? 0 : (l >= NUM_LIVELLI_LUM ? NUM_LIVELLI_LUM - 1 : l);
  imp.luminosita = (uint8_t)l;
  overlayLuminosita(imp.luminosita, ms);
  memoriaModificata(imp, ms);
  Serial.printf("Brightness %u/8\n", imp.luminosita + 1);
}

void cambiaSorgente(uint32_t ms) {
  imp.sorgente = (imp.sorgente == SORG_LIN) ? SORG_MIC : SORG_LIN;
  audioImpostaSorgente(imp.sorgente);
  overlayTesto(imp.sorgente == SORG_LIN ? "LIN" : "MIC", ms);
  memoriaModificata(imp, ms);
  Serial.printf("Source: %s\n", imp.sorgente == SORG_LIN ? "LINE (PCM1808)" : "MICROPHONES (INMP441)");
}

void cambiaAuto(uint32_t ms) {
  imp.autoGuadagno = !imp.autoGuadagno;
  audioImpostaAuto(imp.autoGuadagno);
  overlayTesto(imp.autoGuadagno ? "AUTO" : "FIXED", ms);
  memoriaModificata(imp, ms);
  Serial.printf("Gain: %s\n", imp.autoGuadagno ? "AUTOMATIC" : "FIXED SCALE");
}

// ---------------- serial ----------------
void stampaAiuto() {
  Serial.println(F("--- Stereo VU meter 32x8: commands ---"));
  Serial.println(F("  c      calibration on/off (dBFS L/R, gain, BPM, fps every 200 ms)"));
  Serial.println(F("  m<n>   mode 1..24   (e.g. m13)"));
  Serial.println(F("  t<n>   theme 1..6   (e.g. t2)"));
  Serial.println(F("  s      source LIN <-> MIC"));
  Serial.println(F("  h      this help"));
  Serial.printf("Now: mode %u (%s), theme %u (%s), brightness %u/8, source %s, %s\n",
                imp.modo, modoNome(imp.modo), imp.tema + 1, temaNome(imp.tema), imp.luminosita + 1,
                imp.sorgente == SORG_LIN ? "LIN" : "MIC", imp.autoGuadagno ? "auto-gain" : "fixed scale");
}

void eseguiComando(const char *r, uint32_t ms) {
  while (*r == ' ') r++;
  if (!*r) return;
  char c = (char)tolower(*r);
  int n = atoi(r + 1);
  switch (c) {
    case 'c':
      calibrazione = !calibrazione;
      Serial.printf("Calibration %s\n", calibrazione ? "ON" : "off");
      break;
    case 'm':
      if (n >= 1 && n <= NUM_MODI) cambiaModo((uint8_t)n, ms);
      else Serial.println(F("Mode from 1 to 24 (e.g. m5)"));
      break;
    case 't':
      if (n >= 1 && n <= NUM_TEMI) cambiaTema((uint8_t)(n - 1), ms);
      else Serial.println(F("Theme from 1 to 6 (e.g. t3)"));
      break;
    case 's': cambiaSorgente(ms); break;
    case 'h': case '?': stampaAiuto(); break;
    default: Serial.println(F("Unknown command, 'h' for help")); break;
  }
}

void servizioSeriale(uint32_t ms) {
  while (Serial.available()) {
    char c = (char)Serial.read();
    msUltimoCarattere = ms;
    if (c == '\n' || c == '\r') {
      rigaSeriale[lungRiga] = 0;
      eseguiComando(rigaSeriale, ms);
      lungRiga = 0;
    } else if (lungRiga < sizeof(rigaSeriale) - 1) {
      rigaSeriale[lungRiga++] = c;
    }
  }
  // monitor without line ending: the command starts after a 300 ms pause
  if (lungRiga > 0 && ms - msUltimoCarattere > 300) {
    rigaSeriale[lungRiga] = 0;
    eseguiComando(rigaSeriale, ms);
    lungRiga = 0;
  }
}

void stampaCalibrazione(uint32_t ms) {
  if (!calibrazione || ms - msCalibrazione < CALIBRAZIONE_MS) return;
  msCalibrazione = ms;
  Serial.printf("%s | L %6.1f pk %6.1f | R %6.1f pk %6.1f dBFS (raw L %6.1f R %6.1f)%s | gain %+5.1f dB %s"
                " | BPM %5.1f %s hits %lu | fps %lu audio %lu/s | mode %u\n",
                audio.sorgente == SORG_LIN ? "LIN" : "MIC",
                audio.rmsDb[0], audio.piccoDb[0], audio.rmsDb[1], audio.piccoDb[1],
                audio.rmsGrezzoDb[0], audio.rmsGrezzoDb[1], audio.gate ? " GATE" : "",
                audio.guadagnoDb, imp.autoGuadagno ? "AUTO" : "FIXED",
                audio.bpm, audio.aggancio ? "locked" : "free", (unsigned long)audio.contatoreColpi,
                (unsigned long)fpsMisurati, (unsigned long)audioBlocchiAlSecondo(), modoEffettivo);
}

// ---------------- panel test ----------------
void avviaTest(uint32_t ms) {
  faseTest = TEST_COLORI;
  msTest = ms;
  xTest = 0;
  Serial.println(F("=== PANEL TEST (P1 pressed at power-up) ==="));
  for (int p = 0; p < NUM_PANNELLI; p++) {
    const Pannello &P = PANNELLI[p];
    Serial.printf("Panel %d: GPIO%u, columns %u-%u, rows %u-%u, rotation %u, serpentine %s\n",
                  p + 1, P.gpio, P.offsetX, P.offsetX + 7, P.offsetY, P.offsetY + 7, P.rotazione,
                  P.serpentina ? "yes" : "no");
  }
  Serial.println(F("Colours: panel 1 red, 2 green, 3 blue, 4 yellow, with the number in white."));
}

void disegnaTest(uint32_t ms) {
  static const CRGB COLORI[4] = { CRGB(120, 0, 0), CRGB(0, 120, 0), CRGB(0, 0, 140), CRGB(110, 90, 0) };
  scenaPulisci();
  if (faseTest == TEST_COLORI) {
    for (int p = 0; p < NUM_PANNELLI; p++) {
      const Pannello &P = PANNELLI[p];
      for (int x = 0; x < 8; x++)
        for (int y = 0; y < 8; y++) scenaPixel(P.offsetX + x, P.offsetY + y, COLORI[p & 3]);
      char n[2] = { (char)('1' + p), 0 };
      // digit in the centre of the panel; LED 0 (first of the line) is lit in white
      scenaTesto(P.offsetX + 3, P.offsetY + 6, n, CRGB(200, 200, 200));
    }
    if (ms - msTest >= TEST_COLORI_MS) {
      faseTest = TEST_SCANSIONE;
      msTest = ms;
      xTest = 0;
      Serial.println(F("Scan of the bottom row, x = 0..31:"));
    }
  } else if (faseTest == TEST_SCANSIONE) {
    scenaPixel(xTest, 0, CRGB(200, 200, 200));
    if (ms - msTest >= TEST_SCANSIONE_MS) {
      uint8_t linea, indice;
      matriceMappa(xTest, 0, linea, indice);
      if (linea < NUM_PANNELLI)
        Serial.printf("  x=%2d y=0 -> panel %u (GPIO%u) LED %u\n", xTest, linea + 1, PANNELLI[linea].gpio, indice);
      else
        Serial.printf("  x=%2d y=0 -> no panel!\n", xTest);
      msTest = ms;
      xTest++;
      if (xTest >= MATRICE_L) {
        faseTest = TEST_NO;
        modoEffettivo = 0;
        Serial.println(F("=== FINE TEST ==="));
      }
    }
  }
}

// ---------------- idle animation (silence > 30 s) ----------------
void disegnaAttesa(uint32_t ms) {
  scenaPulisci();
  float t = (float)ms * 0.0006f;
  float respiro = 0.5f + 0.5f * sinf((float)ms * 0.0012f);
  for (int x = 0; x < MATRICE_L; x++) {
    float y = 3.5f + 2.2f * sinf((float)x * 0.28f + t);
    int yi = (int)(y + 0.5f);
    scenaPixel(x, yi, temaColore((uint8_t)(x * 8), (uint8_t)(60 + 120 * respiro)));
  }
}

// ---------------- setup / loop ----------------
void setup() {
  Serial.begin(SERIALE_BAUD);
  WiFi.mode(WIFI_OFF);   // no WiFi
  btStop();              // no Bluetooth

  pulsantiInizia();
  memoriaCarica(imp);
  temiImposta(imp.tema);
  matriceInizia();
  matriceLuminosita(LIVELLI_LUM[imp.luminosita]);

  audioImpostaSorgente(imp.sorgente);
  audioImpostaAuto(imp.autoGuadagno);
  applicaFFT();
  audioInizia();

  Serial.println();
  Serial.println(F("Stereo VU meter 32x8 - starting"));
  stampaAiuto();

  uint32_t ms = millis();
  if (pulsanteP1Premuto()) avviaTest(ms);
  usUltimoFrame = micros();
  msUltimoFrame = ms;
  msFps = ms;
}

void loop() {
  uint32_t ms = millis();

  servizioSeriale(ms);

  switch (pulsantiServizio(ms)) {
    case EV_MODO_SUCC:     cambiaModo(imp.modo % NUM_MODI + 1, ms); break;
    case EV_TEMA_SUCC:     cambiaTema((imp.tema + 1) % NUM_TEMI, ms); break;
    case EV_LUM_MENO:      cambiaLuminosita(-1, ms); break;
    case EV_LUM_PIU:       cambiaLuminosita(+1, ms); break;
    case EV_SORGENTE:      cambiaSorgente(ms); break;
    case EV_AUTO_GUADAGNO: cambiaAuto(ms); break;
    default: break;
  }
  memoriaServizio(ms);

  // ---- graphics frame at ~80 fps (no delay: the time is checked) ----
  uint32_t us = micros();
  if (us - usUltimoFrame < FRAME_US) return;
  usUltimoFrame += FRAME_US;
  if (us - usUltimoFrame > FRAME_US * 4) usUltimoFrame = us;   // recovery after a long delay
  float dt = (float)(ms - msUltimoFrame);
  if (dt < 1.0f) dt = 1.0f;
  if (dt > 100.0f) dt = 100.0f;
  msUltimoFrame = ms;

  audioLeggi(audio);
  // millis() read AFTER the copy: the audio task may have written a time newer than ms,
  // and ms - msUltimoSuono would wrap around (a false silence that also clears the peaks)
  const uint32_t silenzio = millis() - audio.msUltimoSuono;
  livelliAggiorna(audio, dt);
  temiAggiorna(ms);

  uint8_t lum = LIVELLI_LUM[imp.luminosita];
  if (faseTest != TEST_NO) {
    disegnaTest(ms);
  } else if (silenzio > SILENZIO_MS && !overlayAttivo(ms)) {
    // long silence: minimum brightness and light animation
    disegnaAttesa(ms);
    lum = LIVELLI_LUM[0];
    modoEffettivo = 0;
  } else {
    static bool showAttivo = false;
    uint8_t m = imp.modo;
    if (m == NUM_MODI) {
      if (!showAttivo) { showAzzera(audio, ms); showAttivo = true; }   // the show starts again from the first one
      m = showAggiorna(audio, ms);
    } else {
      showAttivo = false;
    }
    if (m != modoEffettivo) {
      modiAzzera();
      giochiAzzera();
      modoEffettivo = m;
    }
    if (m <= NUM_MODI_BARRE) modiDisegna(m, ms);
    else giochiDisegna(m, audio, ms, dt);
  }
  matriceLuminosita(lum);
  matriceMostra(ms);

  contaFrame++;
  if (ms - msFps >= 1000) {
    fpsMisurati = contaFrame;
    contaFrame = 0;
    msFps = ms;
  }
  stampaCalibrazione(ms);
}

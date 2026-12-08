// =====================================================================
//  VU METER STEREO 32x8 - firmware ESP32
//  Data: 29/11/2026   Autore: Massi (firmware scritto con Claude Code)
//  Progetto: https://www.emgi.it
//  Scheda: ESP32 DevKit WROOM-32D   FQBN: esp32:esp32:esp32   core esp32 4.0.0-alpha1 (ESP-IDF 6.0)
//  Librerie: FastLED (4 linee RMT), arduinoFFT, Preferences, driver i2s_std dell'IDF
//
//  COLLEGAMENTI
//  | Segnale                         | ESP32  | Note                                        |
//  |---------------------------------|--------|---------------------------------------------|
//  | PCM1808 SCKI (MCLK 12,288 MHz)  | GPIO0  | I2S0, 256 x 48 kHz                          |
//  | PCM1808 BCK                     | GPIO26 |                                             |
//  | PCM1808 LRCK                    | GPIO25 |                                             |
//  | PCM1808 DOUT                    | GPIO33 | ingresso dati I2S0                          |
//  | PCM1808 FMT, MD0, MD1           | GND    | formato I2S, PCM1808 slave                  |
//  | INMP441 SCK (entrambi)          | GPIO14 | I2S1                                        |
//  | INMP441 WS  (entrambi)          | GPIO13 |                                             |
//  | INMP441 SD  (entrambi)          | GPIO4  | L/R mic sinistro = GND, destro = 3,3 V      |
//  | Pannello 1 DIN                  | GPIO16 | -> 74AHCT125 1A/1Y -> 330 ohm -> DIN        |
//  | Pannello 2 DIN                  | GPIO17 | -> 74AHCT125 2A/2Y -> 330 ohm -> DIN        |
//  | Pannello 3 DIN                  | GPIO18 | -> 74AHCT125 3A/3Y -> 330 ohm -> DIN        |
//  | Pannello 4 DIN                  | GPIO19 | -> 74AHCT125 4A/4Y -> 330 ohm -> DIN        |
//  | P1 MODO                         | GPIO32 | verso GND, INPUT_PULLUP                     |
//  | P2 TEMA                         | GPIO27 | verso GND, INPUT_PULLUP                     |
//  | P3 SORGENTE                     | GPIO23 | verso GND, INPUT_PULLUP                     |
//
//  Pulsanti: P1 breve = modo+, P1 lunga = luminosita' -, P2 breve = tema+, P2 lunga = luminosita' +,
//            P3 breve = sorgente LIN <-> MIC, P1+P2 tenuti 3 s = auto-guadagno <-> scala fissa.
//  P1 premuto all'accensione = test dei pannelli.
//  Seriale 115200: c = calibrazione on/off, m<n> = modo, t<n> = tema, s = sorgente, h = aiuto.
//
//  Architettura: task audio sul core 0 (I2S DMA, livelli, FFT, colpi/BPM);
//  grafica nel loop sul core 1 a ~80 fps, dati scambiati sotto spinlock.
// =====================================================================
#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "audio.h"
#include "matrice.h"
#include "temi.h"
#include "modi.h"
#include "giochi.h"
#include "pulsanti.h"
#include "memoria.h"

// ---------------- stato generale ----------------
Impostazioni imp;
DatiAudio audio;
uint8_t modoEffettivo = 0;     // modo disegnato davvero (diverso da imp.modo nello show)
uint32_t usUltimoFrame = 0;
uint32_t msUltimoFrame = 0;
uint32_t contaFrame = 0, fpsMisurati = 0, msFps = 0;

// calibrazione su seriale
bool calibrazione = false;
uint32_t msCalibrazione = 0;
char rigaSeriale[16];
uint8_t lungRiga = 0;
uint32_t msUltimoCarattere = 0;

// test all'avvio
enum FaseTest : uint8_t { TEST_NO, TEST_COLORI, TEST_SCANSIONE };
FaseTest faseTest = TEST_NO;
uint32_t msTest = 0;
int xTest = 0;

// ---------------- utilita' ----------------
void applicaFFT() { audioImpostaFFT(imp.modo >= 13); }

void cambiaModo(uint8_t m, uint32_t ms) {
  imp.modo = (m < 1 || m > NUM_MODI) ? 1 : m;
  applicaFFT();
  char t[6];
  snprintf(t, sizeof(t), "M%u", imp.modo);
  overlayTesto(t, ms);
  memoriaModificata(imp, ms);
  Serial.printf("Modo %u: %s\n", imp.modo, modoNome(imp.modo));
}

void cambiaTema(uint8_t t, uint32_t ms) {
  imp.tema = t % NUM_TEMI;
  temiImposta(imp.tema);
  char s[6];
  snprintf(s, sizeof(s), "T%u", imp.tema + 1);
  overlayTesto(s, ms);
  memoriaModificata(imp, ms);
  Serial.printf("Tema %u: %s\n", imp.tema + 1, temaNome(imp.tema));
}

void cambiaLuminosita(int delta, uint32_t ms) {
  int l = (int)imp.luminosita + delta;
  l = l < 0 ? 0 : (l >= NUM_LIVELLI_LUM ? NUM_LIVELLI_LUM - 1 : l);
  imp.luminosita = (uint8_t)l;
  overlayLuminosita(imp.luminosita, ms);
  memoriaModificata(imp, ms);
  Serial.printf("Luminosita' %u/8\n", imp.luminosita + 1);
}

void cambiaSorgente(uint32_t ms) {
  imp.sorgente = (imp.sorgente == SORG_LIN) ? SORG_MIC : SORG_LIN;
  audioImpostaSorgente(imp.sorgente);
  overlayTesto(imp.sorgente == SORG_LIN ? "LIN" : "MIC", ms);
  memoriaModificata(imp, ms);
  Serial.printf("Sorgente: %s\n", imp.sorgente == SORG_LIN ? "LINEA (PCM1808)" : "MICROFONI (INMP441)");
}

void cambiaAuto(uint32_t ms) {
  imp.autoGuadagno = !imp.autoGuadagno;
  audioImpostaAuto(imp.autoGuadagno);
  overlayTesto(imp.autoGuadagno ? "AUTO" : "FISSO", ms);
  memoriaModificata(imp, ms);
  Serial.printf("Guadagno: %s\n", imp.autoGuadagno ? "AUTOMATICO" : "SCALA FISSA");
}

// ---------------- seriale ----------------
void stampaAiuto() {
  Serial.println(F("--- VU Meter Stereo 32x8: comandi ---"));
  Serial.println(F("  c      calibrazione on/off (dBFS L/R, guadagno, BPM, fps ogni 200 ms)"));
  Serial.println(F("  m<n>   modo 1..24   (es. m13)"));
  Serial.println(F("  t<n>   tema 1..6    (es. t2)"));
  Serial.println(F("  s      sorgente LIN <-> MIC"));
  Serial.println(F("  h      questo aiuto"));
  Serial.printf("Ora: modo %u (%s), tema %u (%s), luminosita' %u/8, sorgente %s, %s\n",
                imp.modo, modoNome(imp.modo), imp.tema + 1, temaNome(imp.tema), imp.luminosita + 1,
                imp.sorgente == SORG_LIN ? "LIN" : "MIC", imp.autoGuadagno ? "auto-guadagno" : "scala fissa");
}

void eseguiComando(const char *r, uint32_t ms) {
  while (*r == ' ') r++;
  if (!*r) return;
  char c = (char)tolower(*r);
  int n = atoi(r + 1);
  switch (c) {
    case 'c':
      calibrazione = !calibrazione;
      Serial.printf("Calibrazione %s\n", calibrazione ? "ATTIVA" : "spenta");
      break;
    case 'm':
      if (n >= 1 && n <= NUM_MODI) cambiaModo((uint8_t)n, ms);
      else Serial.println(F("Modo da 1 a 24 (es. m5)"));
      break;
    case 't':
      if (n >= 1 && n <= NUM_TEMI) cambiaTema((uint8_t)(n - 1), ms);
      else Serial.println(F("Tema da 1 a 6 (es. t3)"));
      break;
    case 's': cambiaSorgente(ms); break;
    case 'h': case '?': stampaAiuto(); break;
    default: Serial.println(F("Comando sconosciuto, 'h' per l'aiuto")); break;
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
  // monitor senza fine riga: il comando parte dopo 300 ms di pausa
  if (lungRiga > 0 && ms - msUltimoCarattere > 300) {
    rigaSeriale[lungRiga] = 0;
    eseguiComando(rigaSeriale, ms);
    lungRiga = 0;
  }
}

void stampaCalibrazione(uint32_t ms) {
  if (!calibrazione || ms - msCalibrazione < CALIBRAZIONE_MS) return;
  msCalibrazione = ms;
  Serial.printf("%s | L %6.1f pk %6.1f | R %6.1f pk %6.1f dBFS (grezzo L %6.1f R %6.1f)%s | guad %+5.1f dB %s"
                " | BPM %5.1f %s colpi %lu | fps %lu audio %lu/s | modo %u\n",
                audio.sorgente == SORG_LIN ? "LIN" : "MIC",
                audio.rmsDb[0], audio.piccoDb[0], audio.rmsDb[1], audio.piccoDb[1],
                audio.rmsGrezzoDb[0], audio.rmsGrezzoDb[1], audio.gate ? " GATE" : "",
                audio.guadagnoDb, imp.autoGuadagno ? "AUTO" : "FISSO",
                audio.bpm, audio.aggancio ? "agganciati" : "liberi", (unsigned long)audio.contatoreColpi,
                (unsigned long)fpsMisurati, (unsigned long)audioBlocchiAlSecondo(), modoEffettivo);
}

// ---------------- test dei pannelli ----------------
void avviaTest(uint32_t ms) {
  faseTest = TEST_COLORI;
  msTest = ms;
  xTest = 0;
  Serial.println(F("=== TEST PANNELLI (P1 premuto all'accensione) ==="));
  for (int p = 0; p < NUM_PANNELLI; p++) {
    const Pannello &P = PANNELLI[p];
    Serial.printf("Pannello %d: GPIO%u, colonne %u-%u, righe %u-%u, rotazione %u, serpentina %s\n",
                  p + 1, P.gpio, P.offsetX, P.offsetX + 7, P.offsetY, P.offsetY + 7, P.rotazione,
                  P.serpentina ? "si" : "no");
  }
  Serial.println(F("Colori: pannello 1 rosso, 2 verde, 3 blu, 4 giallo, con il numero in bianco."));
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
      // cifra al centro del pannello; il LED 0 (primo della linea) e' acceso in bianco
      scenaTesto(P.offsetX + 3, P.offsetY + 6, n, CRGB(200, 200, 200));
    }
    if (ms - msTest >= TEST_COLORI_MS) {
      faseTest = TEST_SCANSIONE;
      msTest = ms;
      xTest = 0;
      Serial.println(F("Scansione della riga in basso, x = 0..31:"));
    }
  } else if (faseTest == TEST_SCANSIONE) {
    scenaPixel(xTest, 0, CRGB(200, 200, 200));
    if (ms - msTest >= TEST_SCANSIONE_MS) {
      uint8_t linea, indice;
      matriceMappa(xTest, 0, linea, indice);
      if (linea < NUM_PANNELLI)
        Serial.printf("  x=%2d y=0 -> pannello %u (GPIO%u) LED %u\n", xTest, linea + 1, PANNELLI[linea].gpio, indice);
      else
        Serial.printf("  x=%2d y=0 -> nessun pannello!\n", xTest);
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

// ---------------- animazione di attesa (silenzio > 30 s) ----------------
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
  WiFi.mode(WIFI_OFF);   // niente WiFi
  btStop();              // niente Bluetooth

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
  Serial.println(F("VU Meter Stereo 32x8 - avvio"));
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

  // ---- frame grafico a ~80 fps (niente delay: si controlla il tempo) ----
  uint32_t us = micros();
  if (us - usUltimoFrame < FRAME_US) return;
  usUltimoFrame += FRAME_US;
  if (us - usUltimoFrame > FRAME_US * 4) usUltimoFrame = us;   // recupero dopo un ritardo lungo
  float dt = (float)(ms - msUltimoFrame);
  if (dt < 1.0f) dt = 1.0f;
  if (dt > 100.0f) dt = 100.0f;
  msUltimoFrame = ms;

  audioLeggi(audio);
  livelliAggiorna(audio, dt);
  temiAggiorna(ms);

  uint8_t lum = LIVELLI_LUM[imp.luminosita];
  if (faseTest != TEST_NO) {
    disegnaTest(ms);
  } else if (ms - audio.msUltimoSuono > SILENZIO_MS && !overlayAttivo(ms)) {
    // silenzio lungo: luminosita' minima e animazione leggera
    disegnaAttesa(ms);
    lum = LIVELLI_LUM[0];
    modoEffettivo = 0;
  } else {
    static bool showAttivo = false;
    uint8_t m = imp.modo;
    if (m == NUM_MODI) {
      if (!showAttivo) { showAzzera(audio, ms); showAttivo = true; }   // lo show riparte dal primo gioco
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

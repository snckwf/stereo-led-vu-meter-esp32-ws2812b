// =====================================================================
//  matrice.cpp - uscita LED: 4 pannelli 8x8 WS2812B su 4 GPIO separati (FastLED, RMT)
//  Limite di corrente software 5 V / 4000 mA (FastLED.setMaxPowerInVoltsAndMilliamps).
// =====================================================================
#include "matrice.h"
#include <string.h>

CRGB scena[MATRICE_L][MATRICE_H];

namespace {

CRGB linee[NUM_PANNELLI][LED_PER_PANNELLO];
CRGB uscita[MATRICE_L][MATRICE_H];
uint8_t mappaLinea[MATRICE_L][MATRICE_H];
uint8_t mappaIndice[MATRICE_L][MATRICE_H];

// Messaggio sovrapposto
enum TipoOverlay : uint8_t { OV_NESSUNO, OV_TESTO, OV_LUM };
TipoOverlay tipoOverlay = OV_NESSUNO;
char testoOverlay[8] = "";
uint8_t livelloOverlay = 0;
uint32_t msFineOverlay = 0;

// Font 3x5: 5 righe dall'alto, 3 bit per riga (4 = sinistra, 2 = centro, 1 = destra)
struct Glifo { char c; uint8_t r[5]; };
const Glifo FONT[] = {
  { '0', { 7, 5, 5, 5, 7 } }, { '1', { 2, 6, 2, 2, 7 } }, { '2', { 7, 1, 7, 4, 7 } },
  { '3', { 7, 1, 7, 1, 7 } }, { '4', { 5, 5, 7, 1, 1 } }, { '5', { 7, 4, 7, 1, 7 } },
  { '6', { 7, 4, 7, 5, 7 } }, { '7', { 7, 1, 1, 1, 1 } }, { '8', { 7, 5, 7, 5, 7 } },
  { '9', { 7, 5, 7, 1, 7 } },
  { 'A', { 2, 5, 7, 5, 5 } }, { 'B', { 6, 5, 6, 5, 6 } }, { 'C', { 3, 4, 4, 4, 3 } },
  { 'D', { 6, 5, 5, 5, 6 } }, { 'E', { 7, 4, 6, 4, 7 } }, { 'F', { 7, 4, 6, 4, 4 } },
  { 'G', { 3, 4, 5, 5, 3 } }, { 'H', { 5, 5, 7, 5, 5 } }, { 'I', { 7, 2, 2, 2, 7 } },
  { 'J', { 1, 1, 1, 5, 2 } }, { 'K', { 5, 5, 6, 5, 5 } }, { 'L', { 4, 4, 4, 4, 7 } },
  { 'M', { 5, 7, 7, 5, 5 } }, { 'N', { 6, 5, 5, 5, 5 } }, { 'O', { 2, 5, 5, 5, 2 } },
  { 'P', { 6, 5, 6, 4, 4 } }, { 'Q', { 2, 5, 5, 7, 3 } }, { 'R', { 6, 5, 6, 5, 5 } },
  { 'S', { 3, 4, 2, 1, 6 } }, { 'T', { 7, 2, 2, 2, 2 } }, { 'U', { 5, 5, 5, 5, 7 } },
  { 'V', { 5, 5, 5, 5, 2 } }, { 'W', { 5, 5, 7, 7, 5 } }, { 'X', { 5, 5, 2, 5, 5 } },
  { 'Y', { 5, 5, 2, 2, 2 } }, { 'Z', { 7, 1, 2, 4, 7 } },
  { '-', { 0, 0, 7, 0, 0 } }, { '+', { 0, 2, 7, 2, 0 } }, { '.', { 0, 0, 0, 0, 2 } },
  { ' ', { 0, 0, 0, 0, 0 } },
};

const Glifo *cercaGlifo(char c) {
  if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
  for (const Glifo &g : FONT) if (g.c == c) return &g;
  return nullptr;
}

void testoSu(CRGB buf[MATRICE_L][MATRICE_H], int x, int yAlto, const char *s, const CRGB &c) {
  for (; *s; s++) {
    const Glifo *g = cercaGlifo(*s);
    if (g) {
      for (int r = 0; r < 5; r++) {
        for (int k = 0; k < 3; k++) {
          if (g->r[r] & (4 >> k)) {
            int px = x + k, py = yAlto - r;
            if (px >= 0 && px < MATRICE_L && py >= 0 && py < MATRICE_H) buf[px][py] = c;
          }
        }
      }
    }
    x += 4;
  }
}

// Calcola linea e indice di un pixel logico dalla tabella PANNELLI
bool calcolaMappa(int x, int y, uint8_t &linea, uint8_t &indice) {
  for (int p = 0; p < NUM_PANNELLI; p++) {
    const Pannello &P = PANNELLI[p];
    int lx = x - P.offsetX;
    int ly = y - P.offsetY;
    if (lx < 0 || lx > 7 || ly < 0 || ly > 7) continue;
    int alto = 7 - ly;               // riga contata dall'alto
    int col, riga;
    switch (P.rotazione) {
      case 90:  col = alto;     riga = 7 - lx;   break;
      case 180: col = 7 - lx;   riga = 7 - alto; break;
      case 270: col = 7 - alto; riga = lx;       break;
      default:  col = lx;       riga = alto;     break;
    }
    if (P.serpentina && (riga & 1)) col = 7 - col;
    linea = (uint8_t)p;
    indice = (uint8_t)(riga * 8 + col);
    return true;
  }
  return false;
}

} // namespace

void matriceInizia() {
  // Solo RMT: FastLED 3.10 sull'ESP32 ha anche un motore I2S parallelo (priorita' piu' alta per
  // alcuni chipset) che occuperebbe I2S0/I2S1, gia' usati dall'audio. Lo si esclude qui.
  bool soloRmt = FastLED.setExclusiveDriver(fl::Bus::RMT);
  Serial.printf("[LED] driver FastLED: %s\n", soloRmt ? "RMT esclusivo (4 canali)" : "ATTENZIONE: RMT non selezionabile");
  // Template FastLED: il pin deve essere una costante di compilazione (dalla tabella in config.h)
  FastLED.addLeds<WS2812B, PANNELLI[0].gpio, GRB>(linee[0], LED_PER_PANNELLO);
  FastLED.addLeds<WS2812B, PANNELLI[1].gpio, GRB>(linee[1], LED_PER_PANNELLO);
  FastLED.addLeds<WS2812B, PANNELLI[2].gpio, GRB>(linee[2], LED_PER_PANNELLO);
  FastLED.addLeds<WS2812B, PANNELLI[3].gpio, GRB>(linee[3], LED_PER_PANNELLO);
  FastLED.setMaxPowerInVoltsAndMilliamps(LED_VOLT, LED_MAX_MA);
  FastLED.setDither(DISABLE_DITHER);   // niente sfarfallio ai livelli bassi
  FastLED.setBrightness(LIVELLI_LUM[LUM_DEFAULT]);

  for (int x = 0; x < MATRICE_L; x++) {
    for (int y = 0; y < MATRICE_H; y++) {
      uint8_t l = 0xFF, i = 0;
      if (!calcolaMappa(x, y, l, i)) { l = 0xFF; i = 0; }
      mappaLinea[x][y] = l;
      mappaIndice[x][y] = i;
    }
  }
  scenaPulisci();
  for (int p = 0; p < NUM_PANNELLI; p++) fill_solid(linee[p], LED_PER_PANNELLO, CRGB::Black);
  FastLED.show();
}

void matriceLuminosita(uint8_t lum) { FastLED.setBrightness(lum); }

void matriceMostra(uint32_t ms) {
  memcpy(uscita, scena, sizeof(uscita));

  if (tipoOverlay != OV_NESSUNO && (int32_t)(ms - msFineOverlay) >= 0) tipoOverlay = OV_NESSUNO;
  if (tipoOverlay != OV_NESSUNO) {
    // sfondo scurito, poi il messaggio in bianco
    for (int x = 0; x < MATRICE_L; x++)
      for (int y = 0; y < MATRICE_H; y++) uscita[x][y].nscale8(40);
    if (tipoOverlay == OV_TESTO) {
      int w = larghezzaTesto(testoOverlay);
      int x0 = (MATRICE_L - w) / 2;
      for (int x = x0 - 1; x <= x0 + w; x++)
        for (int y = 1; y <= 7; y++)
          if (x >= 0 && x < MATRICE_L) uscita[x][y] = CRGB::Black;
      testoSu(uscita, x0, 6, testoOverlay, CRGB(220, 220, 220));
    } else {
      // barretta: 8 segmenti da 4 colonne, righe 2..5
      for (int x = 0; x < MATRICE_L; x++) {
        int seg = x / 4;
        bool acceso = seg <= livelloOverlay;
        bool bordo = (x % 4) == 3;
        for (int y = 2; y <= 5; y++)
          uscita[x][y] = bordo ? CRGB::Black : (acceso ? CRGB(220, 220, 220) : CRGB(18, 18, 18));
      }
    }
  }

  for (int x = 0; x < MATRICE_L; x++) {
    for (int y = 0; y < MATRICE_H; y++) {
      uint8_t l = mappaLinea[x][y];
      if (l < NUM_PANNELLI) linee[l][mappaIndice[x][y]] = uscita[x][y];
    }
  }
  FastLED.show();
}

void scenaPulisci() { memset(scena, 0, sizeof(scena)); }

void scenaSfuma(uint8_t q) {
  for (int x = 0; x < MATRICE_L; x++)
    for (int y = 0; y < MATRICE_H; y++) scena[x][y].fadeToBlackBy(q);
}

void scenaPixel(int x, int y, const CRGB &c) {
  if (x < 0 || x >= MATRICE_L || y < 0 || y >= MATRICE_H) return;
  scena[x][y] = c;
}

void scenaAggiungi(int x, int y, const CRGB &c) {
  if (x < 0 || x >= MATRICE_L || y < 0 || y >= MATRICE_H) return;
  scena[x][y] += c;
}

void scenaColonna(int x, int y0, int y1, const CRGB &c) {
  if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
  for (int y = y0; y <= y1; y++) scenaPixel(x, y, c);
}

void scenaRiga(int y, int x0, int x1, const CRGB &c) {
  if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  for (int x = x0; x <= x1; x++) scenaPixel(x, y, c);
}

void scenaTesto(int x, int yAlto, const char *s, const CRGB &c) { testoSu(scena, x, yAlto, s, c); }

int larghezzaTesto(const char *s) {
  int n = (int)strlen(s);
  return n > 0 ? n * 4 - 1 : 0;
}

void overlayTesto(const char *s, uint32_t ms) {
  strncpy(testoOverlay, s, sizeof(testoOverlay) - 1);
  testoOverlay[sizeof(testoOverlay) - 1] = 0;
  tipoOverlay = OV_TESTO;
  msFineOverlay = ms + FEEDBACK_MS;
}

void overlayLuminosita(uint8_t livello, uint32_t ms) {
  livelloOverlay = livello;
  tipoOverlay = OV_LUM;
  msFineOverlay = ms + FEEDBACK_MS;
}

bool overlayAttivo(uint32_t ms) { return tipoOverlay != OV_NESSUNO && (int32_t)(ms - msFineOverlay) < 0; }

void matriceMappa(int x, int y, uint8_t &linea, uint8_t &indice) {
  if (x < 0 || x >= MATRICE_L || y < 0 || y >= MATRICE_H) { linea = 0xFF; indice = 0; return; }
  linea = mappaLinea[x][y];
  indice = mappaIndice[x][y];
}

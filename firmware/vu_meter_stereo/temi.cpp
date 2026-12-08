// =====================================================================
//  temi.cpp - palette CRGBPalette16 + colore del picco
//  1 Classico  2 Ghiaccio  3 Fuoco  4 Ambra retro  5 Synthwave  6 Arcobaleno animato
// =====================================================================
#include "temi.h"
#include "config.h"

namespace {

// Classico: verde - giallo - rosso
DEFINE_GRADIENT_PALETTE(gpClassico) {
  0,   0, 255,   0,
  130, 120, 255,  0,
  175, 255, 255,  0,
  215, 255, 110,  0,
  255, 255,   0,  0
};
// Ghiaccio: blu - ciano - bianco
DEFINE_GRADIENT_PALETTE(gpGhiaccio) {
  0,   0,   0, 160,
  110,  0,  90, 255,
  180,  0, 255, 255,
  255, 255, 255, 255
};
// Fuoco: rosso scuro - arancio - giallo
DEFINE_GRADIENT_PALETTE(gpFuoco) {
  0,   90,   0,   0,
  90,  220,  10,   0,
  170, 255, 100,   0,
  255, 255, 230,  20
};
// Ambra retro: ambra monocromatico (da scuro a pieno)
DEFINE_GRADIENT_PALETTE(gpAmbra) {
  0,    70,  22,  0,
  160, 200,  80,  0,
  255, 255, 140,  0
};
// Synthwave: viola - magenta - ciano
DEFINE_GRADIENT_PALETTE(gpSynthwave) {
  0,   70,   0, 170,
  120, 255,   0, 170,
  190, 160,  60, 255,
  255,   0, 255, 255
};

CRGBPalette16 palette;
uint8_t temaCorrente = 0;
uint8_t tintaArcobaleno = 0;

const CRGB PICCHI[NUM_TEMI] = {
  CRGB(255, 255, 255),   // Classico: bianco
  CRGB(255,   0, 255),   // Ghiaccio: magenta
  CRGB(255, 255, 255),   // Fuoco: bianco
  CRGB(255,   0,   0),   // Ambra: rosso
  CRGB(255, 230,   0),   // Synthwave: giallo
  CRGB(255, 255, 255),   // Arcobaleno: bianco
};

const char *const NOMI[NUM_TEMI] = { "Classico", "Ghiaccio", "Fuoco", "Ambra retro", "Synthwave", "Arcobaleno" };

} // namespace

void temiImposta(uint8_t t) {
  temaCorrente = t % NUM_TEMI;
  switch (temaCorrente) {
    case 0: palette = gpClassico; break;
    case 1: palette = gpGhiaccio; break;
    case 2: palette = gpFuoco; break;
    case 3: palette = gpAmbra; break;
    case 4: palette = gpSynthwave; break;
    default: palette = RainbowColors_p; break;
  }
}

uint8_t temiAttuale() { return temaCorrente; }

void temiAggiorna(uint32_t ms) {
  // un giro completo della tinta in ~20 s
  tintaArcobaleno = (uint8_t)((ms / 78) & 0xFF);
}

CRGB temaColore(uint8_t pos, uint8_t lum) {
  if (temaCorrente == 5) {
    // arcobaleno animato: la scala copre ~2/3 del cerchio e scorre lentamente
    return CHSV((uint8_t)(tintaArcobaleno + (uint8_t)((pos * 170) >> 8)), 255, lum);
  }
  // 240 al massimo: oltre, ColorFromPalette rientra verso il primo colore
  return ColorFromPalette(palette, scale8(pos, 240), lum, LINEARBLEND);
}

CRGB temaPicco() { return PICCHI[temaCorrente]; }

const char *temaNome(uint8_t t) { return NOMI[t % NUM_TEMI]; }

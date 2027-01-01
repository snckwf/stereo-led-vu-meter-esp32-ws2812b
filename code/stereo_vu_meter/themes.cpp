// =====================================================================
//  themes.cpp - CRGBPalette16 palettes + peak colour
//  1 Classic  2 Ice  3 Fire  4 Retro amber  5 Synthwave  6 Animated rainbow
// =====================================================================
#include "themes.h"
#include "config.h"

namespace {

// Classic: green - yellow - red
DEFINE_GRADIENT_PALETTE(gpClassico) {
  0,   0, 255,   0,
  130, 120, 255,  0,
  175, 255, 255,  0,
  215, 255, 110,  0,
  255, 255,   0,  0
};
// Ice: blue - cyan - white
DEFINE_GRADIENT_PALETTE(gpGhiaccio) {
  0,   0,   0, 160,
  110,  0,  90, 255,
  180,  0, 255, 255,
  255, 255, 255, 255
};
// Fire: dark red - orange - yellow
DEFINE_GRADIENT_PALETTE(gpFuoco) {
  0,   90,   0,   0,
  90,  220,  10,   0,
  170, 255, 100,   0,
  255, 255, 230,  20
};
// Retro amber: monochrome amber (from dark to full)
DEFINE_GRADIENT_PALETTE(gpAmbra) {
  0,    70,  22,  0,
  160, 200,  80,  0,
  255, 255, 140,  0
};
// Synthwave: violet - magenta - cyan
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
  CRGB(255, 255, 255),   // Classic: white
  CRGB(255,   0, 255),   // Ice: magenta
  CRGB(255, 255, 255),   // Fire: white
  CRGB(255,   0,   0),   // Amber: red
  CRGB(255, 230,   0),   // Synthwave: yellow
  CRGB(255, 255, 255),   // Rainbow: white
};

const char *const NOMI[NUM_TEMI] = { "Classic", "Ice", "Fire", "Retro amber", "Synthwave", "Rainbow" };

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
  // one full turn of the hue in ~20 s
  tintaArcobaleno = (uint8_t)((ms / 78) & 0xFF);
}

CRGB temaColore(uint8_t pos, uint8_t lum) {
  if (temaCorrente == 5) {
    // animated rainbow: the scale covers ~2/3 of the circle and scrolls slowly
    return CHSV((uint8_t)(tintaArcobaleno + (uint8_t)((pos * 170) >> 8)), 255, lum);
  }
  // 240 at most: beyond that ColorFromPalette wraps towards the first colour
  return ColorFromPalette(palette, scale8(pos, 240), lum, LINEARBLEND);
}

CRGB temaPicco() { return PICCHI[temaCorrente]; }

const char *temaNome(uint8_t t) { return NOMI[t % NUM_TEMI]; }

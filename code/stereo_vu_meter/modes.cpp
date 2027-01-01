// =====================================================================
//  modes.cpp - modes 1..15 (column bars). Columns 8 LEDs high = 16 steps
//  (tip LED at half brightness). Stereo: L = columns 0-15, R = columns 16-31.
//  PEAK: held for exactly PEAK_HOLD_MS (2000 ms), then drops 1 step every 60 ms.
// =====================================================================
#include "modes.h"
#include "matrix.h"
#include "themes.h"
#include "config.h"
#include <math.h>

namespace {

Livelli liv;

// ---------------- peak with hold ----------------
struct Picco {
  int v;              // in steps of the mode
  uint32_t tTenuta;   // when it was reached
  uint32_t tCaduta;   // last downward step
};
Picco picchi[34];

void piccoAggiorna(Picco &p, int livello, uint32_t ms) {
  if (livello >= p.v) {
    p.v = livello;
    p.tTenuta = ms;
    p.tCaduta = ms + PEAK_HOLD_MS;
    return;
  }
  if ((int32_t)(ms - (p.tTenuta + PEAK_HOLD_MS)) < 0) return;   // still held
  while ((int32_t)(ms - p.tCaduta) >= (int32_t)PEAK_CADUTA_MS) {
    p.tCaduta += PEAK_CADUTA_MS;
    p.v--;
    if (p.v <= livello) { p.v = livello; break; }
  }
}

// ---------------- histories for the scrolling modes ----------------
float storiaA[32];        // mode 7 (L), 9 (L), 10 (mono)
float storiaB[32];        // mode 7 (R), 9 (R)
float spettrogramma[32][8];
float maxA = 0, maxB = 0; // maximums within the sampling interval
float maxS[8];
uint32_t msProssimo = 0;

inline float norm(float db) {
  float n = (db - DB_MIN) / (DB_MAX - DB_MIN);
  return n < 0.0f ? 0.0f : (n > 1.0f ? 1.0f : n);
}

inline void segui(float &v, float obiettivo, float aA, float aR) {
  v += (obiettivo - v) * (obiettivo > v ? aA : aR);
}

inline int gradini(float n, int max) {
  int g = (int)(n * (float)max + 0.5f);
  return g < 0 ? 0 : (g > max ? max : g);
}

// Stepped column: h half steps (2 per LED), starts from y0 and goes in direction dir
void colonna(int x, int y0, int dir, int h, int righe) {
  for (int r = 0; r < righe; r++) {
    int pieno = 2 * (r + 1);
    uint8_t lum;
    if (h >= pieno) lum = 255;
    else if (h == pieno - 1) lum = 100;
    else break;
    uint8_t pos = (righe > 1) ? (uint8_t)(r * 255 / (righe - 1)) : 0;
    scenaPixel(x, y0 + dir * r, temaColore(pos, lum));
  }
}

// Peak row: p in half steps
inline int rigaPicco(int p) { return (p - 1) / 2; }

// ---------------- modes ----------------

// 1. Stereo block
void modo1(uint32_t ms) {
  int h[2] = { gradini(liv.L, 16), gradini(liv.R, 16) };
  for (int c = 0; c < 2; c++) {
    piccoAggiorna(picchi[c], h[c], ms);
    for (int i = 0; i < 16; i++) colonna(c * 16 + i, 0, 1, h[c], 8);
    if (picchi[c].v > 0) scenaRiga(rigaPicco(picchi[c].v), c * 16, c * 16 + 15, temaPicco());
  }
}

// 2. Stereo staircase: 16 columns of height 1..8 that light up in a row
void modo2(uint32_t ms) {
  int n[2] = { gradini(liv.L, 16), gradini(liv.R, 16) };
  for (int c = 0; c < 2; c++) {
    piccoAggiorna(picchi[c], n[c], ms);
    for (int i = 0; i < 16; i++) {
      int alt = i / 2 + 1;
      uint8_t pos = (uint8_t)(i * 255 / 15);
      bool acceso = i < n[c];
      bool picco = (picchi[c].v > 0) && (i == picchi[c].v - 1) && !acceso;
      for (int y = 0; y < alt; y++) {
        CRGB col = picco ? temaPicco() : temaColore(pos, acceso ? 255 : 14);
        scenaPixel(c * 16 + i, y, col);
      }
    }
  }
}

// Horizontal bar of full columns, from xInizio towards dir, n columns with a fraction
void barraOrizzontale(int xInizio, int dir, float n, int colonne, int picco) {
  float lung = n * (float)colonne;
  for (int i = 0; i < colonne; i++) {
    float f = lung - (float)i;
    if (f <= 0.0f) break;
    uint8_t lum = f >= 1.0f ? 255 : (uint8_t)(40 + f * 160);
    CRGB col = temaColore((uint8_t)(i * 255 / (colonne - 1)), lum);
    scenaColonna(xInizio + dir * i, 0, 7, col);
  }
  if (picco > 0) scenaColonna(xInizio + dir * (picco - 1), 0, 7, temaPicco());
}

// 3. Stereo mirror: from the centre outwards
void modo3(uint32_t ms) {
  piccoAggiorna(picchi[0], gradini(liv.L, 16), ms);
  piccoAggiorna(picchi[1], gradini(liv.R, 16), ms);
  barraOrizzontale(15, -1, liv.L, 16, picchi[0].v);
  barraOrizzontale(16, 1, liv.R, 16, picchi[1].v);
}

// 4. Mono 4 panels: from left to right, 32 steps
void modo4(uint32_t ms) {
  piccoAggiorna(picchi[0], gradini(liv.M, 32), ms);
  barraOrizzontale(0, 1, liv.M, 32, picchi[0].v);
}

// 5. Mono centred
void modo5(uint32_t ms) {
  piccoAggiorna(picchi[0], gradini(liv.M, 16), ms);
  barraOrizzontale(15, -1, liv.M, 16, picchi[0].v);
  barraOrizzontale(16, 1, liv.M, 16, picchi[0].v);
}

// 6. Mini 1 panel: L columns 0-3, R columns 4-7
void modo6(uint32_t ms) {
  int h[2] = { gradini(liv.L, 16), gradini(liv.R, 16) };
  for (int c = 0; c < 2; c++) {
    piccoAggiorna(picchi[c], h[c], ms);
    for (int i = 0; i < 4; i++) colonna(c * 4 + i, 0, 1, h[c], 8);
    if (picchi[c].v > 0) scenaRiga(rigaPicco(picchi[c].v), c * 4, c * 4 + 3, temaPicco());
  }
}

// Dashed peak line (in the scrolling modes it does not cover the columns)
void lineaPicco(int y, int x0, int x1) {
  CRGB c = temaPicco();
  c.nscale8_video(170);
  for (int x = x0; x <= x1; x++) scenaPixel(x, y, c);
}

void scorri(float *v, int n) {
  for (int i = n - 1; i > 0; i--) v[i] = v[i - 1];
}

// 7. Column history from the centre outwards (~3 s)
void modo7(uint32_t ms) {
  maxA = fmaxf(maxA, liv.L);
  maxB = fmaxf(maxB, liv.R);
  if ((int32_t)(ms - msProssimo) >= 0) {
    msProssimo = ms + 3000 / 16;
    scorri(storiaA, 16);
    scorri(storiaB, 16);
    storiaA[0] = maxA;
    storiaB[0] = maxB;
    maxA = maxB = 0.0f;
  }
  for (int i = 0; i < 16; i++) {
    colonna(15 - i, 0, 1, gradini(storiaA[i], 16), 8);
    colonna(16 + i, 0, 1, gradini(storiaB[i], 16), 8);
  }
  piccoAggiorna(picchi[0], gradini(liv.L, 16), ms);
  piccoAggiorna(picchi[1], gradini(liv.R, 16), ms);
  if (picchi[0].v > 0) lineaPicco(rigaPicco(picchi[0].v), 0, 15);
  if (picchi[1].v > 0) lineaPicco(rigaPicco(picchi[1].v), 16, 31);
}

// 8. Analogue needles (L panels 1-2, R panels 3-4)
void lancetta(float cx, float n, int picco32) {
  const float R_ARCO = 7.0f, R_LANC = 6.6f;
  // scale: faint arc in the theme colours
  for (int i = 0; i <= 16; i++) {
    float t = (float)i / 16.0f;
    float a = (float)PI * (0.9f - 0.8f * t);
    int x = (int)floorf(cx + R_ARCO * cosf(a) + 0.5f);
    int y = (int)floorf(R_ARCO * sinf(a) + 0.5f);
    scenaPixel(x, y, temaColore((uint8_t)(t * 255), 30));
  }
  // needle
  float a = (float)PI * (0.9f - 0.8f * n);
  CRGB col = temaColore((uint8_t)(n * 255), 255);
  for (float r = 0.0f; r <= R_LANC; r += 0.35f) {
    int x = (int)floorf(cx + r * cosf(a) + 0.5f);
    int y = (int)floorf(r * sinf(a) + 0.5f);
    scenaPixel(x, y, col);
  }
  // pivot
  scenaPixel((int)cx, 0, CRGB(60, 60, 60));
  scenaPixel((int)cx + 1, 0, CRGB(60, 60, 60));
  // peak: dot on the arc
  if (picco32 > 0) {
    float t = (float)picco32 / 32.0f;
    float ap = (float)PI * (0.9f - 0.8f * t);
    int x = (int)floorf(cx + R_ARCO * cosf(ap) + 0.5f);
    int y = (int)floorf(R_ARCO * sinf(ap) + 0.5f);
    scenaPixel(x, y, temaPicco());
  }
}

void modo8(uint32_t ms) {
  piccoAggiorna(picchi[0], gradini(liv.L, 32), ms);
  piccoAggiorna(picchi[1], gradini(liv.R, 32), ms);
  lancetta(7.5f, liv.L, picchi[0].v);
  lancetta(23.5f, liv.R, picchi[1].v);
}

// 9. Stereo scroll right -> left (~5 s): L rises from the centre, R goes down
void modo9(uint32_t ms) {
  maxA = fmaxf(maxA, liv.L);
  maxB = fmaxf(maxB, liv.R);
  if ((int32_t)(ms - msProssimo) >= 0) {
    msProssimo = ms + 5000 / 32;
    scorri(storiaA, 32);
    scorri(storiaB, 32);
    storiaA[0] = maxA;
    storiaB[0] = maxB;
    maxA = maxB = 0.0f;
  }
  for (int i = 0; i < 32; i++) {
    colonna(31 - i, 4, 1, gradini(storiaA[i], 8), 4);
    colonna(31 - i, 3, -1, gradini(storiaB[i], 8), 4);
  }
  piccoAggiorna(picchi[0], gradini(liv.L, 8), ms);
  piccoAggiorna(picchi[1], gradini(liv.R, 8), ms);
  if (picchi[0].v > 0) lineaPicco(4 + rigaPicco(picchi[0].v), 0, 31);
  if (picchi[1].v > 0) lineaPicco(3 - rigaPicco(picchi[1].v), 0, 31);
}

// 10. Mono scroll right -> left, full column from the bottom
void modo10(uint32_t ms) {
  maxA = fmaxf(maxA, liv.M);
  if ((int32_t)(ms - msProssimo) >= 0) {
    msProssimo = ms + 5000 / 32;
    scorri(storiaA, 32);
    storiaA[0] = maxA;
    maxA = 0.0f;
  }
  for (int i = 0; i < 32; i++) colonna(31 - i, 0, 1, gradini(storiaA[i], 16), 8);
  piccoAggiorna(picchi[0], gradini(liv.M, 16), ms);
  if (picchi[0].v > 0) lineaPicco(rigaPicco(picchi[0].v), 0, 31);
}

// 11. Rain columns: 16 narrow columns per channel that hop around the level
void modo11(uint32_t ms) {
  float t = (float)ms * 0.001f;
  for (int i = 0; i < 32; i++) {
    float n = (i < 16) ? liv.L : liv.R;
    int k = i % 16;
    float w = 5.0f + (float)((k * 37) % 11) * 0.6f;
    float fi = (float)k * 1.7f + (i < 16 ? 0.0f : 0.9f);
    float salto = sinf(t * w + fi) + 0.5f * sinf(t * w * 2.3f + fi * 2.0f);
    float h = n * 16.0f + salto * 2.2f * sqrtf(n);
    int hg = (int)(h + 0.5f);
    hg = hg < 0 ? 0 : (hg > 16 ? 16 : hg);
    piccoAggiorna(picchi[i], hg, ms);
    colonna(i, 0, 1, hg, 8);
    if (picchi[i].v > 0) {
      int y = rigaPicco(picchi[i].v);
      if (picchi[i].v > hg) scenaPixel(i, y, temaPicco());   // drop above the column
    }
  }
}

// 12. Columns from the centre: they grow from the middle row up and down
void modo12(uint32_t ms) {
  for (int i = 0; i < 32; i++) {
    int k = i % 16;
    float profilo = 0.55f + 0.45f * sinf((float)PI * ((float)k + 0.5f) / 16.0f);
    float n = ((i < 16) ? liv.L : liv.R) * profilo;
    int h = gradini(n, 8);
    piccoAggiorna(picchi[i], h, ms);
    colonna(i, 4, 1, h, 4);
    colonna(i, 3, -1, h, 4);
    if (picchi[i].v > 0) {
      int r = rigaPicco(picchi[i].v);
      scenaPixel(i, 4 + r, temaPicco());
      scenaPixel(i, 3 - r, temaPicco());
    }
  }
}

// 13. Spectrum bars: 32 bands, bass on the left
void modo13(uint32_t ms) {
  for (int b = 0; b < 32; b++) {
    int h = gradini(liv.b32[b], 16);
    piccoAggiorna(picchi[b], h, ms);
    colonna(b, 0, 1, h, 8);
    if (picchi[b].v > 0) scenaPixel(b, rigaPicco(picchi[b].v), temaPicco());
  }
}

// 14. Stereo spectrum: 16 bands per channel, bass in the centre
void modo14(uint32_t ms) {
  for (int b = 0; b < 16; b++) {
    int hl = gradini(liv.l16[b], 16);
    int hr = gradini(liv.r16[b], 16);
    piccoAggiorna(picchi[b], hl, ms);
    piccoAggiorna(picchi[16 + b], hr, ms);
    colonna(15 - b, 0, 1, hl, 8);
    colonna(16 + b, 0, 1, hr, 8);
    if (picchi[b].v > 0) scenaPixel(15 - b, rigaPicco(picchi[b].v), temaPicco());
    if (picchi[16 + b].v > 0) scenaPixel(16 + b, rigaPicco(picchi[16 + b].v), temaPicco());
  }
}

// 15. Scrolling spectrogram: 8 vertical bands, time from right to left (~5 s)
void modo15(uint32_t ms) {
  for (int b = 0; b < 8; b++) maxS[b] = fmaxf(maxS[b], liv.b8[b]);
  if ((int32_t)(ms - msProssimo) >= 0) {
    msProssimo = ms + 5000 / 32;
    for (int i = 31; i > 0; i--)
      for (int b = 0; b < 8; b++) spettrogramma[i][b] = spettrogramma[i - 1][b];
    for (int b = 0; b < 8; b++) { spettrogramma[0][b] = maxS[b]; maxS[b] = 0.0f; }
  }
  for (int i = 0; i < 32; i++) {
    for (int b = 0; b < 8; b++) {
      float v = spettrogramma[i][b];
      if (v <= 0.02f) continue;
      uint8_t lum = (uint8_t)(20 + v * v * 235);
      scenaPixel(31 - i, b, temaColore((uint8_t)(v * 255), lum));
    }
  }
  // peak: highest row (band) among the recently strong ones, held 2 s then drops
  int bandaForte = 0;
  for (int b = 7; b >= 0; b--) {
    if (liv.b8[b] > 0.55f) { bandaForte = b + 1; break; }
  }
  piccoAggiorna(picchi[0], bandaForte, ms);
  if (picchi[0].v > 0) {
    CRGB c = temaPicco();
    c.nscale8_video(150);
    for (int x = 0; x < 32; x += 4) scenaPixel(x, picchi[0].v - 1, c);
  }
}

} // namespace

void livelliAggiorna(const DatiAudio &a, float dtMs) {
  const float aA = 1.0f - expf(-dtMs / ATTACCO_MS);
  const float aR = 1.0f - expf(-dtMs / RILASCIO_MS);
  // mono = average of the powers
  float pm = 0.5f * (powf(10.0f, a.rmsDb[0] * 0.1f) + powf(10.0f, a.rmsDb[1] * 0.1f));
  float dbM = 10.0f * log10f(pm + 1e-12f);
  segui(liv.L, norm(a.rmsDb[0]), aA, aR);
  segui(liv.R, norm(a.rmsDb[1]), aA, aR);
  segui(liv.M, norm(dbM), aA, aR);
  for (int b = 0; b < 32; b++) segui(liv.b32[b], norm(a.bande32[b]), aA, aR);
  for (int b = 0; b < 16; b++) {
    segui(liv.l16[b], norm(a.bandeL16[b]), aA, aR);
    segui(liv.r16[b], norm(a.bandeR16[b]), aA, aR);
  }
  for (int b = 0; b < 8; b++) segui(liv.b8[b], norm(a.bande8[b]), aA, aR);
}

const Livelli &livelli() { return liv; }

void modiAzzera() {
  for (Picco &p : picchi) { p.v = 0; p.tTenuta = 0; p.tCaduta = 0; }
  for (int i = 0; i < 32; i++) { storiaA[i] = 0.0f; storiaB[i] = 0.0f; }
  for (int i = 0; i < 32; i++) for (int b = 0; b < 8; b++) spettrogramma[i][b] = 0.0f;
  for (int b = 0; b < 8; b++) maxS[b] = 0.0f;
  maxA = maxB = 0.0f;
  msProssimo = 0;
}

void modiDisegna(uint8_t modo, uint32_t ms) {
  scenaPulisci();
  switch (modo) {
    case 1:  modo1(ms);  break;
    case 2:  modo2(ms);  break;
    case 3:  modo3(ms);  break;
    case 4:  modo4(ms);  break;
    case 5:  modo5(ms);  break;
    case 6:  modo6(ms);  break;
    case 7:  modo7(ms);  break;
    case 8:  modo8(ms);  break;
    case 9:  modo9(ms);  break;
    case 10: modo10(ms); break;
    case 11: modo11(ms); break;
    case 12: modo12(ms); break;
    case 13: modo13(ms); break;
    case 14: modo14(ms); break;
    default: modo15(ms); break;
  }
}

const char *modoNome(uint8_t modo) {
  static const char *const NOMI[NUM_MODI] = {
    "Stereo block", "Stereo staircase", "Stereo mirror", "Mono 4 panels", "Mono centred",
    "Mini 1 panel", "Column history", "Analogue needles", "Stereo scroll",
    "Mono scroll", "Rain columns", "Columns from the centre", "Spectrum bars",
    "Stereo spectrum", "Spectrogram", "Flash on the hit", "Waves from the centre", "Fireworks",
    "Panels to the beat", "Scanner", "Star rain", "Plasma", "Rhythmic fire", "Automatic show",
  };
  if (modo < 1 || modo > NUM_MODI) return "?";
  return NOMI[modo - 1];
}

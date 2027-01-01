// =====================================================================
//  light_shows.cpp - light shows that follow the hits and the BPM (from the audio task)
//  Safety: no full flashes more than 3 times per second (FLASH_MIN_MS) and
//  limited flash brightness (FLASH_MAX_LUM). No 2 s peak (they are not bars).
// =====================================================================
#include "light_shows.h"
#include "modes.h"
#include "matrix.h"
#include "themes.h"
#include "config.h"
#include <math.h>

namespace {

uint32_t ultimoBattito = 0;      // beat counter already seen
uint32_t msUltimoFlash = 0;
uint8_t coloreGiro = 0;

// ---- state of the single shows ----
float flashI = 0.0f;                         // 16

struct Onda { float pos, vel, lum; uint8_t col; bool attiva; };
Onda onde[6];                                 // 17

struct Scintilla { float x, y, vx, vy, vita, durata; uint8_t col; bool attiva; };
Scintilla scintille[64];                      // 18
struct Razzo { float x, y, yFine; uint8_t col; bool attivo; };
Razzo razzi[3];

float panI[4] = { 0, 0, 0, 0 };              // 19
float tPlasma = 0.0f;                         // 22
uint8_t calore[MATRICE_L][MATRICE_H];         // 23
float accFuoco = 0.0f;

// ---- automatic show ----
const uint8_t LISTA_SHOW[] = { 16, 17, 13, 18, 19, 3, 20, 21, 14, 22, 23, 1 };
constexpr int NUM_SHOW = sizeof(LISTA_SHOW) / sizeof(LISTA_SHOW[0]);
int indiceShow = 0;
uint32_t battitiInizioShow = 0;
uint32_t msInizioShow = 0;

// Beat phase 0..1 (stays at 1 if the next beat is late)
float faseBattito(const DatiAudio &a, uint32_t ms) {
  float P = a.periodoMs > 50.0f ? a.periodoMs : 500.0f;
  float f = (float)(int32_t)(ms - a.msUltimoBattito) / P;   // signed: the beat may be newer than ms
  return f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
}

// Brightness allowed for a full flash now (limit 3 per second)
uint8_t luminositaFlash(uint32_t ms) {
  if (ms - msUltimoFlash >= FLASH_MIN_MS) {
    msUltimoFlash = ms;
    return FLASH_MAX_LUM;
  }
  return FLASH_MAX_LUM / 3;   // too close: dimmed flash
}

float casuale(float a, float b) { return a + (b - a) * (float)random16() / 65535.0f; }

// 16. Flash on the hit
void gioco16(bool battito, uint32_t ms, float dt) {
  const Livelli &v = livelli();
  if (battito) {
    flashI = (float)luminositaFlash(ms) / 255.0f;
    coloreGiro += 37;
  }
  flashI *= expf(-dt / 180.0f);
  float base = v.M * 0.15f;
  float i = fmaxf(flashI, base);
  CRGB c = temaColore(coloreGiro, (uint8_t)(i * 255.0f));
  for (int x = 0; x < MATRICE_L; x++)
    for (int y = 0; y < MATRICE_H; y++) scena[x][y] = c;
}

// 17. Waves from the centre
void gioco17(bool battito, const DatiAudio &a, float dt) {
  const Livelli &v = livelli();
  if (battito) {
    for (Onda &o : onde) {
      if (o.attiva) continue;
      float P = a.periodoMs > 50.0f ? a.periodoMs : 500.0f;
      o.attiva = true;
      o.pos = 0.0f;
      o.vel = constrain(17.0f / (P * 0.0009f), 15.0f, 60.0f);   // reaches the edge in about one beat
      o.lum = 0.6f + 0.4f * v.M;
      o.col = coloreGiro;
      coloreGiro += 30;
      break;
    }
  }
  for (int x = 0; x < MATRICE_L; x++) {
    float d = fabsf((float)x - 15.5f);
    for (int y = 0; y < MATRICE_H; y++) scena[x][y] = temaColore((uint8_t)(d * 8), (uint8_t)(v.M * 25));
  }
  for (Onda &o : onde) {
    if (!o.attiva) continue;
    o.pos += o.vel * dt * 0.001f;
    if (o.pos > 19.0f) { o.attiva = false; continue; }
    for (int x = 0; x < MATRICE_L; x++) {
      float d = fabsf((float)x - 15.5f);
      float k = 1.0f - fabsf(d - o.pos) / 2.0f;
      if (k <= 0.0f) continue;
      uint8_t lum = (uint8_t)(k * o.lum * 255.0f);
      for (int y = 0; y < MATRICE_H; y++) scenaAggiungi(x, y, temaColore((uint8_t)(o.col + y * 10), lum));
    }
  }
}

// 18. Fireworks
void esplodi(float x, float y, uint8_t col) {
  int n = 14 + random8(8);
  for (Scintilla &s : scintille) {
    if (n == 0) break;
    if (s.attiva) continue;
    float ang = casuale(0.0f, 2.0f * (float)PI);
    float vel = casuale(3.0f, 9.0f);
    s.x = x; s.y = y;
    s.vx = cosf(ang) * vel;
    s.vy = sinf(ang) * vel + 2.0f;
    s.durata = casuale(0.7f, 1.3f);
    s.vita = s.durata;
    s.col = (uint8_t)(col + random8(40));
    s.attiva = true;
    n--;
  }
}

void gioco18(bool battito, float dt) {
  const float s = dt * 0.001f;
  if (battito) {
    for (Razzo &r : razzi) {
      if (r.attivo) continue;
      r.attivo = true;
      r.x = casuale(3.0f, 28.0f);
      r.y = 0.0f;
      r.yFine = casuale(3.5f, 6.5f);
      r.col = coloreGiro;
      coloreGiro += 53;
      break;
    }
  }
  scenaSfuma(110);
  for (Razzo &r : razzi) {
    if (!r.attivo) continue;
    r.y += 28.0f * s;                     // rises in ~0.2 s
    if (r.y >= r.yFine) {
      r.attivo = false;
      esplodi(r.x, r.yFine, r.col);
      scenaAggiungi((int)(r.x + 0.5f), (int)(r.yFine + 0.5f), CRGB(140, 140, 140));
    } else {
      scenaAggiungi((int)(r.x + 0.5f), (int)(r.y + 0.5f), CRGB(120, 90, 40));
    }
  }
  for (Scintilla &p : scintille) {
    if (!p.attiva) continue;
    p.vita -= s;
    if (p.vita <= 0.0f) { p.attiva = false; continue; }
    p.vy -= 9.0f * s;                     // gravity: the sparks fall back
    p.vx *= 0.985f;
    p.x += p.vx * s;
    p.y += p.vy * s;
    if (p.x < -1 || p.x > 33 || p.y < -1) { p.attiva = false; continue; }
    uint8_t lum = (uint8_t)(255.0f * p.vita / p.durata);
    scenaAggiungi((int)floorf(p.x + 0.5f), (int)floorf(p.y + 0.5f), temaColore(p.col, lum));
  }
}

// 19. Panels in time: 1-2-3-4 on the beats, all of them on the first beat
void gioco19(bool battito, const DatiAudio &a, uint32_t ms, float dt) {
  if (battito) {
    int t = (int)(a.contatoreBattiti % 4);
    if (t == 0) {
      float l = (float)luminositaFlash(ms) / 255.0f;
      for (int p = 0; p < 4; p++) panI[p] = fmaxf(panI[p], l * (p == 0 ? 1.0f : 0.75f));
    } else {
      panI[t] = 1.0f;
    }
  }
  for (int p = 0; p < 4; p++) {
    panI[p] *= expf(-dt / 220.0f);
    CRGB c = temaColore((uint8_t)(p * 70 + 20), (uint8_t)(panI[p] * 255.0f));
    for (int x = p * 8; x < p * 8 + 8; x++)
      for (int y = 0; y < MATRICE_H; y++) scena[x][y] = c;
  }
}

// 20. Scanner: one pass per bar (4 beats), trail
void gioco20(const DatiAudio &a, uint32_t ms) {
  const Livelli &v = livelli();
  float f = faseBattito(a, ms);
  float pos = ((float)(a.contatoreBattiti % 4) + f) / 4.0f;      // 0..1 within the bar
  if ((a.contatoreBattiti / 4) & 1) pos = 1.0f - pos;            // back and forth
  float x = pos * 31.0f;
  scenaSfuma(45);
  uint8_t lum = (uint8_t)(90 + 165 * v.M);
  int x0 = (int)floorf(x);
  float fr = x - (float)x0;
  CRGB c = temaColore((uint8_t)(pos * 255), lum);
  CRGB c0 = c, c1 = c;
  c0.nscale8_video((uint8_t)((1.0f - fr) * 255));
  c1.nscale8_video((uint8_t)(fr * 255));
  for (int y = 0; y < MATRICE_H; y++) {
    scenaAggiungi(x0, y, c0);
    scenaAggiungi(x0 + 1, y, c1);
  }
}

// 21. Star rain: density follows the volume, burst on the hit
void gioco21(bool battito, float dt) {
  const Livelli &v = livelli();
  scenaSfuma(22);
  float attese = v.M * v.M * 6.0f * dt / 12.5f;
  int n = (int)attese;
  if (casuale(0.0f, 1.0f) < attese - (float)n) n++;
  if (battito) n += 10 + random8(6);
  for (int i = 0; i < n; i++)
    scenaAggiungi(random8(MATRICE_L), random8(MATRICE_H), temaColore(random8(), 150 + random8(105)));
}

// 22. Plasma: speed from the BPM, brightness from the volume
void gioco22(const DatiAudio &a, float dt) {
  const Livelli &v = livelli();
  float vel = (a.aggancio && a.bpm > 0.0f) ? a.bpm / 120.0f : 0.7f;
  tPlasma += dt * 0.06f * vel;
  while (tPlasma >= 1536.0f) tPlasma -= 1536.0f;   // common period of t, t/2, t/3 and t*2: no jump
  uint16_t t = (uint16_t)tPlasma;
  uint8_t lum = (uint8_t)(35 + 220 * v.M);
  for (int x = 0; x < MATRICE_L; x++) {
    for (int y = 0; y < MATRICE_H; y++) {
      uint8_t val = (uint8_t)((sin8((uint8_t)(x * 11 + t)) + sin8((uint8_t)(y * 23 - t / 2)) +
                               sin8((uint8_t)((x + y) * 7 + t / 3)) + sin8((uint8_t)(x * 5 - y * 9 + t * 2))) / 4);
      scena[x][y] = temaColore(val, lum);
    }
  }
}

// 23. Rhythmic fire (Fire2012 type for each column), flares up on the hit
void passoFuoco(float m) {
  uint8_t raffreddamento = (uint8_t)(70 - 45 * m);
  uint8_t scintilla = (uint8_t)(30 + 190 * m);
  for (int x = 0; x < MATRICE_L; x++) {
    for (int y = 0; y < MATRICE_H; y++)
      calore[x][y] = qsub8(calore[x][y], random8(0, ((raffreddamento * 10) / MATRICE_H) + 2));
    for (int y = MATRICE_H - 1; y >= 2; y--)
      calore[x][y] = (uint8_t)((calore[x][y - 1] + calore[x][y - 2] + calore[x][y - 2]) / 3);
    if (random8() < scintilla) calore[x][random8(2)] = qadd8(calore[x][0], random8(120, 220));
  }
}

void gioco23(bool battito, float dt) {
  const Livelli &v = livelli();
  if (battito) {
    for (int x = 0; x < MATRICE_L; x++) {
      calore[x][0] = qadd8(calore[x][0], random8(150, 255));
      calore[x][1] = qadd8(calore[x][1], random8(100, 200));
    }
  }
  accFuoco += dt;
  while (accFuoco >= 16.7f) {      // 60 steps per second, independent of the fps
    accFuoco -= 16.7f;
    passoFuoco(v.M);
  }
  for (int x = 0; x < MATRICE_L; x++)
    for (int y = 0; y < MATRICE_H; y++)
      scena[x][y] = temaColore(scale8(calore[x][y], 240), calore[x][y]);
}

} // namespace

void giochiAzzera() {
  flashI = 0.0f;
  for (Onda &o : onde) o.attiva = false;
  for (Scintilla &s : scintille) s.attiva = false;
  for (Razzo &r : razzi) r.attivo = false;
  for (int p = 0; p < 4; p++) panI[p] = 0.0f;
  memset(calore, 0, sizeof(calore));
  accFuoco = 0.0f;
  scenaPulisci();
}

void giochiDisegna(uint8_t modo, const DatiAudio &a, uint32_t ms, float dt) {
  bool battito = a.contatoreBattiti != ultimoBattito;
  ultimoBattito = a.contatoreBattiti;
  switch (modo) {
    case 16: gioco16(battito, ms, dt); break;
    case 17: gioco17(battito, a, dt); break;
    case 18: gioco18(battito, dt); break;
    case 19: gioco19(battito, a, ms, dt); break;
    case 20: gioco20(a, ms); break;
    case 21: gioco21(battito, dt); break;
    case 22: gioco22(a, dt); break;
    default: gioco23(battito, dt); break;
  }
}

void showAzzera(const DatiAudio &a, uint32_t ms) {
  indiceShow = 0;
  battitiInizioShow = a.contatoreBattiti;
  msInizioShow = ms;
}

uint8_t showAggiorna(const DatiAudio &a, uint32_t ms) {
  // changes every 32 hits; without rhythm (no hits) it changes every 60 s anyway
  bool cambio = (a.contatoreBattiti - battitiInizioShow) >= (uint32_t)SHOW_BATTITI;
  if (!cambio && (ms - msInizioShow) >= 60000UL) cambio = true;
  if (cambio) {
    indiceShow = (indiceShow + 1) % NUM_SHOW;
    battitiInizioShow = a.contatoreBattiti;
    msInizioShow = ms;
  }
  return LISTA_SHOW[indiceShow];
}

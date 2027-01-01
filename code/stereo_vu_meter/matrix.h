// =====================================================================
//  matrix.h - 32x8 logical buffer, mapping to the 4 panels (4 RMT lines),
//  3x5 font and overlaid feedback messages
// =====================================================================
#pragma once
#include <FastLED.h>
#include "config.h"

// Logical buffer: ALWAYS draw here. scena[x][y], x from the left, y from the bottom.
extern CRGB scena[MATRICE_L][MATRICE_H];

void matriceInizia();
void matriceLuminosita(uint8_t lum255);
// Copies the scene (+ any overlaid message) to the 4 lines and sends the data
void matriceMostra(uint32_t ms);

// Tools to draw on the scene
void scenaPulisci();
void scenaSfuma(uint8_t quanto);                    // towards black (trails)
void scenaPixel(int x, int y, const CRGB &c);       // with bounds check
void scenaAggiungi(int x, int y, const CRGB &c);    // saturated sum
void scenaColonna(int x, int y0, int y1, const CRGB &c);  // from y0 to y1 inclusive
void scenaRiga(int y, int x0, int x1, const CRGB &c);
void scenaTesto(int x, int yAlto, const char *s, const CRGB &c);  // 3x5 font, yAlto = top row
int  larghezzaTesto(const char *s);

// Feedback messages (~0.9 s) over the current mode
void overlayTesto(const char *s, uint32_t ms);
void overlayLuminosita(uint8_t livello, uint32_t ms);  // bar 1..8
bool overlayAttivo(uint32_t ms);

// Physical position of a logical pixel (for the test and the serial port)
void matriceMappa(int x, int y, uint8_t &linea, uint8_t &indice);

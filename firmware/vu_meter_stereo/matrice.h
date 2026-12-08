// =====================================================================
//  matrice.h - buffer logico 32x8, mappatura sui 4 pannelli (4 linee RMT),
//  font 3x5 e messaggi di feedback sovrapposti
// =====================================================================
#pragma once
#include <FastLED.h>
#include "config.h"

// Buffer logico: si disegna SEMPRE qui. scena[x][y], x da sinistra, y dal basso.
extern CRGB scena[MATRICE_L][MATRICE_H];

void matriceInizia();
void matriceLuminosita(uint8_t lum255);
// Copia la scena (+ eventuale messaggio sovrapposto) sulle 4 linee e invia i dati
void matriceMostra(uint32_t ms);

// Strumenti di disegno sulla scena
void scenaPulisci();
void scenaSfuma(uint8_t quanto);                    // verso il nero (scie)
void scenaPixel(int x, int y, const CRGB &c);       // con controllo dei limiti
void scenaAggiungi(int x, int y, const CRGB &c);    // somma saturata
void scenaColonna(int x, int y0, int y1, const CRGB &c);  // da y0 a y1 compresi
void scenaRiga(int y, int x0, int x1, const CRGB &c);
void scenaTesto(int x, int yAlto, const char *s, const CRGB &c);  // font 3x5, yAlto = riga superiore
int  larghezzaTesto(const char *s);

// Messaggi di feedback (~0,9 s) sopra al modo in corso
void overlayTesto(const char *s, uint32_t ms);
void overlayLuminosita(uint8_t livello, uint32_t ms);  // barretta 1..8
bool overlayAttivo(uint32_t ms);

// Posizione fisica di un pixel logico (per il test e la seriale)
void matriceMappa(int x, int y, uint8_t &linea, uint8_t &indice);

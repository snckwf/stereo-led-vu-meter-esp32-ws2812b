// =====================================================================
//  memoria.h - impostazioni in NVS (Preferences), salvate 5 s dopo l'ultima modifica
// =====================================================================
#pragma once
#include <Arduino.h>

struct Impostazioni {
  uint8_t modo;          // 1..24
  uint8_t tema;          // 0..5
  uint8_t luminosita;    // 0..7
  uint8_t sorgente;      // SORG_LIN / SORG_MIC
  bool autoGuadagno;     // true = auto-guadagno, false = scala fissa
};

void memoriaCarica(Impostazioni &imp);
void memoriaModificata(const Impostazioni &imp, uint32_t ms);   // programma il salvataggio
void memoriaServizio(uint32_t ms);                               // salva quando e' ora

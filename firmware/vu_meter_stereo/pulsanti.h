// =====================================================================
//  pulsanti.h - P1 MODO, P2 TEMA, P3 SORGENTE: debounce e macchina a stati
// =====================================================================
#pragma once
#include <Arduino.h>

enum EventoPulsanti : uint8_t {
  EV_NESSUNO = 0,
  EV_MODO_SUCC,        // P1 breve
  EV_LUM_MENO,         // P1 lunga (e ripetizione ogni 250 ms)
  EV_TEMA_SUCC,        // P2 breve
  EV_LUM_PIU,          // P2 lunga (e ripetizione)
  EV_SORGENTE,         // P3 breve
  EV_AUTO_GUADAGNO,    // P1 + P2 tenuti 3 s
};

void pulsantiInizia();
// Da chiamare a ogni giro del loop: restituisce al massimo un evento
EventoPulsanti pulsantiServizio(uint32_t ms);
bool pulsanteP1Premuto();    // lettura diretta (test all'avvio)

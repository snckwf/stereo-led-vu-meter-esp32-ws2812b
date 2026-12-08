// =====================================================================
//  pulsanti.cpp - macchina a stati senza delay()
//
//  Ogni pulsante: debounce 30 ms. Stati comuni di P1/P2:
//   RIPOSO -> (P1 o P2 premuto) PREMUTO
//   PREMUTO -> rilascio prima di 0,6 s           = pressione breve
//           -> tenuto 0,6 s                      = LUNGA (evento subito, poi ogni 250 ms)
//           -> anche l'altro premuto              = COMBINAZIONE
//   COMBINAZIONE -> entrambi tenuti 3 s          = auto-guadagno <-> scala fissa (una volta)
//                -> si torna a RIPOSO solo quando sono rilasciati tutti e due (nessun altro evento)
//  P3 e' indipendente: evento al rilascio (pressione breve).
// =====================================================================
#include "pulsanti.h"
#include "config.h"

namespace {

struct Ingresso {
  uint8_t pin;
  bool stabile;          // true = premuto (stato dopo il debounce)
  bool grezzo;
  uint32_t msCambio;
};

Ingresso in1 = { PIN_P1, false, false, 0 };
Ingresso in2 = { PIN_P2, false, false, 0 };
Ingresso in3 = { PIN_P3, false, false, 0 };

enum Stato : uint8_t { RIPOSO, PREMUTO, LUNGA, COMBINAZIONE, ATTESA_RILASCIO };
Stato stato = RIPOSO;
uint8_t chi = 0;              // 1 = P1, 2 = P2 (in PREMUTO / LUNGA)
uint32_t msInizio = 0;
uint32_t msRipeti = 0;
bool comboFatta = false;
bool p3Prec = false;

void leggi(Ingresso &i, uint32_t ms) {
  bool g = digitalRead(i.pin) == LOW;
  if (g != i.grezzo) { i.grezzo = g; i.msCambio = ms; }
  if (i.stabile != i.grezzo && (ms - i.msCambio) >= DEBOUNCE_MS) i.stabile = i.grezzo;
}

} // namespace

void pulsantiInizia() {
  pinMode(PIN_P1, INPUT_PULLUP);
  pinMode(PIN_P2, INPUT_PULLUP);
  pinMode(PIN_P3, INPUT_PULLUP);
  uint32_t ms = millis();
  for (Ingresso *i : { &in1, &in2, &in3 }) {
    i->grezzo = i->stabile = digitalRead(i->pin) == LOW;
    i->msCambio = ms;
  }
  // se all'accensione qualcosa e' gia' premuto (test con P1) si aspetta il rilascio
  stato = (in1.stabile || in2.stabile) ? ATTESA_RILASCIO : RIPOSO;
  p3Prec = in3.stabile;
}

bool pulsanteP1Premuto() { return digitalRead(PIN_P1) == LOW; }

EventoPulsanti pulsantiServizio(uint32_t ms) {
  leggi(in1, ms);
  leggi(in2, ms);
  leggi(in3, ms);
  const bool p1 = in1.stabile, p2 = in2.stabile, p3 = in3.stabile;

  // ---- P3 SORGENTE: evento al rilascio ----
  EventoPulsanti ev3 = EV_NESSUNO;
  if (p3Prec && !p3) ev3 = EV_SORGENTE;
  p3Prec = p3;

  EventoPulsanti ev = EV_NESSUNO;
  switch (stato) {
    case RIPOSO:
      if (p1 && p2) { stato = COMBINAZIONE; msInizio = ms; comboFatta = false; }
      else if (p1 || p2) { stato = PREMUTO; chi = p1 ? 1 : 2; msInizio = ms; }
      break;

    case PREMUTO: {
      bool mio = (chi == 1) ? p1 : p2;
      bool altro = (chi == 1) ? p2 : p1;
      if (altro) { stato = COMBINAZIONE; msInizio = ms; comboFatta = false; break; }
      if (!mio) {
        ev = (chi == 1) ? EV_MODO_SUCC : EV_TEMA_SUCC;
        stato = RIPOSO;
      } else if (ms - msInizio >= PRESSIONE_LUNGA_MS) {
        ev = (chi == 1) ? EV_LUM_MENO : EV_LUM_PIU;
        stato = LUNGA;
        msRipeti = ms;
      }
      break;
    }

    case LUNGA: {
      bool mio = (chi == 1) ? p1 : p2;
      bool altro = (chi == 1) ? p2 : p1;
      if (altro) { stato = COMBINAZIONE; msInizio = ms; comboFatta = false; break; }
      if (!mio) { stato = RIPOSO; break; }
      if (ms - msRipeti >= RIPETIZIONE_MS) {
        msRipeti += RIPETIZIONE_MS;
        ev = (chi == 1) ? EV_LUM_MENO : EV_LUM_PIU;
      }
      break;
    }

    case COMBINAZIONE:
      if (!p1 && !p2) { stato = RIPOSO; break; }
      if (!(p1 && p2)) { msInizio = ms; }   // uno lasciato: il conteggio dei 3 s riparte
      else if (!comboFatta && ms - msInizio >= COMBINAZIONE_MS) {
        ev = EV_AUTO_GUADAGNO;
        comboFatta = true;
      }
      break;

    case ATTESA_RILASCIO:
      if (!p1 && !p2) stato = RIPOSO;
      break;
  }
  // un solo evento per chiamata: P3 eventualmente esce al giro successivo
  static bool p3InSospeso = false;
  if (ev3 != EV_NESSUNO) p3InSospeso = true;
  if (ev != EV_NESSUNO) return ev;
  if (p3InSospeso) { p3InSospeso = false; return EV_SORGENTE; }
  return EV_NESSUNO;
}

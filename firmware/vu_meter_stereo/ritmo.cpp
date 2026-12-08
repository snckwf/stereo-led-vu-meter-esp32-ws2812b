// =====================================================================
//  ritmo.cpp - colpi, BPM (60-180) e orologio dei battiti agganciato in fase
//
//  1) Colpo: l'energia dei bassi supera la sua media degli ultimi ~1,5 s
//     (soglia adattiva: rapporto sulla media + k deviazioni standard),
//     sta salendo e sono passati almeno 300 ms dal colpo precedente.
//  2) BPM: istogramma (60..180, passo 1) degli intervalli tra tutti i colpi recenti,
//     ricondotti nell'intervallo per raddoppi/dimezzamenti; il massimo e' il tempo.
//  3) Fase: un orologio interno emette i battiti a periodo costante; ogni colpo vicino a un
//     battito previsto corregge la fase. Se manca un colpo l'orologio continua a tempo.
// =====================================================================
#include "ritmo.h"
#include "config.h"
#include <math.h>

namespace {

constexpr int NUM_BPM = (int)(BPM_MAX - BPM_MIN) + 1;   // 121 caselle
constexpr int MAX_COLPI = 16;

float storia[RITMO_STORIA];
int   storiaPos = 0;
int   storiaPiena = 0;
float energiaPrec = 0.0f;

uint32_t tempiColpi[MAX_COLPI];
int numColpi = 0;
int posColpi = 0;
uint32_t msUltimoColpo = 0;
uint32_t contaColpiAgg = 0;   // colpi dall'ultimo aggancio perso

float istogramma[NUM_BPM];

StatoRitmo stato;
double prossimoBattito = 0.0; // ms (double: resta preciso anche dopo giorni di funzionamento)

// Riporta un intervallo nell'intervallo dei BPM ammessi
float bpmDaIntervallo(float ms) {
  if (ms <= 0.0f) return 0.0f;
  float bpm = 60000.0f / ms;
  while (bpm < BPM_MIN) bpm *= 2.0f;
  while (bpm > BPM_MAX) bpm *= 0.5f;
  return bpm;
}

void aggiungiAllIstogramma(float bpm, float peso) {
  // campana stretta (+-2 BPM) attorno al valore
  for (int d = -2; d <= 2; d++) {
    int i = (int)lroundf(bpm - BPM_MIN) + d;
    if (i < 0 || i >= NUM_BPM) continue;
    float w = peso * expf(-(float)(d * d) / 2.0f);
    istogramma[i] += w;
  }
}

void aggiornaBpm(uint32_t ms) {
  // decadimento: i colpi vecchi contano meno
  for (int i = 0; i < NUM_BPM; i++) istogramma[i] *= 0.88f;
  // intervalli tra l'ultimo colpo e i precedenti (fino a 3 s)
  for (int k = 1; k < numColpi; k++) {
    int idx = (posColpi - 1 - k + MAX_COLPI * 2) % MAX_COLPI;
    float d = (float)(ms - tempiColpi[idx]);
    if (d > 3000.0f) break;
    if (d < 250.0f) continue;
    float peso = 1.0f / (float)k;   // il colpo precedente pesa di piu'
    aggiungiAllIstogramma(bpmDaIntervallo(d), peso);
  }
  // massimo e confidenza
  int imax = 0;
  float somma = 0.0f;
  for (int i = 0; i < NUM_BPM; i++) {
    somma += istogramma[i];
    if (istogramma[i] > istogramma[imax]) imax = i;
  }
  if (somma <= 0.0f) return;
  // affinamento con la parabola sui vicini
  float frazione = 0.0f;
  if (imax > 0 && imax < NUM_BPM - 1) {
    float a = istogramma[imax - 1], b = istogramma[imax], c = istogramma[imax + 1];
    float den = a - 2.0f * b + c;
    if (fabsf(den) > 1e-6f) frazione = 0.5f * (a - c) / den;
  }
  float bpmNuovo = BPM_MIN + (float)imax + frazione;
  float confidenza = istogramma[imax] / somma;   // ~0,05 casuale, >0,12 tempo chiaro

  if (stato.bpm <= 0.0f) stato.bpm = bpmNuovo;
  else if (fabsf(bpmNuovo - stato.bpm) > 8.0f) {
    // salto netto (cambio brano): segue solo se l'istogramma e' deciso
    if (confidenza > 0.16f) stato.bpm = bpmNuovo;
  } else {
    stato.bpm += 0.25f * (bpmNuovo - stato.bpm);
  }
  stato.periodoMs = 60000.0f / stato.bpm;

  bool eraAgganciato = stato.aggancio;
  stato.aggancio = (contaColpiAgg >= 6) && (confidenza > 0.10f);
  if (stato.aggancio && !eraAgganciato) {
    // primo aggancio: la fase parte da questo colpo
    prossimoBattito = (double)ms + stato.periodoMs;
  }
}

void emettiBattito(uint32_t ms) {
  stato.contatoreBattiti++;
  stato.msUltimoBattito = ms;
}

} // namespace

void ritmoAzzera() {
  for (int i = 0; i < RITMO_STORIA; i++) storia[i] = 0.0f;
  for (int i = 0; i < NUM_BPM; i++) istogramma[i] = 0.0f;
  storiaPos = 0;
  storiaPiena = 0;
  energiaPrec = 0.0f;
  numColpi = 0;
  posColpi = 0;
  msUltimoColpo = 0;
  contaColpiAgg = 0;
  stato.bpm = 0.0f;
  stato.periodoMs = 500.0f;
  stato.aggancio = false;
  prossimoBattito = 0.0;
  // i contatori NON si azzerano: la grafica li confronta con i valori precedenti
}

void ritmoAnalizza(float energia, bool sopraGate, uint32_t ms) {
  // media e deviazione standard dell'ultimo ~1,5 s
  float media = 0.0f, media2 = 0.0f;
  int n = storiaPiena;
  for (int i = 0; i < n; i++) { media += storia[i]; media2 += storia[i] * storia[i]; }
  if (n > 0) { media /= n; media2 /= n; }
  float dev = sqrtf(fmaxf(media2 - media * media, 0.0f));

  bool colpo = false;
  if (sopraGate && n >= RITMO_STORIA / 2) {
    bool sopraSoglia = (energia > media * RITMO_RAPPORTO) && (energia > media + RITMO_K_DEV * dev);
    bool sale = energia > energiaPrec;
    bool distanza = (ms - msUltimoColpo) >= RITMO_MIN_INTERVALLO_MS;
    colpo = sopraSoglia && sale && distanza && energia > 1e-7f;
  }

  storia[storiaPos] = energia;
  storiaPos = (storiaPos + 1) % RITMO_STORIA;
  if (storiaPiena < RITMO_STORIA) storiaPiena++;
  energiaPrec = energia;

  if (!colpo) return;

  // nuovo colpo
  stato.contatoreColpi++;
  if (ms - msUltimoColpo > RITMO_PERSO_MS) contaColpiAgg = 0;
  msUltimoColpo = ms;
  contaColpiAgg++;
  tempiColpi[posColpi] = ms;
  posColpi = (posColpi + 1) % MAX_COLPI;
  if (numColpi < MAX_COLPI) numColpi++;

  bool eraAgganciato = stato.aggancio;
  aggiornaBpm(ms);

  if (stato.aggancio && eraAgganciato) {
    // correzione di fase: errore rispetto al battito previsto piu' vicino
    float P = stato.periodoMs;
    float ultimo = (float)(prossimoBattito - P - (double)ms);
    float e = -ultimo;   // ms - battito precedente previsto
    if (e > P * 0.5f) e -= P;
    if (fabsf(e) < P * 0.25f) prossimoBattito += 0.3f * e;
  } else if (!stato.aggancio) {
    // senza aggancio ogni colpo e' un battito
    emettiBattito(ms);
  }
}

void ritmoTick(uint32_t ms) {
  if (stato.aggancio) {
    if (ms - msUltimoColpo > RITMO_PERSO_MS) {
      // musica ferma o senza ritmo: si smette di battere
      stato.aggancio = false;
      contaColpiAgg = 0;
      return;
    }
    if ((double)ms >= prossimoBattito) {
      emettiBattito(ms);
      prossimoBattito += stato.periodoMs;
      // se si e' rimasti molto indietro (blocco del task) si riparte da ora
      if (prossimoBattito < (double)ms) prossimoBattito = (double)ms + stato.periodoMs;
    }
  }
}

void ritmoStato(StatoRitmo &s) { s = stato; }

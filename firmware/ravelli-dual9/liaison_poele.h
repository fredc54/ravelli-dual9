// =============================================================================================
//  Liaison série avec le poêle (côté ESP32) : l'ESP32 pilote directement le module radio AUR.EL
//  avec TROIS broches : RX, TX et direction (émission / réception).
// =============================================================================================
#pragma once
#include <Arduino.h>
#include "config_projet.h"
#include "reseau_config.h"
#include "ravelli_maitre.h"
#include <string.h>

#define TAILLE_MAX_BLOC 64

class CLiaisonPoele : public rv::IBus {
 public:
  CLiaisonPoele(HardwareSerial& oSerie, const SConfigReseau& oConfig) : m_oSerie(oSerie), m_oConfig(oConfig) {}

  // Ouvre la liaison série et place la broche de direction au repos (réception).
  void ouvrir(uint32_t uiBauds) {
    m_oSerie.end();   // rouvrir proprement (le diagnostic change les broches et la polarité)
    m_oSerie.setRxBufferSize(1024);
    pinMode(m_oConfig.byBrocheDirection, OUTPUT); digitalWrite(m_oConfig.byBrocheDirection, niveauRepos());
    m_oSerie.begin(uiBauds, SERIAL_8N1, m_oConfig.byBrocheRx, m_oConfig.byBrocheTx, m_oConfig.boNiveauxInverses);
  }

  // Émet une trame : direction au repos, attente, direction en émission, préambule « UU », trame, retour au repos.
  void ecrire(const uint8_t* pbyDonnees, size_t uiNb) override {
    if (uiNb + 4 > TAILLE_MAX_BLOC) return;   // trame anormalement longue : rien n'est émis
    uint8_t byBroche = m_oConfig.byBrocheDirection;
    delayMicroseconds(DELAI_AVANT_DIRECTION_US);
    digitalWrite(byBroche, niveauEmission());
    delayMicroseconds(DELAI_APRES_DIRECTION_US);
    delayMicroseconds(DELAI_AVANT_PREAMBULE_US);
    delay(DELAI_AVANT_PREAMBULE_MS);
    // Sur la radio, la trame est précédée de 0xBC (télécommande) et de sa longueur.
    // Le port série matériel de l'ESP32 met les octets dans sa file (FIFO) et rend la main aussitôt. Tout est donc posé en UN SEUL bloc : « UU », 0xBC,
    // longueur, trame partent à la suite, sans trou, même si le Wi-Fi interrompt cette tâche. (Trois écritures séparées pouvaient laisser un trou en plein milieu.)
    uint8_t abyBloc[TAILLE_MAX_BLOC]; size_t uiTaille = 0;
    abyBloc[uiTaille++] = 'U'; abyBloc[uiTaille++] = 'U';
    const size_t uiDebutTrame = uiTaille;
    abyBloc[uiTaille++] = 0xBC; abyBloc[uiTaille++] = (uint8_t)uiNb;
    memcpy(abyBloc + uiTaille, pbyDonnees, uiNb); uiTaille += uiNb;
    if (m_oConfig.byModeEmission == 1) {   // « UU », silence de 3,3 ms, puis la trame
      m_oSerie.write(abyBloc, uiDebutTrame); m_oSerie.flush();
      delayMicroseconds(DELAI_APRES_PREAMBULE_US);
      m_oSerie.write(abyBloc + uiDebutTrame, uiTaille - uiDebutTrame);
    } else if (m_oConfig.byModeEmission == 2) {   // « UU » posé dans la file, attente de 3,3 ms SANS attendre la fin d'envoi, puis la trame
      m_oSerie.write(abyBloc, uiDebutTrame);
      delayMicroseconds(DELAI_APRES_PREAMBULE_US);
      m_oSerie.write(abyBloc + uiDebutTrame, uiTaille - uiDebutTrame);
    } else {
      m_oSerie.write(abyBloc, uiTaille);   // flux continu
    }
    m_oSerie.flush();
    delayMicroseconds(DELAI_FIN_EMISSION_US);
    digitalWrite(byBroche, niveauRepos());
  }
  int lire() override { return m_oSerie.available() ? m_oSerie.read() : -1; }
  uint32_t maintenant() override { return millis(); }

 private:
  HardwareSerial& m_oSerie; const SConfigReseau& m_oConfig;
  int niveauEmission() const { return m_oConfig.byNiveauDirection ? HIGH : LOW; }
  int niveauRepos() const { return m_oConfig.byNiveauDirection ? LOW : HIGH; }
};

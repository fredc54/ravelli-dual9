// =============================================================================================
//  Registre des trames inconnues : chaque trame différente que le décodeur ne reconnaît pas est gardée une seule fois,
//  avec son origine (poêle ou télécommande), le nombre de fois où elle a été vue (dont combien de fois spontanément,
//  c'est-à-dire sans que le module l'ait demandée) et les dates de première et dernière vue.
//  Sert à compléter le dictionnaire des trames. Gardé en RAM seulement (aucune écriture en flash : vidé au redémarrage).
//  Aucune dépendance à Arduino : se teste sur PC.
// =============================================================================================
#pragma once
#include "ravelli_protocole.h"
#include <functional>
#include <vector>
#include <string>
#include <string.h>
#include <time.h>
#include <algorithm>

namespace rv {

struct SInconnue {
  uint8_t byOrigine = 0;                 // premier octet de la trame : 0x11 = poêle, 0x21 = télécommande
  uint8_t byNb = 0; uint8_t aby[TAILLE_MAX_TRAME] = {0};
  uint32_t uiVue = 0, uiSpontanee = 0;   // nombre de fois vue, dont sans demande du module
  uint32_t uiPremiere = 0, uiDerniere = 0;   // secondes depuis 1970 (0 = heure inconnue au moment de la vue)
};

class CRegistreInconnues {
 public:
  static const size_t NB_MAX = 32;
  std::function<uint32_t()> m_fnHeure = [] { return 0u; };   // fournie par l'application (horloge NTP)

  // Note une trame inconnue. Quand le registre est plein, la trame la plus anciennement vue laisse sa place.
  void noter(const uint8_t* pbyTrame, size_t uiNb, bool boSpontanee) {
    if (uiNb == 0 || uiNb > TAILLE_MAX_TRAME) return;
    const uint32_t uiHeure = m_fnHeure();
    for (auto& rEntree : m_voEntrees) {
      if (rEntree.byNb == uiNb && memcmp(rEntree.aby, pbyTrame, uiNb) == 0) {
        rEntree.uiVue++; if (boSpontanee) rEntree.uiSpontanee++; rEntree.uiDerniere = uiHeure; m_uiOrdre++; m_voOrdre[&rEntree - &m_voEntrees[0]] = m_uiOrdre; return;
      }
    }
    SInconnue oNouvelle; oNouvelle.byOrigine = pbyTrame[0]; oNouvelle.byNb = (uint8_t)uiNb; memcpy(oNouvelle.aby, pbyTrame, uiNb);
    oNouvelle.uiVue = 1; oNouvelle.uiSpontanee = boSpontanee ? 1 : 0; oNouvelle.uiPremiere = uiHeure; oNouvelle.uiDerniere = uiHeure;
    m_uiOrdre++;
    if (m_voEntrees.size() < NB_MAX) { m_voEntrees.push_back(oNouvelle); m_voOrdre.push_back(m_uiOrdre); }
    else {
      size_t uiPlusAncienne = 0; for (size_t uiRang = 1; uiRang < m_voOrdre.size(); uiRang++) if (m_voOrdre[uiRang] < m_voOrdre[uiPlusAncienne]) uiPlusAncienne = uiRang;
      m_voEntrees[uiPlusAncienne] = oNouvelle; m_voOrdre[uiPlusAncienne] = m_uiOrdre;
    }
  }
  size_t nombre() const { return m_voEntrees.size(); }
  const std::vector<SInconnue>& entrees() const { return m_voEntrees; }
  void vider() { m_voEntrees.clear(); m_voOrdre.clear(); }

  // Octet de commande d'une trame : 3e octet (après origine et 2e adresse), 0 si la trame est trop courte.
  static uint8_t octetCommande(const SInconnue& rEntree) { return rEntree.byNb > 2 ? rEntree.aby[2] : 0; }

  // Ordre d'affichage : vues le plus récemment d'abord, ou (boTriCommande) par octet de commande puis par fréquence décroissante.
  std::vector<size_t> ordre(bool boTriCommande) const {
    std::vector<size_t> vuiRang; for (size_t uiRang = 0; uiRang < m_voEntrees.size(); uiRang++) vuiRang.push_back(uiRang);
    if (boTriCommande) std::stable_sort(vuiRang.begin(), vuiRang.end(), [this](size_t uiA, size_t uiB) {
      const uint8_t byA = octetCommande(m_voEntrees[uiA]), byB = octetCommande(m_voEntrees[uiB]);
      if (byA != byB) return byA < byB; return m_voEntrees[uiA].uiVue > m_voEntrees[uiB].uiVue; });
    else for (size_t uiI = 1; uiI < vuiRang.size(); uiI++) for (size_t uiJ = uiI; uiJ > 0 && m_voOrdre[vuiRang[uiJ]] > m_voOrdre[vuiRang[uiJ - 1]]; uiJ--) std::swap(vuiRang[uiJ], vuiRang[uiJ - 1]);   // plus récentes d'abord
    return vuiRang;
  }

  // JSON : les uiMax premières trames (uiMax = 0 : toutes), dans l'ordre choisi.
  std::string enJson(size_t uiMax, bool boTriCommande = false) const {
    const std::vector<size_t> vuiRang = ordre(boTriCommande);
    std::string strJson = "{\"nb\":" + std::to_string(m_voEntrees.size()) + ",\"trames\":[";
    size_t uiNbSorties = 0;
    for (size_t uiRang : vuiRang) {
      if (uiMax && uiNbSorties >= uiMax) break;
      const SInconnue& rEntree = m_voEntrees[uiRang];
      if (uiNbSorties++) strJson += ",";
      strJson += std::string("{\"origine\":\"") + (rEntree.byOrigine == ADRESSE_POELE ? "poêle" : rEntree.byOrigine == ADRESSE_TELECOMMANDE ? "télécommande" : "inconnue") + "\",\"trame\":\"" + versHexa(rEntree.aby, rEntree.byNb) + "\",\"vue\":" + std::to_string(rEntree.uiVue)
        + ",\"spontanee\":" + std::to_string(rEntree.uiSpontanee) + ",\"premiere\":" + std::to_string(rEntree.uiPremiere) + ",\"derniere\":" + std::to_string(rEntree.uiDerniere) + "}";
    }
    return strJson + "]}";
  }

  // CSV (séparateur « ; ») trié par octet de commande puis par fréquence, avec les heures locales (vides si l'heure était inconnue).
  std::string enCsv() const {
    auto heure = [](uint32_t uiSecondes) { if (!uiSecondes) return std::string(); time_t tHeure = (time_t)uiSecondes; struct tm oHeure; localtime_r(&tHeure, &oHeure); char acTexte[24]; snprintf(acTexte, sizeof acTexte, "%04d-%02d-%02d %02d:%02d:%02d", oHeure.tm_year + 1900, oHeure.tm_mon + 1, oHeure.tm_mday, oHeure.tm_hour, oHeure.tm_min, oHeure.tm_sec); return std::string(acTexte); };
    std::string strCsv = "commande;trame;origine;vue;spontanee;premiere;derniere\r\n";
    for (size_t uiRang : ordre(true)) {
      const SInconnue& rEntree = m_voEntrees[uiRang];
      strCsv += (rEntree.byNb > 2 ? versHexa(rEntree.aby + 2, 1) : std::string()) + ";" + versHexa(rEntree.aby, rEntree.byNb) + ";" + (rEntree.byOrigine == ADRESSE_POELE ? "poele" : rEntree.byOrigine == ADRESSE_TELECOMMANDE ? "telecommande" : "inconnue")
        + ";" + std::to_string(rEntree.uiVue) + ";" + std::to_string(rEntree.uiSpontanee) + ";" + heure(rEntree.uiPremiere) + ";" + heure(rEntree.uiDerniere) + "\r\n";
    }
    return strCsv;
  }

 private:
  std::vector<SInconnue> m_voEntrees; std::vector<uint32_t> m_voOrdre; uint32_t m_uiOrdre = 0;
};

}  // namespace rv

// =============================================================================================
//  Sérialisation pour la page de debug : état complet (octets bruts + valeur décodée), journal,
//  statistiques et export CSV rejouable dans PGDebug.
// =============================================================================================
#pragma once
#include "ravelli_maitre.h"

namespace rv {

// Échappe une chaîne pour l'insérer dans un texte JSON.
inline std::string echapperJson(const std::string& strTexte) {
  std::string strSortie; strSortie.reserve(strTexte.size() + 8);
  for (unsigned char chCourant : strTexte) {
    if (chCourant == '"' || chCourant == '\\') { strSortie += '\\'; strSortie += (char)chCourant; }
    else if (chCourant == '\n') strSortie += "\\n";
    else if (chCourant == '\r') strSortie += "\\r";
    else if (chCourant == '\t') strSortie += "\\t";
    else if (chCourant < 0x20) { char acCode[8]; snprintf(acCode, sizeof acCode, "\\u%04x", chCourant); strSortie += acCode; }
    else strSortie += (char)chCourant;
  }
  return strSortie;
}

// Une ligne du tableau d'état : libellé, valeur décodée, octets bruts.
struct SLigneEtat { std::string strLibelle, strValeur, strBrut; };

// Toutes les valeurs connues, avec les octets bruts pour pouvoir juger le décodage.
inline std::vector<SLigneEtat> lignesEtat(const SEtat& oEtat) {
  std::vector<SLigneEtat> voLignes; char acTexte[128];
  auto ajouterNombre = [&](const char* pcLibelle, bool boConnu, double dValeur, const char* pcUnite, const std::string& strBrut) {
    if (!boConnu) { voLignes.push_back({pcLibelle, "—", ""}); return; }
    snprintf(acTexte, sizeof acTexte, "%g%s%s", dValeur, pcUnite[0] ? " " : "", pcUnite); voLignes.push_back({pcLibelle, acTexte, strBrut});
  };
  auto hexa1 = [&](uint8_t byValeur) { return versHexa(&byValeur, 1); };
  if (oEtat.boEtatOk) { snprintf(acTexte, sizeof acTexte, "%u – %s", oEtat.byEtat, nomEtat(oEtat.byEtat)); voLignes.push_back({"état du poêle", acTexte, hexa1(oEtat.byEtat) + " | " + hexa1(oEtat.byEtat6) + " " + hexa1(oEtat.byEtat7)}); }
  else voLignes.push_back({"état du poêle", "—", ""});
  if (oEtat.boAlarmeOk) { snprintf(acTexte, sizeof acTexte, "%u – %s", oEtat.byAlarme, nomEtatAlarme(oEtat.byAlarme).c_str()); voLignes.push_back({"état alarme", acTexte, hexa1(oEtat.byAlarme)}); }
  else voLignes.push_back({"état alarme", "—", ""});
  if (oEtat.boEtatCourtOk) { snprintf(acTexte, sizeof acTexte, "%u – %s", oEtat.byEtatCourt, nomEtat(oEtat.byEtatCourt)); voLignes.push_back({"état court (10 07 02)", acTexte, hexa1(oEtat.byEtatCourt) + " " + hexa1(oEtat.byEtatCourt6)}); }
  if (oEtat.boAffAlarmeOk) { snprintf(acTexte, sizeof acTexte, "0x%02X – %s", oEtat.byAffAlarme, nomAffichageAlarme(oEtat.byAffAlarme)); voLignes.push_back({"affichage alarme", acTexte, hexa1(oEtat.byAffAlarme)}); }
  if (oEtat.boAffAlarmeSuiteOk) voLignes.push_back({"affichage alarme (suite)", hexa1(oEtat.byAffAlarmeSuite), hexa1(oEtat.byAffAlarmeSuite)});
  ajouterNombre("température fumées", oEtat.boFumeesOk, oEtat.byFumees, "°C", hexa1(oEtat.byFumees) + " " + hexa1(oEtat.byFumees6));
  ajouterNombre("température carte électronique", oEtat.boCarteOk, oEtat.temperatureCarte(), "°C", hexa1(oEtat.byCarteBrut) + " (demi-degrés)");
  if (oEtat.boFoyerOk) {
    snprintf(acTexte, sizeof acTexte, "%u tr/min ?", (unsigned)oEtat.vitesseVentil());
    voLignes.push_back({"vitesse ventilateur (unité/centaine)", acTexte, hexa1(oEtat.byVentilUnite) + " " + hexa1(oEtat.byVentilCentaine) + " (U+C×" + std::to_string(RV_BASE_MOT) + " ; U+C×256 = " + std::to_string(oEtat.byVentilUnite + oEtat.byVentilCentaine * 256) + ")"});
    snprintf(acTexte, sizeof acTexte, "%u °C", (unsigned)oEtat.temperatureFoyer());
    voLignes.push_back({"température foyer", acTexte, hexa1(oEtat.byFoyerUnite) + " " + hexa1(oEtat.byFoyerCentaine) + " (U+C×" + std::to_string(RV_BASE_MOT) + " ; U+C×256 = " + std::to_string(oEtat.byFoyerUnite + oEtat.byFoyerCentaine * 256) + ")"});
    snprintf(acTexte, sizeof acTexte, "%u – %s", oEtat.byFoyerEtat, nomEtat(oEtat.byFoyerEtat)); voLignes.push_back({"état (trame foyer)", acTexte, hexa1(oEtat.byFoyerEtat) + " | début " + hexa1(oEtat.byFoyer5) + " " + hexa1(oEtat.byFoyer6)});
  } else { voLignes.push_back({"vitesse ventilateur", "—", ""}); voLignes.push_back({"température foyer", "—", ""}); }
  const struct { uint8_t byNumero; const char* pcNom; } TABLE_PARAM[] = {{0x52, "puissance de chauffe"}, {0x53, "consigne"}, {0x58, "ventilation"}, {0x61, "chronothermostat"}, {0x5E, "confort climat"},
    {0x5F, "retard extinction confort"}, {0x60, "écart redémarrage confort"}, {0x5C, "set air/granulés : granulés"}, {0x5D, "set air/granulés : air"}};
  for (const auto& rLigne : TABLE_PARAM) {
    const SParametre& oParam = oEtat.aoParametre[rLigne.byNumero];
    if (oParam.boValide) { snprintf(acTexte, sizeof acTexte, "%u", oParam.byValeur); voLignes.push_back({rLigne.pcNom, acTexte, "attr " + hexa1(oParam.byAttr0) + " " + hexa1(oParam.byAttr1) + " " + hexa1(oParam.byAttr2) + " | val " + hexa1(oParam.byValeur)}); }
    else voLignes.push_back({rLigne.pcNom, "—", ""});
  }
  if (oEtat.boCompteursOk) {
    snprintf(acTexte, sizeof acTexte, "%u h", (unsigned)oEtat.partielHeures()); voLignes.push_back({"heures depuis entretien", acTexte, hexa1(oEtat.byPartielUnite) + " " + hexa1(oEtat.byPartielCentaine)});
    snprintf(acTexte, sizeof acTexte, "%u h", (unsigned)oEtat.totalHeures()); voLignes.push_back({"heures totales", acTexte, hexa1(oEtat.byTotalUnite) + " " + hexa1(oEtat.byTotalCentaine)});
    snprintf(acTexte, sizeof acTexte, "%u", (unsigned)oEtat.nbAllumages()); voLignes.push_back({"nombre d'allumages", acTexte, hexa1(oEtat.byAllumagesUnite) + " " + hexa1(oEtat.byAllumagesCentaine)});
  } else voLignes.push_back({"compteurs", "—", ""});
  ajouterNombre("durée chargement vis sans fin", oEtat.boVisDureeOk, oEtat.byVisDuree, "s", hexa1(oEtat.byVisDuree));
  ajouterNombre("durée restante vis sans fin", oEtat.boVisResteOk, oEtat.usVisReste, "s", hexa1(oEtat.byVisReste5) + " " + hexa1(oEtat.byVisReste6));
  if (oEtat.boVisChargeOk) voLignes.push_back({"chargement vis sans fin", oEtat.byVisCharge == 0 ? "possible" : "impossible", hexa1(oEtat.byVisCharge)});
  if (oEtat.boDateOk) { snprintf(acTexte, sizeof acTexte, "%02u:%02u  jour %u  %02u/%02u/20%02u", oEtat.byDateHeure, oEtat.byDateMinute, oEtat.byDateJourSemaine, oEtat.byDateJour, oEtat.byDateMois, oEtat.byDateAn); voLignes.push_back({"date/heure du poêle", acTexte, ""}); }
  if (oEtat.boAmbianteOk) { snprintf(acTexte, sizeof acTexte, "%u °C", oEtat.byAmbiante); voLignes.push_back({"ambiante vue sur le bus", acTexte, hexa1(oEtat.byAmbiante)}); }
  for (int iNumero = 1; iNumero <= 4; iNumero++) {
    const SChrono& oChrono = oEtat.aoChrono[iNumero];
    if (!oChrono.boValide) { voLignes.push_back({"chrono " + std::to_string(iNumero), "—", ""}); continue; }
    std::string strJours; const char* APC_JOURS[] = {"L", "M", "Me", "J", "V", "S", "D"};
    for (int iJour = 0; iJour < 7; iJour++) if (oChrono.byJours & (1 << iJour)) strJours += APC_JOURS[iJour];
    snprintf(acTexte, sizeof acTexte, "%02u:%02u→%02u:%02u  %s  P%u  %u°C  ventil %u", oChrono.byDebut / 6, (oChrono.byDebut % 6) * 10, oChrono.byFin / 6, (oChrono.byFin % 6) * 10, strJours.c_str(), oChrono.byPuissance, oChrono.byConsigne, oChrono.byVentil);
    voLignes.push_back({"chrono " + std::to_string(iNumero), acTexte, hexa1(oChrono.byDebut) + " " + hexa1(oChrono.byFin) + " " + hexa1(oChrono.byJours) + " " + hexa1(oChrono.byPuissance) + " " + hexa1(oChrono.byConsigne) + " " + hexa1(oChrono.byInconnu1) + " " + hexa1(oChrono.byInconnu2) + " " + hexa1(oChrono.byVentil)});
  }
  for (int iIndice = 0; iIndice < 10; iIndice++) {
    const SAlarme& oAlarme = oEtat.aoAlarme[iIndice];
    if (!oAlarme.boValide) continue;
    snprintf(acTexte, sizeof acTexte, "code %u le %02u/%02u/20%02u %02u:%02u", oAlarme.byCode, oAlarme.byJour, oAlarme.byMois, oAlarme.byAn, oAlarme.byHeure, oAlarme.byMinute);
    voLignes.push_back({"alarme " + std::to_string(iIndice + 1), acTexte, ""});
  }
  if (oEtat.boVersionCarteOk) voLignes.push_back({"firmware carte", oEtat.acVersionCarte, ""});
  if (oEtat.boVersionModeleOk) voLignes.push_back({"modèle", oEtat.acVersionModele, ""});
  static const uint8_t ABY_PARAMETRES_DIVERS[] = {0x00, 0x07, 0x0D, 0x15, 0x17, 0x1D, 0x23, 0x26, 0x63, 0x1F, 0x43};
  for (uint8_t byNumero : ABY_PARAMETRES_DIVERS) {
    const SParametre& oParam = oEtat.aoParametre[byNumero];
    if (!oParam.boValide) continue;
    snprintf(acTexte, sizeof acTexte, "%u", oParam.byValeur);
    voLignes.push_back({std::string("param 0x") + versHexa(&byNumero, 1) + " " + nomParametre(byNumero), acTexte, hexa1(oParam.byAttr0) + " " + hexa1(oParam.byAttr1) + " " + hexa1(oParam.byAttr2) + " | " + hexa1(oParam.byValeur)});
  }
  return voLignes;
}

inline std::string etatEnJson(const SEtat& oEtat) {
  std::string strSortie = "["; bool boPremier = true;
  for (const auto& rLigne : lignesEtat(oEtat)) {
    if (!boPremier) strSortie += ",";
    boPremier = false;
    strSortie += "{\"k\":\"" + echapperJson(rLigne.strLibelle) + "\",\"v\":\"" + echapperJson(rLigne.strValeur) + "\",\"r\":\"" + echapperJson(rLigne.strBrut) + "\"}";
  }
  return strSortie + "]";
}

// Entrées du journal postérieures à uiApres (au plus uiNbMax, les plus récentes).
inline std::string journalEnJson(const CJournal& oJournal, uint32_t uiApres, size_t uiNbMax = 80) {
  std::string strSortie = "{\"last\":" + std::to_string(oJournal.m_uiDernierNumero) + ",\"e\":[";
  uint32_t uiDepart = uiApres + 1; if (uiDepart < oJournal.plusAncienNumero()) uiDepart = oJournal.plusAncienNumero();
  if (oJournal.m_uiDernierNumero >= uiDepart && oJournal.m_uiDernierNumero - uiDepart + 1 > uiNbMax) uiDepart = oJournal.m_uiDernierNumero - (uint32_t)uiNbMax + 1;
  bool boPremier = true;
  for (uint32_t uiNumero = uiDepart; uiNumero <= oJournal.m_uiDernierNumero; uiNumero++) {
    const SEntreeJournal* pEntree = oJournal.parNumero(uiNumero); if (!pEntree) continue;
    if (!boPremier) strSortie += ",";
    boPremier = false;
    strSortie += "{\"s\":" + std::to_string(pEntree->uiNumero) + ",\"t\":" + std::to_string(pEntree->uiDebut) + ",\"u\":" + std::to_string(pEntree->uiFin) + ",\"d\":" + std::to_string(pEntree->byDirection) +
                 ",\"f\":" + std::to_string(pEntree->byDrapeaux) + ",\"r\":" + std::to_string(pEntree->sRtt) + ",\"h\":\"" + versHexa(pEntree->aby, pEntree->byNb) + "\",\"x\":\"" + echapperJson(pEntree->acDescription) + "\"}";
  }
  return strSortie + "]}";
}

inline std::string statistiquesEnJson(const CMaitre& oMaitre, uint32_t uiMaintenant) {
  const SStatistiques& oStats = oMaitre.m_oStats; char acTexte[512];
  snprintf(acTexte, sizeof acTexte, "{\"tx\":%u,\"rx\":%u,\"unk\":%u,\"gb\":%u,\"ge\":%u,\"to\":%u,\"re\":%u,\"dr\":%u,\"ok\":%u,\"echo\":%u,\"unkh\":%u,\"om\":%u,\"sp\":%u,\"rtt\":%u,\"rttMax\":%u,\"rttAvg\":%.0f,\"q\":%u,\"up\":%u,\"room\":%.1f,\"roomAge\":%d,\"roomByte\":%u}",
           oStats.uiEmissions, oStats.uiReceptionsOk, oStats.uiReceptionsInconnues, oStats.uiOctetsBruit, oStats.uiEvenementsBruit, oStats.uiSansReponse, oStats.uiRenvois, oStats.uiAbandons, oStats.uiTerminees,
           oStats.uiEchosOk, oStats.uiInconnuesSansEntete, oStats.uiAutresMaitres, oStats.uiSpontanees, oStats.uiRttDernier, oStats.uiRttMax, oStats.fRttMoyen, (unsigned)oMaitre.nbEnAttente(), uiMaintenant / 1000,
           oMaitre.m_fAmbiante, oMaitre.m_boAmbianteConnue ? (int)((uiMaintenant - oMaitre.m_uiDateAmbiante) / 1000) : -1, oMaitre.octetAmbiante());
  return acTexte;
}

// Format lu par PGDebug (colonnes « Time [s] » et « Decoded Protocol Result », un octet par ligne, 0xHH) ; 10 bits par octet.
inline std::string exportCsv(const CJournal& oJournal, uint32_t uiBauds) {
  std::string strSortie = "Time [s],Decoded Protocol Result,Direction\n"; char acLigne[96];
  double dMsParOctet = 10000.0 / (uiBauds ? uiBauds : 4800);
  for (uint32_t uiNumero = oJournal.plusAncienNumero(); uiNumero <= oJournal.m_uiDernierNumero && oJournal.m_uiDernierNumero; uiNumero++) {
    const SEntreeJournal* pEntree = oJournal.parNumero(uiNumero); if (!pEntree) continue;
    if (pEntree->byDirection != E_DIR_EMISSION && pEntree->byDirection != E_DIR_RECEPTION && pEntree->byDirection != E_DIR_REQUETE && pEntree->byDirection != E_DIR_BRUIT) continue;
    for (uint8_t byRang = 0; byRang < pEntree->byNb; byRang++) {
      snprintf(acLigne, sizeof acLigne, "%.6f,0x%02X,%s\n", (pEntree->uiDebut + byRang * dMsParOctet) / 1000.0, pEntree->aby[byRang],
               pEntree->byDirection == E_DIR_EMISSION ? "TX" : pEntree->byDirection == E_DIR_RECEPTION ? "RX" : pEntree->byDirection == E_DIR_REQUETE ? "REQ" : "BRUIT");
      strSortie += acLigne;
    }
  }
  return strSortie;
}

}  // namespace rv

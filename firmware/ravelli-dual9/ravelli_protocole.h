// =============================================================================================
//  Protocole du poêle Ravelli Dual 9 (carte Micronova, télécommande « Touch »)
//  CRC, construction des trames, reconnaissance, décodage, état du poêle, assemblage des octets.
//  Aucune dépendance à Arduino : ce fichier se teste tel quel sur un PC.
//  Sources : Dictionnaire (modifié), PGDebug, MQTT2Ravelli.
// =============================================================================================
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string>
#include <vector>
#include <initializer_list>
#include "alarmes_poele.h"

// Les mots à 2 octets du dictionnaire sont donnés en « unité » + « centaine » : valeur = unité + centaine x RV_BASE_MOT.
// (La page de debug affiche aussi l'autre hypothèse, x256, pour permettre de trancher sur le poêle réel.)
#ifndef RV_BASE_MOT
#define RV_BASE_MOT 100
#endif

namespace rv {

static const uint8_t ADRESSE_TELECOMMANDE = 0x21;   // premier octet d'une trame télécommande -> poêle
static const uint8_t ADRESSE_POELE        = 0x11;   // premier octet d'une trame poêle -> télécommande
static const size_t  TAILLE_MAX_TRAME     = 48;
static const size_t  LONGUEUR_MAX_PLAUSIBLE = 32;   // plus longue trame réelle vue : 25 octets ; au-delà, une suite d'octets au CRC nul par hasard est du bruit

// CRC16/XMODEM (valeur initiale 0, polynôme 0x1021), envoyé octet de poids fort en premier.
// Propriété utile : le CRC d'une trame complète (CRC compris) vaut toujours 0.
inline uint16_t calculerCrc16(const uint8_t* pbyDonnees, size_t uiNbOctets) {
  uint16_t usCrc = 0;
  for (size_t uiOctet = 0; uiOctet < uiNbOctets; uiOctet++) {
    usCrc ^= (uint16_t)pbyDonnees[uiOctet] << 8;
    for (int iBit = 0; iBit < 8; iBit++) usCrc = (usCrc & 0x8000) ? (uint16_t)((usCrc << 1) ^ 0x1021) : (uint16_t)(usCrc << 1);
  }
  return usCrc;
}

// Une trame complète (octets + longueur).
struct STrame {
  uint8_t aby[TAILLE_MAX_TRAME];
  uint8_t byNb = 0;
  void vider() { byNb = 0; }
  bool ajouter(uint8_t byValeur) { if (byNb >= TAILLE_MAX_TRAME) return false; aby[byNb++] = byValeur; return true; }
  bool identique(const STrame& oAutre) const { return byNb == oAutre.byNb && memcmp(aby, oAutre.aby, byNb) == 0; }
};

// Construit une trame et lui ajoute son CRC.
//  byOrigine  : ADRESSE_TELECOMMANDE ou ADRESSE_POELE
//  byAdresse2 : 0xCC (sans fil, valeur qui fonctionne avec le poêle), 0x00 (filaire) ou 0x51 (« mode sans fil », note de 2022)
//  lstCorps   : octets qui suivent l'adresse 2
inline STrame construireTrame(uint8_t byOrigine, uint8_t byAdresse2, std::initializer_list<uint8_t> lstCorps) {
  STrame oTrame; oTrame.ajouter(byOrigine); oTrame.ajouter(byAdresse2);
  for (uint8_t byOctet : lstCorps) oTrame.ajouter(byOctet);
  uint16_t usCrc = calculerCrc16(oTrame.aby, oTrame.byNb);
  oTrame.ajouter(usCrc >> 8); oTrame.ajouter(usCrc & 0xFF);
  return oTrame;
}
// Même chose avec un corps donné sous forme de tableau.
inline STrame construireTrameTableau(uint8_t byOrigine, uint8_t byAdresse2, const uint8_t* pbyCorps, size_t uiNbCorps) {
  STrame oTrame; oTrame.ajouter(byOrigine); oTrame.ajouter(byAdresse2);
  for (size_t uiOctet = 0; uiOctet < uiNbCorps; uiOctet++) oTrame.ajouter(pbyCorps[uiOctet]);
  uint16_t usCrc = calculerCrc16(oTrame.aby, oTrame.byNb);
  oTrame.ajouter(usCrc >> 8); oTrame.ajouter(usCrc & 0xFF);
  return oTrame;
}
inline bool trameValide(const uint8_t* pbyTrame, size_t uiNbOctets) { return uiNbOctets >= 5 && calculerCrc16(pbyTrame, uiNbOctets) == 0; }

// ---- Requêtes (télécommande -> poêle). Le paramètre byAdr2 est l'adresse 2 configurée (0x00 ou 0x51).
namespace requete {
  inline STrame temperatureAmbiante(uint8_t byAdr2, uint8_t byTemperature) { return construireTrame(0x21, byAdr2, {0x11, 0x00, 0x01, byTemperature}); }
  inline STrame lireParametre(uint8_t byAdr2, uint8_t byNumero)             { return construireTrame(0x21, byAdr2, {0x01, 0x00, byNumero}); }
  inline STrame ecrireParametre(uint8_t byAdr2, uint8_t byNumero, uint8_t byValeur) { return construireTrame(0x21, byAdr2, {0x02, 0x00, byNumero, byValeur}); }
  inline STrame etatCourt(uint8_t byAdr2)          { return construireTrame(0x21, byAdr2, {0x10, 0x07, 0x02}); }
  inline STrame etatLong(uint8_t byAdr2)           { return construireTrame(0x21, byAdr2, {0x10, 0x07, 0x04}); }
  inline STrame affichageAlarme(uint8_t byAdr2)    { return construireTrame(0x21, byAdr2, {0x10, 0x07, 0x01}); }
  inline STrame affichageAlarmeSuite(uint8_t byAdr2) { return construireTrame(0x21, byAdr2, {0x10, 0x0A, 0x01}); }
  inline STrame suiteVentilation(uint8_t byAdr2)   { return construireTrame(0x21, byAdr2, {0x10, 0x13, 0x01}); }
  inline STrame synthese1(uint8_t byAdr2)          { return construireTrame(0x21, byAdr2, {0x13}); }
  inline STrame synthese2(uint8_t byAdr2)          { return construireTrame(0x21, byAdr2, {0x10, 0x17, 0x01}); }
  inline STrame temperatureFumees(uint8_t byAdr2)  { return construireTrame(0x21, byAdr2, {0x10, 0x1E, 0x02}); }
  inline STrame temperatureCarte(uint8_t byAdr2)   { return construireTrame(0x21, byAdr2, {0x10, 0x12, 0x01}); }
  inline STrame foyer(uint8_t byAdr2)              { return construireTrame(0x21, byAdr2, {0x10, 0x01, 0x07}); }
  inline STrame dureeChargementVis(uint8_t byAdr2) { return construireTrame(0x21, byAdr2, {0x10, 0x0B, 0x01}); }
  inline STrame resteChargementVis(uint8_t byAdr2) { return construireTrame(0x21, byAdr2, {0x10, 0x0A, 0x02}); }
  inline STrame marcheArret(uint8_t byAdr2)        { return construireTrame(0x21, byAdr2, {0x07, 0x01}); }   // bascule : la même trame allume et éteint
  inline STrame chargerVis(uint8_t byAdr2)         { return construireTrame(0x21, byAdr2, {0x07, 0x08}); }
  inline STrame inconnue22(uint8_t byAdr2)         { return construireTrame(0x21, byAdr2, {0x07, 0x0C}); }
  inline STrame lireDate(uint8_t byAdr2)           { return construireTrame(0x21, byAdr2, {0x0F}); }
  // byMinute 0-59, byHeure 0-23, byJourSemaine 1 (lundi) à 7 (dimanche), byJour 1-31, byMois 1-12, byAn 0-99
  inline STrame ecrireDate(uint8_t byAdr2, uint8_t byMinute, uint8_t byHeure, uint8_t byJourSemaine, uint8_t byJour, uint8_t byMois, uint8_t byAn) {
    return construireTrame(0x21, byAdr2, {0x08, byMinute, byHeure, byJourSemaine, byJour, byMois, byAn});
  }
  // byNumero 1 à 4 (sur le bus : 0 à 3)
  inline STrame lireChrono(uint8_t byAdr2, uint8_t byNumero) { return construireTrame(0x21, byAdr2, {0x04, (uint8_t)(byNumero - 1)}); }
  inline STrame ecrireChrono(uint8_t byAdr2, uint8_t byNumero, uint8_t byDebut, uint8_t byFin, uint8_t byJours, uint8_t byPuissance, uint8_t byConsigne, uint8_t byInconnu1, uint8_t byInconnu2, uint8_t byVentil) {
    return construireTrame(0x21, byAdr2, {0x05, (uint8_t)(byNumero - 1), byDebut, byFin, byJours, byPuissance, byConsigne, byInconnu1, byInconnu2, byVentil});
  }
  inline STrame entreeAlarme(uint8_t byAdr2, uint8_t byIndice) { return construireTrame(0x21, byAdr2, {0x03, byIndice}); }
  inline STrame compteurs(uint8_t byAdr2)          { return construireTrame(0x21, byAdr2, {0x06}); }
  inline STrame versionCarte(uint8_t byAdr2)       { return construireTrame(0x21, byAdr2, {0x12}); }
  inline STrame versionModele(uint8_t byAdr2)      { return construireTrame(0x21, byAdr2, {0x0A}); }
}

// Nombre d'octets (à partir de l'octet 2) qui identifient la réponse à une requête.
inline size_t longueurCle(const uint8_t* pbyRequete) {
  switch (pbyRequete[2]) {
    case 0x10: case 0x01: case 0x02: case 0x11: return 3;
    case 0x03: case 0x04: case 0x05: case 0x07: return 2;
    default: return 1;
  }
}
// Une réponse du poêle correspond-elle à la requête envoyée ?
inline bool reponseCorrespond(const uint8_t* pbyRequete, size_t uiNbRequete, const uint8_t* pbyReponse, size_t uiNbReponse) {
  if (uiNbRequete < 5 || uiNbReponse < 5 || pbyReponse[0] != ADRESSE_POELE) return false;
  size_t uiCle = longueurCle(pbyRequete);
  if (uiNbReponse < 2 + uiCle + 2) return false;
  return memcmp(pbyRequete + 2, pbyReponse + 2, uiCle) == 0;
}

// Type d'une trame reconnue.
enum ETypeTrame : uint8_t {
  E_TRAME_INCONNUE, E_TRAME_AMBIANTE, E_TRAME_PARAM_LECTURE, E_TRAME_PARAM_ECRITURE, E_TRAME_ETAT_COURT, E_TRAME_ETAT_LONG,
  E_TRAME_AFF_ALARME, E_TRAME_AFF_ALARME_SUITE, E_TRAME_SUITE_VENTIL, E_TRAME_SYNTHESE1, E_TRAME_SYNTHESE2, E_TRAME_FUMEES,
  E_TRAME_CARTE, E_TRAME_FOYER, E_TRAME_VIS_DUREE, E_TRAME_VIS_RESTE, E_TRAME_MARCHE_ARRET, E_TRAME_VIS_CHARGE, E_TRAME_INCONNUE22,
  E_TRAME_DATE_LECTURE, E_TRAME_DATE_ECRITURE, E_TRAME_CHRONO_LECTURE, E_TRAME_CHRONO_ECRITURE, E_TRAME_ALARME_ENTREE,
  E_TRAME_COMPTEURS, E_TRAME_VERSION_CARTE, E_TRAME_VERSION_MODELE
};

// Reconnaît une trame complète (CRC compris).
inline ETypeTrame reconnaitreTrame(const uint8_t* pby, size_t uiNb) {
  if (uiNb < 5) return E_TRAME_INCONNUE;
  size_t uiCorps = uiNb - 2;   // nombre d'octets avant le CRC
  switch (pby[2]) {
    case 0x11: if (uiCorps >= 5 && pby[3] == 0 && pby[4] == 1) return E_TRAME_AMBIANTE; break;
    case 0x01: if (uiCorps >= 5 && pby[3] == 0) return E_TRAME_PARAM_LECTURE; break;
    case 0x02: if (uiCorps >= 5 && pby[3] == 0) return E_TRAME_PARAM_ECRITURE; break;
    case 0x10:
      if (uiCorps < 5) break;
      if (pby[3] == 0x07 && pby[4] == 0x02) return E_TRAME_ETAT_COURT;
      if (pby[3] == 0x07 && pby[4] == 0x04) return E_TRAME_ETAT_LONG;
      if (pby[3] == 0x07 && pby[4] == 0x01) return E_TRAME_AFF_ALARME;
      if (pby[3] == 0x0A && pby[4] == 0x01) return E_TRAME_AFF_ALARME_SUITE;
      if (pby[3] == 0x0A && pby[4] == 0x02) return E_TRAME_VIS_RESTE;
      if (pby[3] == 0x13 && pby[4] == 0x01) return E_TRAME_SUITE_VENTIL;
      if (pby[3] == 0x17 && pby[4] == 0x01) return E_TRAME_SYNTHESE2;
      if (pby[3] == 0x1E && pby[4] == 0x02) return E_TRAME_FUMEES;
      if (pby[3] == 0x12 && pby[4] == 0x01) return E_TRAME_CARTE;
      if (pby[3] == 0x01 && pby[4] == 0x07) return E_TRAME_FOYER;
      if (pby[3] == 0x0B && pby[4] == 0x01) return E_TRAME_VIS_DUREE;
      break;
    case 0x07:
      if (uiCorps >= 4 && pby[3] == 0x01) return E_TRAME_MARCHE_ARRET;
      if (uiCorps >= 4 && pby[3] == 0x08) return E_TRAME_VIS_CHARGE;
      if (uiCorps >= 4 && pby[3] == 0x0C) return E_TRAME_INCONNUE22;
      break;
    case 0x0F: return E_TRAME_DATE_LECTURE;
    case 0x08: return E_TRAME_DATE_ECRITURE;
    case 0x04: return E_TRAME_CHRONO_LECTURE;
    case 0x05: return E_TRAME_CHRONO_ECRITURE;
    case 0x03: return E_TRAME_ALARME_ENTREE;
    case 0x06: return E_TRAME_COMPTEURS;
    case 0x12: return E_TRAME_VERSION_CARTE;
    case 0x0A: return E_TRAME_VERSION_MODELE;
    case 0x13: return E_TRAME_SYNTHESE1;
  }
  return E_TRAME_INCONNUE;
}

inline const char* nomTrame(ETypeTrame eType) {
  switch (eType) {
    case E_TRAME_AMBIANTE: return "Température ambiante"; case E_TRAME_PARAM_LECTURE: return "Lecture paramètre"; case E_TRAME_PARAM_ECRITURE: return "Écriture paramètre";
    case E_TRAME_ETAT_COURT: return "État poêle (court)"; case E_TRAME_ETAT_LONG: return "État poêle + alarme"; case E_TRAME_AFF_ALARME: return "Affichage alarme";
    case E_TRAME_AFF_ALARME_SUITE: return "Affichage alarme (suite)"; case E_TRAME_SUITE_VENTIL: return "Suite ventilation"; case E_TRAME_SYNTHESE1: return "Retour écran synthèse 1";
    case E_TRAME_SYNTHESE2: return "Retour écran synthèse 2"; case E_TRAME_FUMEES: return "Température fumées"; case E_TRAME_CARTE: return "Température carte";
    case E_TRAME_FOYER: return "Foyer / ventilation / état"; case E_TRAME_VIS_DUREE: return "Durée chargement vis sans fin"; case E_TRAME_VIS_RESTE: return "Durée restante vis sans fin";
    case E_TRAME_MARCHE_ARRET: return "Marche/arrêt"; case E_TRAME_VIS_CHARGE: return "Chargement vis sans fin"; case E_TRAME_INCONNUE22: return "Trame inconnue 22";
    case E_TRAME_DATE_LECTURE: return "Date/heure (lecture)"; case E_TRAME_DATE_ECRITURE: return "Date/heure (écriture)"; case E_TRAME_CHRONO_LECTURE: return "Chrono (lecture)";
    case E_TRAME_CHRONO_ECRITURE: return "Chrono (écriture)"; case E_TRAME_ALARME_ENTREE: return "Liste alarmes (entrée)"; case E_TRAME_COMPTEURS: return "Compteurs";
    case E_TRAME_VERSION_CARTE: return "Version firmware carte"; case E_TRAME_VERSION_MODELE: return "Version modèle"; default: return "Trame inconnue";
  }
}

// Nom lisible d'un paramètre de la carte (numéro « xx » de la trame 01 00 xx).
inline const char* nomParametre(uint8_t byNumero) {
  switch (byNumero) {
    case 0x00: return "TRF1"; case 0x07: return "TRF9"; case 0x0D: return "TRF15"; case 0x15: return "TRF23"; case 0x17: return "TRF25 (RDS)";
    case 0x1D: return "TRF31"; case 0x23: return "TRF36"; case 0x26: return "TRF39"; case 0x1E: return "fin menu opérateur 1"; case 0x21: return "menu opérateur 1";
    case 0x1F: return "liste alarmes (début)"; case 0x43: return "touche"; case 0x52: return "puissance de chauffe"; case 0x53: return "consigne";
    case 0x58: return "ventilation"; case 0x5C: return "set air/granulés : granulés"; case 0x5D: return "set air/granulés : air"; case 0x5E: return "confort climat";
    case 0x5F: return "retard extinction confort"; case 0x60: return "écart redémarrage confort"; case 0x61: return "chronothermostat"; case 0x63: return "fin menu opérateur 2";
    default: return "?";
  }
}

// Libellé d'un code d'état du poêle (octet 5 de la trame « état long »).
inline const char* nomEtat(uint8_t byEtat) {
  switch (byEtat) {
    case 0x00: return "arrêté"; case 0x01: return "nettoyage du foyer"; case 0x02: return "attente arrivée pellets"; case 0x03: return "allumage bougie, arrivée pellets";
    case 0x04: return "non documenté"; case 0x05: return "foyer ventilé, flamme présente"; case 0x06: return "travail (ventilation frontale)"; case 0x07: return "sablier, nettoyage brasier";
    case 0x08: return "arrêt en cours, nettoyage final"; case 0x09: return "mode éco"; case 0x0A: return "défaut alarme (MQTT2Ravelli)"; case 0x0B: return "défaut alarme";
    case 0x11: return "modulation (consigne atteinte)"; case 0x12: return "pré-entrée éco (MQTT2Ravelli)"; case 0x13: return "modulation H2O (MQTT2Ravelli)"; case 0x1A: return "arrêt sur erreur (MQTT2Ravelli)"; case 0x17: return "alarme 5";
    default: return "inconnu";
  }
}
// Le poêle est-il « en marche » dans cet état ? L'état 8 (arrêt en cours) n'en fait pas partie : un ordre de marche y est accepté (poêle -> état 1).
inline bool etatEnMarche(uint8_t byEtat) {
  switch (byEtat) { case 1: case 2: case 3: case 5: case 6: case 7: case 9: case 0x11: case 0x12: case 0x13: return true; default: return false; }
}
// Octet [8] de « 10 07 04 » : les valeurs 0 à 4 et 6 à 8 sont des états (noms repris de MQTT2Ravelli, non vérifiés sur le Dual 9) ; les autres sont des codes d'alarme.
// Les libellés des codes viennent de la table unique alarmes_poele.h (notice Ravelli Dual 9). La notice numérote aussi 1 à 4 et 6 à 8 comme des codes : ces valeurs gardent leur nom d'état
// tant qu'on n'a pas prouvé que cet octet porte le code de la notice (sinon l'état « marche » (2) s'afficherait « Sonde K en défaut »).
// Hypothèse non prouvée : le code de l'historique des alarmes (trame 03 NN, octet [4]) utiliserait la même numérotation que cet octet [8] de « 10 07 04 ».
inline const char* nomEtatSimple(uint8_t byEtat) {
  switch (byEtat) {
    case 0: return "arrêt"; case 1: return "pause"; case 2: return "marche"; case 3: return "défaut"; case 4: return "télécommande (MQTT2Ravelli)";
    case 6: return "entrée éco (MQTT2Ravelli)"; case 7: return "nettoyage"; case 8: return "trappe pellets ouverte";
    default: return nullptr;
  }
}
inline std::string nomEtatAlarme(uint8_t byEtat) {
  const char* pcEtat = nomEtatSimple(byEtat);
  return pcEtat ? std::string(pcEtat) : libelleAlarme(byEtat);   // code absent de la table : « Alarme code N (inconnue) »
}
// Cause et solution de la notice pour la valeur de l'octet [8] (vides pour un état, un code hors notice ou un code inconnu).
inline std::string causeEtatAlarme(uint8_t byEtat)    { return nomEtatSimple(byEtat) ? std::string() : causeAlarme(byEtat); }
inline std::string solutionEtatAlarme(uint8_t byEtat) { return nomEtatSimple(byEtat) ? std::string() : solutionAlarme(byEtat); }
inline const char* nomAffichageAlarme(uint8_t byCode) {
  switch (byCode) { case 0x08: return "fin d'alarme"; case 0x0B: return "bip"; case 0x17: return "alarme 5"; case 0x18: return "alarme 6"; default: return "inconnu"; }
}
// Mot à 2 octets « unité + centaine ».
// Compteurs de la trame 06 : mot de 16 bits, octet bas puis octet haut (confirmé par l'afficheur de la télécommande : 1443 h, 18999 h, 6668 allumages).
inline uint32_t motOctets16(uint8_t byBas, uint8_t byHaut) { return (uint32_t)byBas + (uint32_t)byHaut * 256; }
inline uint32_t motUniteCentaine(uint8_t byUnite, uint8_t byCentaine) { return (uint32_t)byUnite + (uint32_t)byCentaine * RV_BASE_MOT; }

// ---- État du poêle tel que lu sur le bus ----
struct SParametre { bool boValide = false; uint8_t byAttr0 = 0, byAttr1 = 0, byAttr2 = 0, byValeur = 0; uint8_t byEcrit = 0; bool boEcritConnu = false; uint32_t uiHorodatage = 0; };
struct SChrono    { bool boValide = false; uint8_t byDebut = 0, byFin = 0, byJours = 0, byPuissance = 0, byConsigne = 0, byInconnu1 = 0, byInconnu2 = 0, byVentil = 0; uint32_t uiHorodatage = 0; };
struct SAlarme    { bool boValide = false; uint8_t byCode = 0, byJour = 0, byMois = 0, byAn = 0, byHeure = 0, byMinute = 0; };

struct SEtat {
  uint32_t uiVersion = 0;   // augmente à chaque changement de valeur : sert à ne publier sur MQTT que ce qui a changé
  // état du poêle et de l'alarme
  bool boEtatOk = false; uint8_t byEtat = 0, byEtat6 = 0, byEtat7 = 0; bool boAlarmeOk = false; uint8_t byAlarme = 0;
  bool boEtatCourtOk = false; uint8_t byEtatCourt = 0, byEtatCourt6 = 0;
  bool boAffAlarmeOk = false; uint8_t byAffAlarme = 0; bool boAffAlarmeSuiteOk = false; uint8_t byAffAlarmeSuite = 0;
  // températures
  bool boFumeesOk = false; uint8_t byFumees = 0, byFumees6 = 0;   // fumées, en °C
  bool boCarteOk = false; uint8_t byCarteBrut = 0;               // carte électronique, en demi-degrés
  bool boFoyerOk = false; uint8_t byFoyer5 = 0, byFoyer6 = 0, byVentilUnite = 0, byVentilCentaine = 0, byFoyerUnite = 0, byFoyerCentaine = 0, byFoyerEtat = 0;
  // vis sans fin
  bool boVisChargeOk = false; uint8_t byVisCharge = 0; bool boVisDureeOk = false; uint8_t byVisDuree = 0;
  bool boVisResteOk = false; uint16_t usVisReste = 0; uint8_t byVisReste5 = 0, byVisReste6 = 0;
  // compteurs (chaque valeur = unité + centaine)
  bool boCompteursOk = false; uint8_t byTotalUnite = 0, byTotalCentaine = 0, byPartielUnite = 0, byPartielCentaine = 0, byAllumagesUnite = 0, byAllumagesCentaine = 0;
  // date et heure du poêle
  bool boDateOk = false; uint32_t uiNbDateLues = 0; uint8_t byDateMinute = 0, byDateHeure = 0, byDateJourSemaine = 0, byDateJour = 0, byDateMois = 0, byDateAn = 0;
  // température ambiante vue passer sur le bus
  bool boAmbianteOk = false; uint8_t byAmbiante = 0;
  SParametre aoParametre[256];
  SChrono    aoChrono[5];    // indices 1 à 4
  SAlarme    aoAlarme[10];   // indices 0 à 9
  bool boVersionCarteOk = false, boVersionModeleOk = false; char acVersionCarte[24] = {0}, acVersionModele[20] = {0};
  bool boInconnu22Ok = false; uint8_t byInconnu22 = 0;
  uint32_t uiDernierRx = 0;   // date (ms) de la dernière trame valide reçue

  uint32_t totalHeures() const    { return motOctets16(byTotalUnite, byTotalCentaine); }       // 1er mot de la trame 06
  uint32_t partielHeures() const  { return motOctets16(byPartielUnite, byPartielCentaine); }   // 2e mot : heures depuis l'entretien
  uint32_t nbAllumages() const    { return motOctets16(byAllumagesUnite, byAllumagesCentaine); }
  uint32_t vitesseVentil() const  { return motUniteCentaine(byVentilUnite, byVentilCentaine); }
  uint32_t temperatureFoyer() const { return motUniteCentaine(byFoyerUnite, byFoyerCentaine); }
  float temperatureCarte() const  { return byCarteBrut / 2.0f; }
};

// Octets en hexadécimal (« 21 00 07 01 »).
inline std::string versHexa(const uint8_t* pbyDonnees, size_t uiNb, char chSeparateur = ' ') {
  std::string strSortie; char acOctet[4];
  for (size_t uiOctet = 0; uiOctet < uiNb; uiOctet++) {
    snprintf(acOctet, sizeof acOctet, "%02X", pbyDonnees[uiOctet]);
    if (uiOctet && chSeparateur) strSortie += chSeparateur;
    strSortie += acOctet;
  }
  return strSortie;
}

// Affecte une valeur et incrémente la version de l'état seulement si elle a changé.
template <class T> static inline void affecterSiChange(SEtat& oEtat, T& rDestination, T valeur) {
  if (rDestination != valeur) { rDestination = valeur; oEtat.uiVersion++; }
}

// Décode une trame valide (CRC bon) : met l'état à jour et renvoie dans strDescription une phrase lisible.
// Gère les réponses du poêle (0x11) et les requêtes de la télécommande (0x21, utile en mode espion).
inline ETypeTrame decoderTrame(const uint8_t* pby, size_t uiNb, SEtat& oEtat, uint32_t uiMaintenant, std::string& strDescription) {
  char acTexte[160];
  ETypeTrame eType = reconnaitreTrame(pby, uiNb);
  bool boDuPoele = pby[0] == ADRESSE_POELE;
  size_t uiCorps = uiNb - 2;
  strDescription = nomTrame(eType);
  if (eType == E_TRAME_INCONNUE) { strDescription += boDuPoele ? " (poêle)" : " (télécommande)"; return eType; }
  oEtat.uiDernierRx = uiMaintenant;
  switch (eType) {
    case E_TRAME_AMBIANTE:
      if (!boDuPoele && uiCorps >= 6) {
        affecterSiChange(oEtat, oEtat.byAmbiante, pby[5]); affecterSiChange(oEtat, oEtat.boAmbianteOk, true);
        snprintf(acTexte, sizeof acTexte, " = %u °C (envoyée au poêle)", pby[5]); strDescription += acTexte;
      }
      break;
    case E_TRAME_PARAM_LECTURE: {
      uint8_t byNumero = pby[4];
      snprintf(acTexte, sizeof acTexte, " 0x%02X (%s)", byNumero, nomParametre(byNumero)); strDescription += acTexte;
      if (boDuPoele && uiCorps >= 9) {
        SParametre& oParam = oEtat.aoParametre[byNumero];
        if (!oParam.boValide || oParam.byAttr0 != pby[5] || oParam.byAttr1 != pby[6] || oParam.byAttr2 != pby[7] || oParam.byValeur != pby[8]) oEtat.uiVersion++;
        oParam.boValide = true; oParam.byAttr0 = pby[5]; oParam.byAttr1 = pby[6]; oParam.byAttr2 = pby[7]; oParam.byValeur = pby[8]; oParam.uiHorodatage = uiMaintenant;
        snprintf(acTexte, sizeof acTexte, " -> val=%u [attr %02X %02X %02X]", pby[8], pby[5], pby[6], pby[7]); strDescription += acTexte;
      }
      break; }
    case E_TRAME_PARAM_ECRITURE: {
      uint8_t byNumero = pby[4];
      snprintf(acTexte, sizeof acTexte, " 0x%02X (%s)", byNumero, nomParametre(byNumero)); strDescription += acTexte;
      if (uiCorps >= 6) {
        SParametre& oParam = oEtat.aoParametre[byNumero];
        if (!oParam.boEcritConnu || oParam.byEcrit != pby[5]) oEtat.uiVersion++;
        oParam.boEcritConnu = true; oParam.byEcrit = pby[5];
        if (!boDuPoele) oParam.byValeur = pby[5];   // mode espion : c'est la télécommande qui a écrit
        snprintf(acTexte, sizeof acTexte, " = %u%s", pby[5], boDuPoele ? " (écho poêle)" : ""); strDescription += acTexte;
      }
      break; }
    case E_TRAME_ETAT_COURT:
      if (boDuPoele && uiCorps >= 6) {
        affecterSiChange(oEtat, oEtat.byEtatCourt, pby[5]); affecterSiChange(oEtat, oEtat.byEtatCourt6, uiCorps >= 7 ? pby[6] : (uint8_t)0); affecterSiChange(oEtat, oEtat.boEtatCourtOk, true);
        snprintf(acTexte, sizeof acTexte, " : %u %s", pby[5], nomEtat(pby[5])); strDescription += acTexte;
      }
      break;
    case E_TRAME_ETAT_LONG:
      if (boDuPoele && uiCorps >= 9) {
        affecterSiChange(oEtat, oEtat.byEtat, pby[5]); affecterSiChange(oEtat, oEtat.byEtat6, pby[6]); affecterSiChange(oEtat, oEtat.byEtat7, pby[7]); affecterSiChange(oEtat, oEtat.byAlarme, pby[8]);
        affecterSiChange(oEtat, oEtat.boEtatOk, true); affecterSiChange(oEtat, oEtat.boAlarmeOk, true);
        snprintf(acTexte, sizeof acTexte, " : état %u %s ; alarme %u %s", pby[5], nomEtat(pby[5]), pby[8], nomEtatAlarme(pby[8]).c_str()); strDescription += acTexte;
      }
      break;
    case E_TRAME_AFF_ALARME:
      if (boDuPoele && uiCorps >= 6) {
        affecterSiChange(oEtat, oEtat.byAffAlarme, pby[5]); affecterSiChange(oEtat, oEtat.boAffAlarmeOk, true);
        snprintf(acTexte, sizeof acTexte, " : 0x%02X %s", pby[5], nomAffichageAlarme(pby[5])); strDescription += acTexte;
      }
      break;
    case E_TRAME_AFF_ALARME_SUITE:
      if (boDuPoele && uiCorps >= 6) {
        affecterSiChange(oEtat, oEtat.byAffAlarmeSuite, pby[5]); affecterSiChange(oEtat, oEtat.boAffAlarmeSuiteOk, true);
        snprintf(acTexte, sizeof acTexte, " : 0x%02X", pby[5]); strDescription += acTexte;
      }
      break;
    case E_TRAME_FUMEES:
      if (boDuPoele && uiCorps >= 6) {
        affecterSiChange(oEtat, oEtat.byFumees, pby[5]); affecterSiChange(oEtat, oEtat.byFumees6, uiCorps >= 7 ? pby[6] : (uint8_t)0); affecterSiChange(oEtat, oEtat.boFumeesOk, true);
        snprintf(acTexte, sizeof acTexte, " : %u °C", pby[5]); strDescription += acTexte;
      }
      break;
    case E_TRAME_CARTE:
      if (boDuPoele && uiCorps >= 6) {
        affecterSiChange(oEtat, oEtat.byCarteBrut, pby[5]); affecterSiChange(oEtat, oEtat.boCarteOk, true);
        snprintf(acTexte, sizeof acTexte, " : %.1f °C (brut 0x%02X)", pby[5] / 2.0, pby[5]); strDescription += acTexte;
      }
      break;
    case E_TRAME_FOYER:
      if (boDuPoele && uiCorps >= 12) {
        affecterSiChange(oEtat, oEtat.byFoyer5, pby[5]); affecterSiChange(oEtat, oEtat.byFoyer6, pby[6]);
        affecterSiChange(oEtat, oEtat.byVentilUnite, pby[7]); affecterSiChange(oEtat, oEtat.byVentilCentaine, pby[8]);
        affecterSiChange(oEtat, oEtat.byFoyerUnite, pby[9]); affecterSiChange(oEtat, oEtat.byFoyerCentaine, pby[10]);
        affecterSiChange(oEtat, oEtat.byFoyerEtat, pby[11]); affecterSiChange(oEtat, oEtat.boFoyerOk, true);
        snprintf(acTexte, sizeof acTexte, " : ventil %u/%u -> %u ; foyer %u/%u -> %u °C ; état %u %s", pby[7], pby[8], (unsigned)motUniteCentaine(pby[7], pby[8]),
                 pby[9], pby[10], (unsigned)motUniteCentaine(pby[9], pby[10]), pby[11], nomEtat(pby[11]));
        strDescription += acTexte;
      }
      break;
    case E_TRAME_VIS_DUREE:
      if (boDuPoele && uiCorps >= 6) {
        affecterSiChange(oEtat, oEtat.byVisDuree, pby[5]); affecterSiChange(oEtat, oEtat.boVisDureeOk, true);
        snprintf(acTexte, sizeof acTexte, " : %u s", pby[5]); strDescription += acTexte;
      }
      break;
    case E_TRAME_VIS_RESTE:
      if (boDuPoele && uiCorps >= 7) {
        oEtat.byVisReste5 = pby[5]; oEtat.byVisReste6 = pby[6];
        affecterSiChange(oEtat, oEtat.usVisReste, (uint16_t)((pby[5] << 8) | pby[6])); affecterSiChange(oEtat, oEtat.boVisResteOk, true);
        snprintf(acTexte, sizeof acTexte, " : %u s (octets %02X %02X)", (pby[5] << 8) | pby[6], pby[5], pby[6]); strDescription += acTexte;
      }
      break;
    case E_TRAME_VIS_CHARGE:
      if (boDuPoele && uiCorps >= 5) {
        affecterSiChange(oEtat, oEtat.byVisCharge, pby[4]); affecterSiChange(oEtat, oEtat.boVisChargeOk, true);
        snprintf(acTexte, sizeof acTexte, " : %s", pby[4] == 0 ? "chargement possible" : "chargement impossible"); strDescription += acTexte;
      }
      break;
    case E_TRAME_INCONNUE22:
      if (boDuPoele && uiCorps >= 5) {
        affecterSiChange(oEtat, oEtat.byInconnu22, pby[4]); affecterSiChange(oEtat, oEtat.boInconnu22Ok, true);
        snprintf(acTexte, sizeof acTexte, " : %02X", pby[4]); strDescription += acTexte;
      }
      break;
    case E_TRAME_DATE_LECTURE: case E_TRAME_DATE_ECRITURE:
      if (uiCorps >= 9 && (boDuPoele || eType == E_TRAME_DATE_ECRITURE)) {
        if (eType == E_TRAME_DATE_LECTURE && boDuPoele) oEtat.uiNbDateLues++;   // lecture de l'horloge reçue : la date mémorisée est fraîche
        affecterSiChange(oEtat, oEtat.byDateMinute, pby[3]); affecterSiChange(oEtat, oEtat.byDateHeure, pby[4]); affecterSiChange(oEtat, oEtat.byDateJourSemaine, pby[5]);
        affecterSiChange(oEtat, oEtat.byDateJour, pby[6]); affecterSiChange(oEtat, oEtat.byDateMois, pby[7]); affecterSiChange(oEtat, oEtat.byDateAn, pby[8]); affecterSiChange(oEtat, oEtat.boDateOk, true);
        snprintf(acTexte, sizeof acTexte, " : %02u:%02u j%u %02u/%02u/20%02u", pby[4], pby[3], pby[5], pby[6], pby[7], pby[8]); strDescription += acTexte;
      }
      break;
    case E_TRAME_CHRONO_LECTURE: case E_TRAME_CHRONO_ECRITURE:
      if (uiCorps >= 3) { snprintf(acTexte, sizeof acTexte, " n°%u", pby[3] + 1); strDescription += acTexte; }   // sur le bus : 0 à 3 = chronos 1 à 4
      if (uiCorps >= 12 && pby[3] <= 3 && (boDuPoele || eType == E_TRAME_CHRONO_ECRITURE)) {
        SChrono& oChrono = oEtat.aoChrono[pby[3] + 1];
        if (!oChrono.boValide || oChrono.byDebut != pby[4] || oChrono.byFin != pby[5] || oChrono.byJours != pby[6] || oChrono.byPuissance != pby[7] ||
            oChrono.byConsigne != pby[8] || oChrono.byInconnu1 != pby[9] || oChrono.byInconnu2 != pby[10] || oChrono.byVentil != pby[11]) oEtat.uiVersion++;
        oChrono.boValide = true; oChrono.byDebut = pby[4]; oChrono.byFin = pby[5]; oChrono.byJours = pby[6]; oChrono.byPuissance = pby[7];
        oChrono.byConsigne = pby[8]; oChrono.byInconnu1 = pby[9]; oChrono.byInconnu2 = pby[10]; oChrono.byVentil = pby[11]; oChrono.uiHorodatage = uiMaintenant;
        snprintf(acTexte, sizeof acTexte, " : %02u:%02u-%02u:%02u jours 0x%02X P%u %u°C ventil %u [%02X %02X]", pby[4] / 6, (pby[4] % 6) * 10, pby[5] / 6, (pby[5] % 6) * 10,
                 pby[6], pby[7], pby[8], pby[11], pby[9], pby[10]);
        strDescription += acTexte;
      }
      break;
    case E_TRAME_ALARME_ENTREE:
      if (uiCorps >= 3) { snprintf(acTexte, sizeof acTexte, " n°%u", pby[3]); strDescription += acTexte; }
      if (boDuPoele && uiCorps >= 10 && pby[3] < 10) {
        SAlarme& oAlarme = oEtat.aoAlarme[pby[3]];
        if (!oAlarme.boValide || oAlarme.byCode != pby[4] || oAlarme.byJour != pby[5] || oAlarme.byMois != pby[6] || oAlarme.byAn != pby[7] || oAlarme.byHeure != pby[8] || oAlarme.byMinute != pby[9]) oEtat.uiVersion++;
        oAlarme.boValide = true; oAlarme.byCode = pby[4]; oAlarme.byJour = pby[5]; oAlarme.byMois = pby[6]; oAlarme.byAn = pby[7]; oAlarme.byHeure = pby[8]; oAlarme.byMinute = pby[9];
        snprintf(acTexte, sizeof acTexte, " : code %u le %02u/%02u/20%02u %02u:%02u", pby[4], pby[5], pby[6], pby[7], pby[8], pby[9]); strDescription += acTexte;
      }
      break;
    case E_TRAME_COMPTEURS:
      if (boDuPoele && uiCorps >= 9) {
        affecterSiChange(oEtat, oEtat.byTotalUnite, pby[3]); affecterSiChange(oEtat, oEtat.byTotalCentaine, pby[4]);
        affecterSiChange(oEtat, oEtat.byPartielUnite, pby[5]); affecterSiChange(oEtat, oEtat.byPartielCentaine, pby[6]);
        affecterSiChange(oEtat, oEtat.byAllumagesUnite, pby[7]); affecterSiChange(oEtat, oEtat.byAllumagesCentaine, pby[8]); affecterSiChange(oEtat, oEtat.boCompteursOk, true);
        snprintf(acTexte, sizeof acTexte, " : partiel %u h, total %u h, %u allumages", (unsigned)oEtat.partielHeures(), (unsigned)oEtat.totalHeures(), (unsigned)oEtat.nbAllumages());
        strDescription += acTexte;
      }
      break;
    case E_TRAME_VERSION_CARTE: case E_TRAME_VERSION_MODELE:
      if (boDuPoele && uiCorps > 3) {
        bool boCarte = eType == E_TRAME_VERSION_CARTE;
        char* pcDestination = boCarte ? oEtat.acVersionCarte : oEtat.acVersionModele;
        size_t uiCapacite = boCarte ? sizeof oEtat.acVersionCarte : sizeof oEtat.acVersionModele;
        size_t uiLongueur = uiCorps - 3; if (uiLongueur > uiCapacite - 1) uiLongueur = uiCapacite - 1;
        char acTexteVersion[32]; memcpy(acTexteVersion, pby + 3, uiLongueur); acTexteVersion[uiLongueur] = 0;
        while (uiLongueur && acTexteVersion[uiLongueur - 1] == ' ') acTexteVersion[--uiLongueur] = 0;   // enlève les espaces de fin
        if (strcmp(pcDestination, acTexteVersion) != 0) { strcpy(pcDestination, acTexteVersion); oEtat.uiVersion++; }
        (boCarte ? oEtat.boVersionCarteOk : oEtat.boVersionModeleOk) = true;
        strDescription += " : "; strDescription += acTexteVersion;
      }
      break;
    default: break;   // suite ventilation, synthèses, marche/arrêt : rien à mémoriser
  }
  return eType;
}

// ---- Réassemblage des trames à partir des octets reçus un par un ----
// Règles : l'octet 1 vaut 0x00, 0x51 ou 0xCC (n'importe quoi si boAcceptePeuImporteAdr2), la fin d'une trame = CRC nul (méthode de PGDebug).
// Piège : quand l'octet bas du CRC vaut 0x00 (1 trame sur 256), la trame privée de ce dernier octet a déjà un CRC nul.
// On garde donc la trame candidate « en attente » : un 0x00 qui suit la prolonge, tout autre octet ou un court silence la valide.
class CAssembleur {
 public:
  bool m_boAdr2Quelconque = false;     // espion : accepte n'importe quel 2e octet
  uint32_t m_uiSilenceValidation = 8;  // ms de silence qui valident une trame candidate (environ 4 octets à 4800 bauds)

  // Donne un octet reçu. Renvoie true si une trame complète est disponible (voir trame()).
  bool ajouterOctet(uint8_t byOctet, uint32_t uiMaintenant) {
    if (m_boEnAttente) {
      if (byOctet == 0x00 && m_byNb < sizeof m_aby) { m_aby[m_byNb++] = byOctet; m_uiDernier = uiMaintenant; return false; }   // prolonge la trame (CRC bas = 0x00)
      sortirTrameEnAttente();
      m_uiPremier = uiMaintenant; m_uiDernier = uiMaintenant; m_aby[m_byNb++] = byOctet; chercherTrame();
      return true;
    }
    if (m_byNb == 0) m_uiPremier = uiMaintenant;
    m_uiDernier = uiMaintenant;
    if (m_byNb >= sizeof m_aby) rejeterPremierOctet();
    m_aby[m_byNb++] = byOctet;
    chercherTrame();
    return false;
  }
  const uint8_t* trame() const { return m_abyTrameSortie; }
  size_t tailleTrame() const { return m_uiTailleSortie; }
  uint32_t dateTrame() const { return m_uiDateSortie; }

  // À appeler régulièrement. Renvoie true si une trame est disponible (rappeler jusqu'à obtenir false).
  // Après un silence de uiSilence ms, l'octet de tête est abandonné et le reste est rescanné : cela retrouve
  // une vraie trame collée derrière du bruit.
  bool traiterSilence(uint32_t uiMaintenant, uint32_t uiSilence) {
    if (m_boEnAttente) { if (uiMaintenant - m_uiDernier >= m_uiSilenceValidation) { sortirTrameEnAttente(); return true; } return false; }
    while (m_byNb && uiMaintenant - m_uiDernier >= uiSilence) { rejeterPremierOctet(); if (m_boEnAttente) { sortirTrameEnAttente(); return true; } }
    return false;
  }
  // Récupère les octets rejetés (bruit radio, collisions). Renvoie false s'il n'y en a pas.
  // Un début d'en-tête radio « CB LL » / « BC LL » en queue n'est pas rendu tant que la trame qui le suit n'est pas jugée : il n'est pas du bruit si LL = taille de la trame.
  bool recupererOctetsRejetes(uint8_t* pbyDestination, size_t& rNb, uint32_t& rDate, uint32_t uiMaintenant) {
    uint8_t byRetenus = enteteEnQueue();
    if (byRetenus && !(m_byNb > 0 || m_boEnAttente || uiMaintenant - m_uiDernier < m_uiSilenceValidation)) byRetenus = 0;   // rien ne suit : c'était bien du bruit
    if (m_byNbRejetes <= byRetenus) return false;
    const uint8_t byRendus = m_byNbRejetes - byRetenus;
    memcpy(pbyDestination, m_abyRejetes, byRendus); rNb = byRendus; rDate = m_uiDateRejetes;
    memmove(m_abyRejetes, m_abyRejetes + byRendus, byRetenus); m_byNbRejetes = byRetenus; return true;
  }
  // La dernière trame avait un en-tête « CB LL » dont LL ne valait pas sa taille : renvoie LL (une seule fois).
  // La dernière trame sortie était précédée d'un en-tête « CB LL » dont LL valait sa taille (preuve que ce n'est pas du bruit).
  bool enteteValide() const { return m_boEnteteValide; }
  bool prendreEnteteIncoherent(uint8_t& rAnnonce) { if (!m_byEnteteIncoherent) return false; rAnnonce = m_byEnteteIncoherent; m_byEnteteIncoherent = 0; return true; }
  uint8_t nbOctetsRejetesEnAttente() const { return m_byNbRejetes; }

 private:
  uint8_t m_aby[TAILLE_MAX_TRAME]; uint8_t m_byNb = 0; uint32_t m_uiPremier = 0, m_uiDernier = 0; bool m_boEnAttente = false;
  uint8_t m_abyRejetes[TAILLE_MAX_TRAME]; uint8_t m_byNbRejetes = 0; uint32_t m_uiDateRejetes = 0;
  uint8_t m_abyTrameSortie[TAILLE_MAX_TRAME]; size_t m_uiTailleSortie = 0; uint32_t m_uiDateSortie = 0; uint8_t m_byEnteteIncoherent = 0; bool m_boEnteteValide = false;

  // Nombre d'octets en queue des octets rejetés qui ressemblent à un en-tête radio : « CB LL » (2), ou « CB » seul (1), sinon 0.
  uint8_t enteteEnQueue() const {
    if (m_byNbRejetes >= 2 && (m_abyRejetes[m_byNbRejetes - 2] == 0xBC || m_abyRejetes[m_byNbRejetes - 2] == 0xCB) && m_abyRejetes[m_byNbRejetes - 1] >= 5 && m_abyRejetes[m_byNbRejetes - 1] <= LONGUEUR_MAX_PLAUSIBLE) return 2;
    if (m_byNbRejetes >= 1 && (m_abyRejetes[m_byNbRejetes - 1] == 0xBC || m_abyRejetes[m_byNbRejetes - 1] == 0xCB)) return 1;
    return 0;
  }
  // Trame jugée : l'en-tête « CB LL » qui la précède est retiré du bruit si LL = taille de la trame, sinon il reste du bruit et l'écart est signalé.
  void validerEntete() {
    m_boEnteteValide = false;
    if (enteteEnQueue() != 2) return;
    if (m_abyRejetes[m_byNbRejetes - 1] == m_byNb) { m_byNbRejetes -= 2; m_boEnteteValide = true; } else m_byEnteteIncoherent = m_abyRejetes[m_byNbRejetes - 1];
  }
  void sortirTrameEnAttente() { validerEntete(); memcpy(m_abyTrameSortie, m_aby, m_byNb); m_uiTailleSortie = m_byNb; m_uiDateSortie = m_uiPremier; m_byNb = 0; m_boEnAttente = false; }
  // Retire le premier octet du tampon (il rejoint le bruit) puis rescanne ce qui reste.
  void rejeterPremierOctet() { retirerPremierOctet(); chercherTrame(); }
  void retirerPremierOctet() {
    if (!m_byNbRejetes) m_uiDateRejetes = m_uiPremier;
    if (m_byNbRejetes < sizeof m_abyRejetes) m_abyRejetes[m_byNbRejetes++] = m_aby[0];
    memmove(m_aby, m_aby + 1, m_byNb - 1); m_byNb--; m_uiPremier += 2;
  }
  // Cherche un début de trame plausible en tête de tampon et détecte une fin (CRC nul).
  void chercherTrame() {
    for (;;) {
      if (m_byNb == 0) return;
      if (m_aby[0] != ADRESSE_TELECOMMANDE && m_aby[0] != ADRESSE_POELE) { retirerPremierOctet(); continue; }
      if (m_byNb > LONGUEUR_MAX_PLAUSIBLE) { retirerPremierOctet(); continue; }
      if (m_byNb >= 2 && !m_boAdr2Quelconque && m_aby[1] != 0x00 && m_aby[1] != 0x51 && m_aby[1] != 0xCC) { retirerPremierOctet(); continue; }
      if (m_byNb >= 5 && calculerCrc16(m_aby, m_byNb) == 0) m_boEnAttente = true;
      return;
    }
  }
};

}  // namespace rv

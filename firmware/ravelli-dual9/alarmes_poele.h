// =============================================================================================
//  Alarmes du poêle : SOURCE UNIQUE des libellés, causes et solutions.
//  Source : notice Ravelli Dual 9, révision du 04/03/2021 (codes affichés par la télécommande).
//  Pour chaque code : libellé, cause, solution. Un code absent de la table s'affiche « Alarme code N (inconnue) »,
//  avec cause et solution vides : rien n'est inventé.
//  Les codes marqués « hors notice » étaient déjà connus du firmware avant la table (alarmes hydro et « aucun flux ») : gardés tels quels,
//  sans cause ni solution, car la notice du Dual 9 n'en parle pas.
//  Aucune dépendance à Arduino : ce fichier se teste tel quel sur un PC.
// =============================================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string>

namespace rv {

struct SAlarmeNotice { uint8_t byCode; const char* pcLibelle; const char* pcCause; const char* pcSolution; bool boNotice; };

static const SAlarmeNotice ALARMES[] = {
  {  1, "Coupure de courant",                 "Absence de tension en phase de travail",                                                                  "Appuyer sur arrêt puis rallumer ; si ça persiste, SAV", true },
  {  2, "Sonde K en défaut",                  "Sonde K défectueuse ou déconnectée de la carte",                                                          "SAV", true },
  {  3, "Surchauffe des fumées",              "Combustion non optimale (encrassement, obstruction)",                                                     "Éteindre, nettoyer le brasero et le faisceau tubulaire, régler Pellet/Air ; sinon SAV", true },
  {  4, "Extracteur de fumées en défaut",     "Encodeur de l'extracteur défaillant ou mal connecté, extracteur non alimenté ou bloqué",                  "SAV", true },
  {  5, "Échec d'allumage",                   "Réservoir vide, calibrage ou aspiration incorrect au démarrage, allumeur défectueux ou mal placé",        "Vérifier et remplir le réservoir ; sinon SAV", true },
  {  6, "Plus de pellets",                    "Réservoir vide, moto-réducteur qui ne charge pas (objet bloquant), pellets insuffisants",                 "Remplir, vérifier l'absence d'objets, régler SET AIR/PELLETS ; sinon SAV", true },
  {  7, "Thermique de sécurité à réarmer",    "Thermostat à réarmement manuel déclenché",                                                                "Réarmer par le bouton à l'arrière du poêle ; vérifier l'encrassement", true },
  {  8, "Dépression (conduit bouché)",        "Conduit de fumée bloqué ou vacuomètre défectueux",                                                        "Vérifier que le conduit est libre et propre ; contrôler la tension secteur", true },
  {  9, "débitmètre (hydro)",                 "", "", false },
  { 10, "eau chaude (hydro)",                 "", "", false },
  { 12, "Système d'évacuation des fumées",    "Perte de performance de l'évacuation (ventilateur obstrué, chute de tension)",                            "Contrôler la tension secteur", true },
  { 14, "Phase vis sans fin",                 "Câble d'alimentation du moto-réducteur non connecté",                                                     "Contrôler la tension secteur ; SAV", true },
  { 15, "Triac vis sans fin",                 "Composant de commande de la vis défectueux ou tensions instables",                                        "Vérifier le conduit et la tension secteur ; SAV", true },
  { 16, "pression (hydro)",                   "", "", false },
  { 17, "aucun flux",                         "", "", false },
  { 19, "Nettoyeur en défaut",                "Le nettoyeur n'a pas terminé son mouvement",                                                              "Réarmer, attendre le mode SHUTDOWN, couper et rallumer l'alimentation ; sinon SAV", true },
  { 25, "Alarme vis sans fin",                "Anomalie du moto-réducteur de vis",                                                                       "SAV", true },
};
static const size_t NB_ALARMES = sizeof ALARMES / sizeof ALARMES[0];

// Avertissements de la notice : ce ne sont pas des alarmes (pas de code).
struct SAvertissement { const char* pcLibelle; const char* pcCause; };
static const SAvertissement AVERTISSEMENTS[] = {
  { "Demande d'entretien",           "Seuil d'heures de fonctionnement atteint" },
  { "Nettoyage automatique actif",   "" },
};
static const size_t NB_AVERTISSEMENTS = sizeof AVERTISSEMENTS / sizeof AVERTISSEMENTS[0];

// Ligne de la table pour un code, ou nullptr si le code n'y figure pas.
inline const SAlarmeNotice* chercherAlarme(uint8_t byCode) {
  for (size_t uiIndice = 0; uiIndice < NB_ALARMES; uiIndice++) if (ALARMES[uiIndice].byCode == byCode) return &ALARMES[uiIndice];
  return nullptr;
}

// Libellé d'un code d'alarme ; code absent de la table : « Alarme code N (inconnue) ».
inline std::string libelleAlarme(uint8_t byCode) {
  const SAlarmeNotice* pAlarme = chercherAlarme(byCode);
  if (pAlarme) return pAlarme->pcLibelle;
  char acTexte[40]; snprintf(acTexte, sizeof acTexte, "Alarme code %u (inconnue)", byCode); return acTexte;
}
inline std::string causeAlarme(uint8_t byCode)    { const SAlarmeNotice* pAlarme = chercherAlarme(byCode); return pAlarme ? pAlarme->pcCause : ""; }
inline std::string solutionAlarme(uint8_t byCode) { const SAlarmeNotice* pAlarme = chercherAlarme(byCode); return pAlarme ? pAlarme->pcSolution : ""; }

}  // namespace rv

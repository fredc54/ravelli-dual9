// =============================================================================================
//  Profils de poêle : SOURCE UNIQUE de ce qui est permis d'ENVOYER selon le modèle, et des entités Home Assistant propres à un modèle.
//  Ce qui est reçu est toujours décodé et affiché, quel que soit le profil : un profil ne filtre que les envois.
//  Pour ajouter un modèle : ajouter une entrée dans PROFILS (même ordre de colonnes que EFonction).
//  Validité : OUI = envoyé ; A_VOIR = pas encore éprouvé sur ce modèle, donc pas envoyé ; NON = sans effet sur ce modèle, pas envoyé.
//  Aucune dépendance à Arduino : ce fichier se teste tel quel sur un PC.
// =============================================================================================
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace rv {

enum EValidite : uint8_t { V_NON, V_A_VOIR, V_OUI };

// Requêtes de lecture périodiques qui ne font pas partie du fonctionnement de base, puis entités Home Assistant propres à certains modèles.
// F_ENTITES_FUMEES_VENTIL : OUI = entités « température fumées » et « ventilation » (poêle canalisable) créées dans Home Assistant ; NON = masquées.
enum EFonction : uint8_t { F_LECTURE_FUMEES, F_LECTURE_SYNTHESE1, F_LECTURE_SYNTHESE2, F_LECTURE_ALARME_SUITE, F_ENTITES_FUMEES_VENTIL, F_NB_FONCTIONS };

struct SProfil { const char* pcNom; EValidite aeFonction[F_NB_FONCTIONS]; };

//                                    fumées       synthèse 1 (13)  synthèse 2 (10 17 01)  suite alarme (10 0A 01)  entités fumées/ventilation HA
static const SProfil PROFILS[] = {
  { "Dual 9",  { V_NON,      V_A_VOIR,        V_A_VOIR,              V_A_VOIR,                V_NON } },   // profil d'origine : le Dual 9 ne répond jamais à 10 1E 02 (0 réponse sur 456)
  { "Complet", { V_OUI,      V_OUI,           V_OUI,                 V_OUI,                   V_OUI } },   // tout débloqué, même ce qui n'est pas vérifié sur le Dual 9
};
static const uint8_t NB_PROFILS = sizeof PROFILS / sizeof PROFILS[0];

// Profil par défaut (indice 0 = Dual 9) ; un indice hors tableau (mémoire corrompue) y ramène.
inline uint8_t profilValide(uint8_t byProfil) { return byProfil < NB_PROFILS ? byProfil : 0; }
inline bool fonctionAutorisee(uint8_t byProfil, EFonction eFonction) { return PROFILS[profilValide(byProfil)].aeFonction[eFonction] == V_OUI; }

}  // namespace rv

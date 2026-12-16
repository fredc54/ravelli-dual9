// =============================================================================================
//  Constantes du projet : nom, version, valeurs par défaut.
//  Toutes les constantes sont des #define en MAJUSCULES (aucune variable globale dans le projet).
// =============================================================================================
#pragma once

// ---- Identité et version ----
// Versionnement : « alpha v0.01 » tant que le projet n'est pas validé à 100 % ; il deviendra « v1.0 » quand tout fonctionnera.
// À modifier à chaque livraison.
#define PROJET_NOM          "Ravelli Dual 9"
#define PROJET_VERSION      "beta v0.66"
#define PROJET_COMPILATION  __DATE__ " " __TIME__

// ---- Home Assistant / MQTT ----
#define MQTT_BASE           "ravelli/dual9"       // racine de tous les topics du module
#define MQTT_IDENTIFIANT    "ravelli_dual9"       // identifiant de l'appareil dans Home Assistant

// ---- Liaison avec le poêle (valeurs par défaut) ----
// L'ESP32 pilote directement le module radio avec TROIS broches : RX, TX et la broche de direction.
#define BROCHE_RX_DEFAUT          17   // broche 10 du module radio (sortie données)
#define BROCHE_TX_DEFAUT          16   // broche 9 du module radio (entrée données)
#define BROCHE_DIRECTION_DEFAUT   4      // broche 12 du module radio (TX/RX)
#define NIVEAU_DIRECTION_DEFAUT   1      // niveau de la broche de direction pendant l'émission (HAUT)
#define BAUDS_DEFAUT              4800
#define BROCHE_BOUTON_BOOT        0      // appui long : 5 s = point d'accès, 15 s = réinitialisation

// ---- Séquence d'émission en liaison directe (valeurs retenues) ----
#define DELAI_AVANT_DIRECTION_US    3300   // attente avant de passer la broche de direction en émission
#define DELAI_APRES_DIRECTION_US    200
#define DELAI_AVANT_PREAMBULE_US    400
#define DELAI_AVANT_PREAMBULE_MS    40
#define DELAI_APRES_PREAMBULE_US    3300
#define DELAI_FIN_EMISSION_US       600    // attente après la fin de trame avant de repasser en réception

// ---- Réseau ----
#define NOM_HOTE_DEFAUT             "ravelli-dual9"
#define DUREE_APPUI_AP_MS           5000
#define DUREE_APPUI_USINE_MS        15000
#define DELAI_PERTE_RESEAU_AP_MS    120000   // réseau perdu depuis plus de 2 min : le point d'accès de secours démarre
#define DELAI_ARRET_AP_MS           180000   // point d'accès éteint 3 min après le retour du réseau (sauf appui bouton)
#define FUSEAU_HORAIRE              "CET-1CEST,M3.5.0,M10.5.0/3"

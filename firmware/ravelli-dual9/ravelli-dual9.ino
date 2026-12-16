// =============================================================================================
//  Ravelli Dual 9 — module ESP32 qui joue le rôle de la télécommande « Touch » du poêle.
//  Passerelle vers Home Assistant (MQTT) avec page web de debug et de configuration.
//  Version : voir config_projet.h (PROJET_VERSION).
//
//  Ce fichier ne contient que setup() et loop(), imposés par Arduino. Toute la logique est dans
//  application.h (classe CApplication) et les fichiers .h voisins.
// =============================================================================================
#include "application.h"

// Seule variable globale du projet, et elle est justifiée : Arduino appelle setup() et loop() comme
// des fonctions libres sans paramètre, il faut donc un objet accessible aux deux. Préfixe g_ = global.
static CApplication g_oApplication;

void setup() { g_oApplication.demarrer(); }
void loop()  { g_oApplication.boucler(); }

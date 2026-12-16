// =============================================================================================
//  Identifiants par défaut — MODÈLE.
//  Copier ce fichier en « identifiants.h » (même dossier) et remplir les valeurs.
//  « identifiants.h » est ignoré par git : il ne doit jamais être publié (mots de passe en clair).
//  Ces valeurs servent quand la mémoire du module est vide (premier démarrage, mémoire effacée, réinitialisation).
//  Une valeur enregistrée depuis la page /config reste prioritaire. Tout peut aussi rester vide et se saisir depuis la page /config.
// =============================================================================================
#pragma once
#define DEFAUT_WIFI_SSID        ""
#define DEFAUT_WIFI_MOTDEPASSE  ""
#define DEFAUT_MQTT_HOTE        "homeassistant.local"   // nom mDNS ou adresse IP du serveur MQTT (Mosquitto de Home Assistant)
#define DEFAUT_MQTT_UTILISATEUR ""
#define DEFAUT_MQTT_MOTDEPASSE  ""
// IP fixe : inutile si le serveur DHCP réserve une adresse pour la MAC du module (méthode conseillée). Vide = DHCP.
#define DEFAUT_IP_FIXE          ""
#define DEFAUT_IP_PASSERELLE    ""
#define DEFAUT_IP_MASQUE        "255.255.255.0"
#define DEFAUT_IP_DNS           ""               // vide = la passerelle

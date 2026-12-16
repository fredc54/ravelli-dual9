// =============================================================================================
//  Configuration réseau et matériel, enregistrée dans la mémoire du module (comme un TeleInfoKit).
//  Se règle depuis le point d'accès « Ravelli-Dual9-XXXX » ou la page /config : aucun mot de passe dans le code.
// =============================================================================================
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <string>
#include <functional>
#include "config_projet.h"
#include "identifiants.h"

struct SConfigReseau {
  std::string strSsid, strMotDePasseWifi, strNomHote = NOM_HOTE_DEFAUT;
  std::string strMqttHote, strMqttUtilisateur, strMqttMotDePasse;
  std::string strWebUtilisateur, strWebMotDePasse;
  std::string strIpFixe, strPasserelle, strMasque = "255.255.255.0", strDns;   // IP fixe : vide = DHCP
  uint16_t usMqttPort = 1883;
  bool boNiveauxInverses = true;       // niveaux UART inversés : valeur fixe
  uint8_t byModeEmission = 1;          // 0 = « UU » + trame d'un seul bloc ; 1 = silence de 3,3 ms après « UU » ; 2 = « UU » posé dans la file puis trame après 3,3 ms sans attendre la fin d'envoi. Le test de liaison mesure les trois et garde la meilleure
  uint8_t byBrocheRx = BROCHE_RX_DEFAUT, byBrocheTx = BROCHE_TX_DEFAUT, byBrocheDirection = BROCHE_DIRECTION_DEFAUT, byNiveauDirection = NIVEAU_DIRECTION_DEFAUT;   // 255 = pas de broche
};

// Lit la configuration dans la mémoire du module.
static void chargerConfigReseau(SConfigReseau& oConfig, Preferences& oMemoire) {
  oMemoire.begin("net", false);
  oConfig.strSsid = oMemoire.getString("ssid", "").c_str(); oConfig.strMotDePasseWifi = oMemoire.getString("wp", "").c_str();
  oConfig.strNomHote = oMemoire.getString("host", NOM_HOTE_DEFAUT).c_str(); if (oConfig.strNomHote.empty()) oConfig.strNomHote = NOM_HOTE_DEFAUT;
  oConfig.strMqttHote = oMemoire.getString("mh", "").c_str(); oConfig.usMqttPort = (uint16_t)oMemoire.getUInt("mp", 1883);
  oConfig.strMqttUtilisateur = oMemoire.getString("mu", "").c_str(); oConfig.strMqttMotDePasse = oMemoire.getString("mpw", "").c_str();
  oConfig.strWebUtilisateur = oMemoire.getString("wu", "").c_str(); oConfig.strWebMotDePasse = oMemoire.getString("ww", "").c_str();
    oConfig.byBrocheRx = oMemoire.getUChar("rx", BROCHE_RX_DEFAUT); oConfig.byBrocheTx = oMemoire.getUChar("tx", BROCHE_TX_DEFAUT);
  oConfig.byBrocheDirection = oMemoire.getUChar("dir", BROCHE_DIRECTION_DEFAUT); oConfig.byModeEmission = oMemoire.getUChar("txm", 1);
  oConfig.strIpFixe = oMemoire.getString("ip", DEFAUT_IP_FIXE).c_str(); oConfig.strPasserelle = oMemoire.getString("gw", DEFAUT_IP_PASSERELLE).c_str();
  oConfig.strMasque = oMemoire.getString("mask", DEFAUT_IP_MASQUE).c_str(); oConfig.strDns = oMemoire.getString("dns", DEFAUT_IP_DNS).c_str();
  // Mémoire vide : on prend les identifiants par défaut de identifiants.h (plus rien à retaper).
  if (oConfig.strSsid.empty()) { oConfig.strSsid = DEFAUT_WIFI_SSID; oConfig.strMotDePasseWifi = DEFAUT_WIFI_MOTDEPASSE; }
  if (oConfig.strMqttHote.empty()) { oConfig.strMqttHote = DEFAUT_MQTT_HOTE; oConfig.strMqttUtilisateur = DEFAUT_MQTT_UTILISATEUR; oConfig.strMqttMotDePasse = DEFAUT_MQTT_MOTDEPASSE; }
}

// Échappe un texte pour le JSON.
static std::string echapperTexteJson(const std::string& strTexte) {
  std::string strSortie;
  for (char chCourant : strTexte) {
    if (chCourant == '"' || chCourant == '\\') { strSortie += '\\'; strSortie += chCourant; }
    else if ((unsigned char)chCourant >= 0x20) strSortie += chCourant;
  }
  return strSortie;
}

// Configuration envoyée à la page web. Jamais de mot de passe dans le JSON : seulement « renseigné ou non ».
static std::string configReseauEnJson(const SConfigReseau& oConfig) {
  auto vraiFaux = [](bool boValeur) { return boValeur ? "true" : "false"; };
  std::string strSortie = "{\"ssid\":\"" + echapperTexteJson(oConfig.strSsid) + "\",\"host\":\"" + echapperTexteJson(oConfig.strNomHote) + "\",\"mh\":\"" + echapperTexteJson(oConfig.strMqttHote) + "\",\"mp\":" + std::to_string(oConfig.usMqttPort);
  strSortie += ",\"ip\":\"" + echapperTexteJson(oConfig.strIpFixe) + "\",\"gw\":\"" + echapperTexteJson(oConfig.strPasserelle) + "\",\"mask\":\"" + echapperTexteJson(oConfig.strMasque) + "\",\"dns\":\"" + echapperTexteJson(oConfig.strDns) + "\",\"mu\":\"" + echapperTexteJson(oConfig.strMqttUtilisateur) + "\",\"wu\":\"" + echapperTexteJson(oConfig.strWebUtilisateur) + "\"";
  strSortie += std::string(",\"hasWp\":") + vraiFaux(!oConfig.strMotDePasseWifi.empty()) + ",\"hasMp\":" + vraiFaux(!oConfig.strMqttMotDePasse.empty()) + ",\"hasWw\":" + vraiFaux(!oConfig.strWebMotDePasse.empty());
  strSortie += std::string(",\"inv\":") + vraiFaux(oConfig.boNiveauxInverses) + ",\"rx\":" + std::to_string(oConfig.byBrocheRx) + ",\"tx\":" + std::to_string(oConfig.byBrocheTx) +
               ",\"dir\":" + std::to_string(oConfig.byBrocheDirection) + ",\"dl\":" + std::to_string(oConfig.byNiveauDirection) + "}";
  return strSortie;
}

// Adresse IPv4 « a.b.c.d » valide ?
static bool adresseIpValide(const std::string& strAdresse) {
  int aiOctet[4]; char chFin = 0; if (sscanf(strAdresse.c_str(), "%d.%d.%d.%d%c", &aiOctet[0], &aiOctet[1], &aiOctet[2], &aiOctet[3], &chFin) != 4) return false;
  for (int iOctet : aiOctet) if (iOctet < 0 || iOctet > 255) return false;
  return true;
}

// Une broche de l'ESP32 est-elle utilisable ? (6 à 11 = mémoire flash ; 34 à 39 = entrées seulement)
static bool brocheValide(int iBroche, bool boEnSortie) {
  if (iBroche < 0 || iBroche > 39 || (iBroche >= 6 && iBroche <= 11)) return false;
  return !(boEnSortie && iBroche >= 34);
}

// Applique les champs reçus du formulaire. Renvoie "" si tout va bien, sinon le message d'erreur (rien n'est alors enregistré).
// Règle des mots de passe : champ vide = on garde l'ancien ; la case « effacer » (wpclr, mpwclr, wwclr) le supprime.
static std::string appliquerConfigReseau(SConfigReseau& oConfig, Preferences& oMemoire, const std::function<std::string(const char*)>& fnArgument) {
  SConfigReseau oNouvelle = oConfig;
  auto presente = [&](const char* pcNom) { return !fnArgument(pcNom).empty(); };
  if (presente("ssid") || fnArgument("ssid_set") == "1") oNouvelle.strSsid = fnArgument("ssid");
  if (presente("wp")) oNouvelle.strMotDePasseWifi = fnArgument("wp");
  if (fnArgument("wpclr") == "1") oNouvelle.strMotDePasseWifi.clear();
  if (presente("host")) {
    oNouvelle.strNomHote = fnArgument("host");
    for (char& rCaractere : oNouvelle.strNomHote) rCaractere = (char)tolower((unsigned char)rCaractere);
    if (oNouvelle.strNomHote.size() > 32) return "nom d'hôte trop long (32 max)";
    for (char chCourant : oNouvelle.strNomHote) if (!((chCourant >= 'a' && chCourant <= 'z') || (chCourant >= '0' && chCourant <= '9') || chCourant == '-')) return "nom d'hôte : lettres, chiffres et tiret seulement";
  }
  if (fnArgument("mh_set") == "1") oNouvelle.strMqttHote = fnArgument("mh");
  if (presente("mp")) { int iPort = atoi(fnArgument("mp").c_str()); if (iPort < 1 || iPort > 65535) return "port MQTT invalide"; oNouvelle.usMqttPort = (uint16_t)iPort; }
  if (fnArgument("mu_set") == "1") oNouvelle.strMqttUtilisateur = fnArgument("mu");
  if (presente("mpw")) oNouvelle.strMqttMotDePasse = fnArgument("mpw");
  if (fnArgument("mpwclr") == "1") oNouvelle.strMqttMotDePasse.clear();
  if (fnArgument("wu_set") == "1") oNouvelle.strWebUtilisateur = fnArgument("wu");
  if (presente("ww")) oNouvelle.strWebMotDePasse = fnArgument("ww");
  if (fnArgument("wwclr") == "1") oNouvelle.strWebMotDePasse.clear();
  if (fnArgument("ip_set") == "1") { oNouvelle.strIpFixe = fnArgument("ip"); oNouvelle.strPasserelle = fnArgument("gw"); oNouvelle.strMasque = fnArgument("mask"); oNouvelle.strDns = fnArgument("dns"); }
  if (presente("rx")) oNouvelle.byBrocheRx = (uint8_t)atoi(fnArgument("rx").c_str());
  if (presente("tx")) oNouvelle.byBrocheTx = (uint8_t)atoi(fnArgument("tx").c_str());
  if (fnArgument("dir_set") == "1") oNouvelle.byBrocheDirection = fnArgument("dir").empty() ? 255 : (uint8_t)atoi(fnArgument("dir").c_str());
  if (oNouvelle.strSsid.size() > 32 || oNouvelle.strMotDePasseWifi.size() > 63) return "Wi-Fi : SSID 32 car. max, mot de passe 63 max";
  if (!oNouvelle.strMotDePasseWifi.empty() && oNouvelle.strMotDePasseWifi.size() < 8) return "mot de passe Wi-Fi : 8 caractères minimum";
  if (!brocheValide(oNouvelle.byBrocheRx, false) || !brocheValide(oNouvelle.byBrocheTx, true)) return "broches RX/TX invalides (0-39, pas 6 à 11, TX pas 34 à 39)";
  if (!oNouvelle.strIpFixe.empty()) {   // IP fixe : adresse, passerelle et masque valides obligatoires
    if (!adresseIpValide(oNouvelle.strIpFixe) || !adresseIpValide(oNouvelle.strPasserelle) || !adresseIpValide(oNouvelle.strMasque) || (!oNouvelle.strDns.empty() && !adresseIpValide(oNouvelle.strDns))) return "IP fixe : adresse, passerelle et masque doivent être de la forme 192.168.1.50";
  }
  if (oNouvelle.byBrocheRx == oNouvelle.byBrocheTx) return "RX et TX doivent être différentes";
  // Les trois broches du module radio sont indispensables.
  if (!brocheValide(oNouvelle.byBrocheDirection, true)) return "la broche de direction est obligatoire (broche 12 du module radio)";
  if (oNouvelle.byBrocheDirection == oNouvelle.byBrocheRx || oNouvelle.byBrocheDirection == oNouvelle.byBrocheTx) return "la broche de direction doit différer de RX et TX";
  oConfig = oNouvelle;
  oMemoire.putString("ssid", oConfig.strSsid.c_str()); oMemoire.putString("wp", oConfig.strMotDePasseWifi.c_str()); oMemoire.putString("host", oConfig.strNomHote.c_str());
  oMemoire.putString("mh", oConfig.strMqttHote.c_str()); oMemoire.putUInt("mp", oConfig.usMqttPort); oMemoire.putString("mu", oConfig.strMqttUtilisateur.c_str()); oMemoire.putString("mpw", oConfig.strMqttMotDePasse.c_str());
  oMemoire.putString("wu", oConfig.strWebUtilisateur.c_str()); oMemoire.putString("ww", oConfig.strWebMotDePasse.c_str());
  oMemoire.putString("ip", oConfig.strIpFixe.c_str()); oMemoire.putString("gw", oConfig.strPasserelle.c_str()); oMemoire.putString("mask", oConfig.strMasque.c_str()); oMemoire.putString("dns", oConfig.strDns.c_str());
  oMemoire.putUChar("rx", oConfig.byBrocheRx); oMemoire.putUChar("tx", oConfig.byBrocheTx); oMemoire.putUChar("dir", oConfig.byBrocheDirection);
  return "";
}

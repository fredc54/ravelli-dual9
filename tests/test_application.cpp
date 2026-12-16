// Vérifie l'application complète sur PC : entités Home Assistant (valeurs, commandes, JSON de découverte),
// configuration réseau (validation, mots de passe jamais renvoyés), pages web et sérialisations.
// Le poêle est simulé ; le matériel Arduino est remplacé par les bouchons de test/stubs.
#include <string>
#include <vector>
#include <map>
#include <deque>
#include <functional>
#include <algorithm>
#include <stdio.h>
#define private public   // uniquement pour ce test : accès aux membres privés de CApplication
#include "../firmware/ravelli-dual9/ravelli-dual9.ino"
#undef private
#include "poele_simule.h"
#include <tuple>
extern unsigned long g_ms; extern std::vector<std::tuple<std::string, std::string, bool>> g_publications; extern bool g_enregistrerPublications, g_mqttConnecte;

static void avancer(CApplication& oApp, CPoeleSimule& oPoele, uint32_t uiDureeMs) {
  for (uint32_t uiMs = 0; uiMs < uiDureeMs; uiMs++) { oPoele.uiHorloge++; g_ms = oPoele.uiHorloge; oApp.m_oMaitre.traiter(); }
}
static void ecrireFichier(const char* pcChemin, const std::string& strTexte) { FILE* pFichier = fopen(pcChemin, "w"); fputs(strTexte.c_str(), pFichier); fclose(pFichier); }

int main() {
  static CPoeleSimule oPoele; static CApplication oApp;
  oApp.m_hMutex = xSemaphoreCreateMutex(); oApp.chargerReglages(); oApp.construireEntites();
  oApp.m_oMaitre.m_oConfig.boRelectures = true; oApp.m_oMaitre.demarrer(&oPoele); oApp.m_oMaitre.definirAmbiante(20.4f);
  avancer(oApp, oPoele, 700000);
  int iVides = 0, iAvecValeur = 0; std::string strDecouvertes;
  for (auto& rEntite : oApp.m_voEntites) {
    strDecouvertes += rEntite.strIdentifiant + "\t" + oApp.chargeDecouverte(rEntite) + "\n";
    if (rEntite.fnValeur) { if (rEntite.fnValeur().empty() && rEntite.strIdentifiant != "room_temp_seen" && rEntite.strIdentifiant != "exhaust_temp") { iVides++; printf("valeur vide : %s\n", rEntite.strIdentifiant.c_str()); } else if (!rEntite.fnValeur().empty()) iAvecValeur++; }   // « room_temp_seen » n'existe que si la télécommande émet sur le même bus
  }
  ecrireFichier("/tmp/disco.jsonl", strDecouvertes);
  printf("%zu entités, %d avec valeur, %d vides\n", oApp.m_voEntites.size(), iAvecValeur, iVides);
  auto trouver = [&](const char* pcId) -> SEntite& { for (auto& rEntite : oApp.m_voEntites) if (rEntite.strIdentifiant == pcId) return rEntite; static SEntite oVide; printf("introuvable %s\n", pcId); return oVide; };
  printf("état=%s fumées=%s foyer=%s chrono1=%s-%s %s\n", trouver("state").fnValeur().c_str(), "(masquées)", trouver("hearth_temp").fnValeur().c_str(), trouver("chrono1_start").fnValeur().c_str(), trouver("chrono1_end").fnValeur().c_str(), trouver("chrono1_days").fnValeur().c_str());
  bool boMasqueEchec = false;
  { CApplication oComplet; oComplet.m_hMutex = xSemaphoreCreateMutex(); oComplet.chargerReglages(); oComplet.m_oMaitre.m_oConfig.byProfil = 1; oComplet.construireEntites();   // profil « Complet » : fumées et ventilation créées
    bool boFumees = false, boVentil = false; for (auto& rEntite : oComplet.m_voEntites) { if (rEntite.strIdentifiant == "exhaust_temp") boFumees = true; if (rEntite.strIdentifiant == "fan_power") boVentil = true; }
    const bool boProfilOk = boFumees && boVentil && oComplet.m_vstrEntitesMasquees.empty() && oComplet.m_voEntites.size() == oApp.m_voEntites.size() + 6 && CApplication::chargeClimat(true).find("fan_modes") != std::string::npos && CApplication::chargeClimat(false).find("fan_modes") == std::string::npos;
    printf("profil Complet : %d\n", boProfilOk); if (!boProfilOk) boMasqueEchec = true; }
  { bool boMasque = oApp.m_vstrEntitesMasquees.size() == 6; for (auto& rEntite : oApp.m_voEntites) if (rEntite.strIdentifiant == "exhaust_temp" || rEntite.strIdentifiant == "fan_power" || rEntite.strIdentifiant.find("_fan") != std::string::npos) boMasque = false;
    const std::string strClimat = CApplication::chargeClimat(); if (strClimat.find("fan_mode") != std::string::npos || strClimat.find("fan_modes") != std::string::npos || oApp.m_voEntites.empty()) boMasque = false;
    bool boSujets = false; for (const auto& rSujet : oApp.m_vstrEntitesMasquees) if (rSujet == "homeassistant/sensor/" MQTT_IDENTIFIANT "/exhaust_temp/config") boSujets = true;
    printf("entités masquées : %d\n", boMasque && boSujets); if (!boMasque || !boSujets) boMasqueEchec = true; }
  { auto dispo = [&](const char* pcId) { return oApp.chargeDecouverte(trouver(pcId)).find("avty_t") != std::string::npos; };
    printf("disponibilité : foyer=%d état=%d consigne=%d heures=%d chrono=%d\n", dispo("hearth_temp"), dispo("state"), dispo("setpoint"), dispo("hours_total"), dispo("chrono1_start"));
    if (!dispo("hearth_temp") || !dispo("state") || !dispo("fan_speed") || !dispo("refresh") || dispo("setpoint") || dispo("hours_total") || dispo("chrono1_start") || dispo("alarm_last")) { printf("ÉCHEC disponibilité\n"); return 1; } }
  trouver("chrono2_start").fnCommande("07:40"); trouver("chrono2_days").fnCommande("67"); trouver("setpoint").fnCommande("22"); trouver("power").fnCommande("ON");
  avancer(oApp, oPoele, 8000);
  bool boOk = oPoele.aabyChrono[1][0] == 46 && oPoele.aabyChrono[1][2] == 0x60 && oPoele.byConsigne == 22 && oPoele.byEtat == 6 && oPoele.aabyChrono[1][5] == 20 && iVides == 0;
  if (boMasqueEchec) boOk = false;
  // --- alarmes : table unique (alarmes_poele.h), capteur d'alarme avec code/cause/solution, table complète publiée
  { auto compter = [](const std::string& strTexte, const std::string& strMotif) { int iNombre = 0; for (size_t uiPos = strTexte.find(strMotif); uiPos != std::string::npos; uiPos = strTexte.find(strMotif, uiPos + 1)) iNombre++; return iNombre; };
    bool boAlarmesOk = true; auto verifier = [&](bool boCondition, const char* pcMessage) { if (!boCondition) { printf("ECHEC alarmes : %s\n", pcMessage); boAlarmesOk = false; } };
    // 1. la notice : 13 codes, chacun avec libellé, cause et solution ; les 4 codes hors notice gardés tels quels, sans cause ni solution
    int iDeLaNotice = 0, iHorsNotice = 0; for (const rv::SAlarmeNotice& rAlarme : rv::ALARMES) { if (rAlarme.boNotice) { iDeLaNotice++; verifier(*rAlarme.pcLibelle && *rAlarme.pcCause && *rAlarme.pcSolution, "libellé, cause ou solution vide"); } else { iHorsNotice++; verifier(!*rAlarme.pcCause && !*rAlarme.pcSolution, "code hors notice avec cause"); } }
    verifier(iDeLaNotice == 13 && iHorsNotice == 4 && rv::NB_ALARMES == 17, "nombre de codes");
    verifier(rv::libelleAlarme(5) == "Échec d'allumage" && rv::libelleAlarme(25) == "Alarme vis sans fin" && rv::libelleAlarme(9) == "débitmètre (hydro)" && rv::libelleAlarme(10) == "eau chaude (hydro)" && rv::libelleAlarme(16) == "pression (hydro)" && rv::libelleAlarme(17) == "aucun flux", "libellés");
    verifier(rv::libelleAlarme(11) == "Alarme code 11 (inconnue)" && rv::causeAlarme(11).empty() && rv::solutionAlarme(11).empty() && rv::libelleAlarme(0) == "Alarme code 0 (inconnue)", "code inconnu");
    verifier(rv::causeAlarme(7).find("réarmement manuel") != std::string::npos && rv::solutionAlarme(7).find("bouton à l'arrière") != std::string::npos, "code 7");
    verifier(rv::NB_AVERTISSEMENTS == 2 && std::string(rv::AVERTISSEMENTS[0].pcLibelle) == "Demande d'entretien", "avertissements");
    // 2. capteur « État alarme » : un code de la table donne libellé + cause + solution ; un état (marche) n'est jamais pris pour un code de la notice
    rv::SEtat& oEtat = oApp.m_oMaitre.m_oEtat; oEtat.boAlarmeOk = true;
    oEtat.byAlarme = 5; verifier(trouver("alarm_state").fnValeur() == "Échec d'allumage" && trouver("alarm_state").fnAttributs().find("\"code\":5") != std::string::npos && trouver("alarm_state").fnAttributs().find("Réservoir vide") != std::string::npos && trouver("alarm_state").fnAttributs().find("Vérifier et remplir le réservoir") != std::string::npos, "alarme 5");
    oEtat.byAlarme = 2; verifier(trouver("alarm_state").fnValeur() == "marche" && trouver("alarm_state").fnAttributs().find("\"cause\":\"\"") != std::string::npos, "état marche");
    oEtat.byAlarme = 11; verifier(trouver("alarm_state").fnValeur() == "Alarme code 11 (inconnue)" && trouver("alarm_state").fnAttributs().find("\"solution\":\"\"") != std::string::npos, "code inconnu 11");
    oEtat.byAlarme = 9; verifier(trouver("alarm_state").fnValeur() == "débitmètre (hydro)" && trouver("alarm_state").fnAttributs().find("\"cause\":\"\"") != std::string::npos, "code 9 hors notice");
    verifier(oApp.chargeDecouverte(trouver("alarm_state")).find("json_attr_t") != std::string::npos, "découverte : json_attr_t de l'état alarme");
    // 3. table complète : tableau JSON des 13 codes de la notice, publié en message retenu sur alarmes_table ; le capteur en tire l'attribut « alarmes »
    const std::string strTable = CApplication::jsonTableAlarmes();
    verifier(CApplication::nombreAlarmesNotice() == 13 && trouver("alarm_table").fnValeur() == "13", "capteur table : 13 alarmes");
    const std::string strDecouverteTable = oApp.chargeDecouverte(trouver("alarm_table"));
    verifier(strDecouverteTable.find("\"json_attributes_topic\":\"ravelli/dual9/alarmes_table\"") != std::string::npos && strDecouverteTable.find("\"json_attributes_template\":\"{{ {'alarmes': value_json} | tojson }}\"") != std::string::npos && strDecouverteTable.find("\"ent_cat\":\"diagnostic\"") != std::string::npos && strDecouverteTable.find("\"name\":\"Table des alarmes\"") != std::string::npos && strDecouverteTable.find("alarm_table/attr") == std::string::npos && strDecouverteTable.find("avty_t") == std::string::npos, "découverte du capteur table");
    verifier(strTable.size() + 40 < 6144, "table trop grande pour le tampon MQTT"); printf("table des alarmes : %zu octets\n", strTable.size()); ecrireFichier("/tmp/table_alarmes.json", strTable);
    verifier(strTable.front() == '[' && strTable.back() == ']' && compter(strTable, "{\"code\":") == 13 && compter(strTable, "\"libelle\":") == 13 && compter(strTable, "\"cause\":") == 13 && compter(strTable, "\"solution\":") == 13 && compter(strTable, "{") == compter(strTable, "}") && compter(strTable, "[") == 1 && compter(strTable, "]") == 1, "JSON de la table");
    verifier(strTable.find("{\"code\":1,\"libelle\":\"Coupure de courant\"") == 1 && strTable.find("\"code\":25,\"libelle\":\"Alarme vis sans fin\"") != std::string::npos && strTable.find("\"code\":9,") == std::string::npos && strTable.find("\"code\":10,") == std::string::npos && strTable.find("\"code\":16,") == std::string::npos && strTable.find("\"code\":17,") == std::string::npos && strTable.find("Sonde K en défaut") != std::string::npos, "contenu de la table");
    { const int aiCodes[] = {1, 2, 3, 4, 5, 6, 7, 8, 12, 14, 15, 19, 25}; size_t uiPosition = 0; bool boOrdre = true; for (int iCode : aiCodes) { size_t uiTrouve = strTable.find("{\"code\":" + std::to_string(iCode) + ","); if (uiTrouve == std::string::npos || uiTrouve < uiPosition) boOrdre = false; else uiPosition = uiTrouve; } verifier(boOrdre, "codes 1 à 8, 12, 14, 15, 19, 25 dans l'ordre"); }
    // publication : au démarrage et à chaque reconnexion MQTT, message retenu sur ravelli/dual9/alarmes_table (et ancien sujet d'attributs de la v0.65 effacé)
    for (int iConnexion = 0; iConnexion < 2; iConnexion++) {
      g_publications.clear(); g_enregistrerPublications = true; g_mqttConnecte = false; g_ms += 20000; oApp.m_oReseau.strMqttHote = "192.168.1.10"; oApp.connecterMqttSiBesoin(); g_enregistrerPublications = false;
      int iTable = 0; bool boRetenu = false, boIdentique = false, boAncienEfface = false;
      for (auto& rPublication : g_publications) { if (std::get<0>(rPublication) == "ravelli/dual9/alarmes_table") { iTable++; boRetenu = std::get<2>(rPublication); boIdentique = std::get<1>(rPublication) == strTable; } if (std::get<0>(rPublication) == "ravelli/dual9/alarm_table/attr" && std::get<1>(rPublication).empty()) boAncienEfface = true; }
      verifier(iTable == 1 && boRetenu && boIdentique && boAncienEfface, "publication de la table à la connexion MQTT");
    }
    // 4. historique : libellé de chaque code, et code/libellé/cause/solution de la plus récente
    oEtat.aoAlarme[0].boValide = true; oEtat.aoAlarme[0].byCode = 5; oEtat.aoAlarme[0].byJour = 4; oEtat.aoAlarme[0].byMois = 12; oEtat.aoAlarme[0].byAn = 26; oEtat.aoAlarme[0].byHeure = 9; oEtat.aoAlarme[0].byMinute = 30;
    oEtat.aoAlarme[1].boValide = true; oEtat.aoAlarme[1].byCode = 11; oEtat.aoAlarme[1].byJour = 3; oEtat.aoAlarme[1].byMois = 12; oEtat.aoAlarme[1].byAn = 26; oEtat.aoAlarme[1].byHeure = 8; oEtat.aoAlarme[1].byMinute = 1;
    verifier(trouver("alarm_last").fnValeur() == "Échec d'allumage (code 5) – 04/12/2026 09:30", "dernière alarme"); const std::string strHisto = trouver("alarm_last").fnAttributs();
    verifier(strHisto.find("\"libelle\":\"Alarme code 11 (inconnue)\"") != std::string::npos && strHisto.find("Réservoir vide") != std::string::npos && strHisto.find("\"date\":\"2026-12-04 09:30\"") != std::string::npos, "historique");
    oEtat.aoAlarme[0] = rv::SAlarme(); oEtat.aoAlarme[1] = rv::SAlarme();
    // 5. plus aucune trace du libellé d'origine
    for (int iEtat = 0; iEtat < 256; iEtat++) verifier(std::string(rv::nomEtat((uint8_t)iEtat)).find("VB") == std::string::npos && rv::nomEtatAlarme((uint8_t)iEtat).find("VB") == std::string::npos, "mention VB.NET");
    printf("alarmes : %d\n", boAlarmesOk); if (!boAlarmesOk) boOk = false; }
  printf("poêle simulé : chrono2 début=%u jours=0x%02X consigne=%u état=%u (octets inconnus conservés : %u)\n", oPoele.aabyChrono[1][0], oPoele.aabyChrono[1][2], oPoele.byConsigne, oPoele.byEtat, oPoele.aabyChrono[1][5]);
  // sérialisations pour la page de debug
  ecrireFichier("/tmp/state.json", rv::etatEnJson(oApp.m_oMaitre.m_oEtat)); ecrireFichier("/tmp/log.json", rv::journalEnJson(oApp.m_oMaitre.m_oJournal, 0, 80));
  ecrireFichier("/tmp/stats.json", oApp.statistiquesWeb()); ecrireFichier("/tmp/cfg.json", oApp.reglagesEnJson()); ecrireFichier("/tmp/climate.json", CApplication::chargeClimat());
  { const std::string strCfg = oApp.reglagesEnJson(); if (strCfg.find("\"txm\":\"1\"") == std::string::npos) { printf("ECHEC : txm absent des réglages\n"); boOk = false; } }
  // --- configuration réseau
  { std::map<std::string, std::string> mapChamps = {{"ssid", "Maison"}, {"ssid_set", "1"}, {"wp", "secretwifi"}, {"host", "Poele-Salon"}, {"mh", "192.168.1.10"}, {"mh_set", "1"}, {"mp", "1883"}, {"mu", "mqtt"}, {"mu_set", "1"}, {"mpw", "pw\"mqtt"}, {"inv", "1"}, {"rx", "16"}, {"tx", "17"}, {"dir", "4"}, {"dir_set", "1"}, {"dl", "1"}};
    auto argument = [&](const char* pcNom) { auto it = mapChamps.find(pcNom); return it == mapChamps.end() ? std::string() : it->second; };
    Preferences oMemoire; SConfigReseau oConfig;
    std::string strErreur = appliquerConfigReseau(oConfig, oMemoire, argument);
    bool boEnregistre = strErreur.empty() && oConfig.strSsid == "Maison" && oConfig.strNomHote == "poele-salon" && oConfig.strMqttHote == "192.168.1.10" && oConfig.strMqttMotDePasse == "pw\"mqtt" && oConfig.boNiveauxInverses && oConfig.byBrocheDirection == 4;
    std::string strJson = configReseauEnJson(oConfig); ecrireFichier("/tmp/net.json", strJson);
    bool boSansMotDePasse = strJson.find("secretwifi") == std::string::npos && strJson.find("pw") == std::string::npos && strJson.find("\"hasWp\":true") != std::string::npos;
    mapChamps["host"] = "mauvais nom!"; SConfigReseau oRefus = oConfig; bool boNomRefuse = !appliquerConfigReseau(oRefus, oMemoire, argument).empty() && oRefus.strNomHote == oConfig.strNomHote;   // refus : rien n'est modifié
    mapChamps["host"] = "ok"; mapChamps["tx"] = "34"; bool boBroche34Refusee = !appliquerConfigReseau(oRefus, oMemoire, argument).empty();                   // GPIO 34 = entrée seule
    mapChamps["tx"] = "17"; mapChamps["wp"] = "court"; bool boMotDePasseCourtRefuse = !appliquerConfigReseau(oRefus, oMemoire, argument).empty();            // mot de passe Wi-Fi < 8
    mapChamps["wp"] = ""; mapChamps["dir"] = ""; bool boDirectionObligatoire = !appliquerConfigReseau(oRefus, oMemoire, argument).empty();                    // liaison directe sans broche de direction : refusé
    mapChamps["dir"] = "4"; SConfigReseau oConfigBis = oConfig; bool boValeursFixes = appliquerConfigReseau(oConfigBis, oMemoire, argument).empty() && oConfigBis.strMotDePasseWifi == "secretwifi" && oConfigBis.boNiveauxInverses;   // vide = inchangé ; liaison directe et inversion fixes
    mapChamps["wpclr"] = "1"; bool boEffacement = appliquerConfigReseau(oConfigBis, oMemoire, argument).empty() && oConfigBis.strMotDePasseWifi.empty();
    ecrireFichier("/tmp/info.json", oApp.infosEnJson()); ecrireFichier("/tmp/scan.json", oApp.reseauxEnJson()); ecrireFichier("/tmp/config.html", PAGE_CONFIGURATION); ecrireFichier("/tmp/debug.html", PAGE_DEBUG);
    bool boDefautsTroisBroches = SConfigReseau().byBrocheDirection != 255;   // la broche de direction a une valeur par défaut
    printf("configuration : %d%d%d%d%d%d%d%d%d\n", boEnregistre, boSansMotDePasse, boNomRefuse, boBroche34Refusee, boMotDePasseCourtRefuse, boDirectionObligatoire, boValeursFixes, boEffacement, boDefautsTroisBroches);
    boOk = boOk && boEnregistre && boSansMotDePasse && boNomRefuse && boBroche34Refusee && boMotDePasseCourtRefuse && boDirectionObligatoire && boValeursFixes && boEffacement && boDefautsTroisBroches; }
  printf(boOk ? "APPLICATION OK\n" : "APPLICATION ECHEC\n"); return boOk ? 0 : 1;
}

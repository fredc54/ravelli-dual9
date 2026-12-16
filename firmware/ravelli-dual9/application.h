// =============================================================================================
//  Application : relie le maître du bus, MQTT / Home Assistant, le serveur web et le portail.
//  Tout l'état vit dans cette classe : le projet n'a AUCUNE variable globale, sauf l'unique
//  instance de CApplication déclarée dans le fichier .ino (Arduino impose setup()/loop()).
// =============================================================================================
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <PubSubClient.h>
#include <Preferences.h>
#include <ArduinoOTA.h>
#include <DNSServer.h>
#include <Update.h>
#include <time.h>
#include <functional>
#include "config_projet.h"
#include "reseau_config.h"
#include "liaison_poele.h"
#include "ravelli_json.h"
#include "pages_web.h"

// Verrou RAII : protège le maître du bus, partagé entre le thread du bus et le thread principal.
class CVerrou {
 public:
  explicit CVerrou(SemaphoreHandle_t hMutex) : m_hMutex(hMutex) { xSemaphoreTake(m_hMutex, portMAX_DELAY); }
  ~CVerrou() { xSemaphoreGive(m_hMutex); }
 private:
  SemaphoreHandle_t m_hMutex;
};

// Une entité Home Assistant : publiée par découverte MQTT, avec sa valeur, son éventuelle commande et ses attributs.
struct SEntite {
  std::string strComposant, strIdentifiant, strNom, strExtra;
  std::function<std::string()> fnValeur;
  std::function<void(const std::string&)> fnCommande;
  std::function<std::string()> fnAttributs;
  std::string strDernierePublication, strDerniersAttributs; uint32_t uiDatePublication = 0;
};

// Réglages de l'application (hors réseau), enregistrés dans la mémoire du module.
struct SReglagesApplication {
  std::string strTopicAmbiante;            // ex. zigbee2mqtt/salon (vide = seulement ravelli/dual9/room_temp/set)
  std::string strCleAmbiante = "temperature";
  bool boSynchroHeure = true;
};

class CApplication {
 public:
  CApplication() : m_oLiaison(Serial2, m_oReseau), m_oMqtt(m_oClientReseau), m_oServeur(80), m_oMaitre(250) {}

  // ---------------------------------------------------------------------------------------
  //  Démarrage (appelé par setup())
  // ---------------------------------------------------------------------------------------
  void demarrer() {
    Serial.begin(115200);
    m_hMutex = xSemaphoreCreateMutex();
    chargerReglages(); chargerConfigReseau(m_oReseau, m_oMemoireReseau);
    Serial.printf("%s %s (compilé le %s)\n", PROJET_NOM, PROJET_VERSION, PROJET_COMPILATION);
    m_oLiaison.ouvrir(m_oMaitre.m_oConfig.uiBauds);
    m_oMaitre.demarrer(&m_oLiaison);
    construireEntites();
    pinMode(BROCHE_BOUTON_BOOT, INPUT_PULLUP);   // bouton BOOT : appui long = point d'accès (5 s) ou réinitialisation (15 s)
    demarrerWifi();
    for (int iEssai = 0; iEssai < 40 && WiFi.status() != WL_CONNECTED && !m_oReseau.strSsid.empty(); iEssai++) delay(500);
    if (WiFi.status() != WL_CONNECTED) demarrerPointAcces(false);   // pas de réseau valide : le module crée son propre Wi-Fi de configuration
    configTzTime(FUSEAU_HORAIRE, "pool.ntp.org", "time.google.com");
    m_oMqtt.setServer(m_oReseau.strMqttHote.c_str(), m_oReseau.usMqttPort);
    m_oMqtt.setCallback([this](char* pcTopic, uint8_t* pbyCharge, unsigned int uiNb) { surMessageMqtt(pcTopic, pbyCharge, uiNb); });
    m_oMqtt.setBufferSize(6144); m_oMqtt.setSocketTimeout(2);   // 6 Ko : la table des alarmes (attributs du capteur « Table des alarmes ») dépasse 3 Ko
    ArduinoOTA.setHostname(m_oReseau.strNomHote.c_str()); ArduinoOTA.begin();
    declarerPagesWeb(); m_oServeur.begin();
    xTaskCreatePinnedToCore(&CApplication::threadBus, "bus", 8192, this, 2, nullptr, 1);
    Serial.printf("prêt : http://%s/ (%s.local)\n", WiFi.localIP().toString().c_str(), m_oReseau.strNomHote.c_str());
  }

  // ---------------------------------------------------------------------------------------
  //  Boucle principale (appelée par loop())
  // ---------------------------------------------------------------------------------------
  void boucler() {
    surveillerReseau();
    m_oServeur.handleClient(); ArduinoOTA.handle();
    connecterMqttSiBesoin(); m_oMqtt.loop(); publierMqtt();
    synchroniserHeurePoele();
    if (m_boRedemarrer) { delay(300); ESP.restart(); }
    delay(2);
  }

 private:
  // ---------------------------------------------------------------------------------------
  //  Données membres (aucun global)
  // ---------------------------------------------------------------------------------------
  SConfigReseau m_oReseau; Preferences m_oMemoireReseau, m_oMemoireReglages;
  SReglagesApplication m_oReglages;
  CLiaisonPoele m_oLiaison;
  WiFiClient m_oClientReseau; PubSubClient m_oMqtt; WebServer m_oServeur; DNSServer m_oDns;
  rv::CMaitre m_oMaitre; SemaphoreHandle_t m_hMutex = nullptr;
  std::vector<SEntite> m_voEntites; size_t m_uiIndexDecouverte = 0; bool m_boDecouverteFaite = false;
  std::string m_strTopicAmbianteAbonne; int m_iPoeleEnLigne = -1;   // dernier état publié sur MQTT_BASE/poele (-1 = pas encore publié)
  std::string m_strDernierTest;   // résultat du dernier « Tester la liaison » (vide tant qu'il n'a pas été lancé)
  bool m_boRedemarrer = false, m_boMiseAJourOk = false;
  bool m_boPointAcces = false, m_boPointAccesForce = false; uint32_t m_uiDebutPointAcces = 0, m_uiDebutConnecte = 0;
  uint32_t m_uiDernierEssaiMqtt = 0, m_uiDernierBalayage = 0, m_uiDernierEssaiWifi = 0, m_uiPerteReseau = 0, m_uiDebutAppui = 0; bool m_boBoutonAppuye = false;
  // Synchronisation de l'horloge du poêle (voir synchroniserHeurePoele) : la lecture du démarrage est la première demande, seuil de 5 minutes
  static const uint32_t DELAI_APRES_CHANGEMENT_HEURE_MS = 1800000UL;   // 30 minutes après le passage heure d'été / d'hiver
  bool m_boLectureDemandee = true, m_boChangementHeure = false; uint32_t m_uiNbDateAvant = 0, m_uiEcheanceChangement = 0; int m_iSeuilEcartS = 300, m_iJourVerifie = -2, m_iEtePrecedent = -1;

  // ---------------------------------------------------------------------------------------
  //  Wi-Fi : économie d'énergie coupée (sinon l'ESP32 « s'endort » entre deux balises et perd des paquets :
  //  ping qui échoue, MQTT qui décroche), reconnexion automatique, IP fixe en option.
  //  Le nom d'hôte doit être donné AVANT l'activation du mode station, sinon il reste « esp32-XXXXXX ».
  // ---------------------------------------------------------------------------------------
  void demarrerWifi() {
    WiFi.persistent(false);   // la configuration est dans notre mémoire, pas dans celle du Wi-Fi
    WiFi.setHostname(m_oReseau.strNomHote.c_str());
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false); WiFi.setAutoReconnect(true);
    if (!m_oReseau.strIpFixe.empty()) {
      IPAddress oIp, oPasserelle, oMasque, oDns;
      oIp.fromString(m_oReseau.strIpFixe.c_str()); oPasserelle.fromString(m_oReseau.strPasserelle.c_str()); oMasque.fromString(m_oReseau.strMasque.c_str());
      if (m_oReseau.strDns.empty()) oDns = oPasserelle; else oDns.fromString(m_oReseau.strDns.c_str());
      WiFi.config(oIp, oPasserelle, oMasque, oDns);
    }
    if (!m_oReseau.strSsid.empty()) WiFi.begin(m_oReseau.strSsid.c_str(), m_oReseau.strMotDePasseWifi.c_str());
  }

  // ---------------------------------------------------------------------------------------
  //  Thread du bus : fait tourner le maître du bus en continu
  // ---------------------------------------------------------------------------------------
  static void threadBus(void* pvParametre) {
    CApplication* pApplication = static_cast<CApplication*>(pvParametre);
    for (;;) { { CVerrou oVerrou(pApplication->m_hMutex); pApplication->m_oMaitre.traiter(); } vTaskDelay(1); }
  }

  // ---------------------------------------------------------------------------------------
  //  Réglages enregistrés (mémoire « ravelli »). Les valeurs par défaut sont prudentes : le poêle reste
  //  sous le contrôle de sa télécommande tant que les relectures ne sont pas activées.
  // ---------------------------------------------------------------------------------------
  void chargerReglages() {
    m_oMemoireReglages.begin("ravelli", false);
    rv::SConfigBus& oBus = m_oMaitre.m_oConfig; Preferences& oMem = m_oMemoireReglages;
    // Trames inconnues déjà vues : rechargées depuis la mémoire du module ; l'horloge (NTP) date les nouvelles.
    m_oMaitre.m_oInconnues.m_fnHeure = [] { const time_t iHeure = time(nullptr); return iHeure > 1700000000 ? (uint32_t)iHeure : 0u; };
    oMem.remove("unk"); oMem.remove("unk2");   // les trames inconnues ne sont plus gardées en flash (RAM seulement) : on libère les anciennes sauvegardes
    oBus.boMaitre = oMem.getBool("master", true); oBus.boRelectures = oMem.getBool("poll", true); oBus.byAdresse2 = oMem.getUChar("a2", 0x51); oBus.byProfil = rv::profilValide(oMem.getUChar("prof", 0));
    oBus.boAdr2Quelconque = oMem.getBool("any", true); oBus.boJournaliserBruit = oMem.getBool("lg", false);
    oBus.uiDelaiReponse = oMem.getUInt("to", 500); oBus.uiSilenceAvantEmission = oMem.getUInt("gap", 300); oBus.uiSilenceFinTrame = oMem.getUInt("idle", 80);
    oBus.byEssaisMax = oMem.getUChar("retry", 5); oBus.uiBauds = oMem.getUInt("baud", BAUDS_DEFAUT);
    oBus.fDecalageAmbiante = oMem.getFloat("ro", 0.0f); oBus.uiRenvoiAmbiante = oMem.getUInt("re", 30) * 1000; oBus.uiAgeMaxAmbiante = oMem.getUInt("rm", 900) * 1000;
    m_oReglages.strTopicAmbiante = oMem.getString("rt", "").c_str(); m_oReglages.strCleAmbiante = oMem.getString("rk", "temperature").c_str(); m_oReglages.boSynchroHeure = oMem.getBool("ts", true);
  }
  static std::string nombreEnTexte(double dValeur, int iDecimales = 0) { char acTexte[32]; snprintf(acTexte, sizeof acTexte, "%.*f", iDecimales, dValeur); return acTexte; }
  static std::string marcheArret(bool boMarche) { return boMarche ? "ON" : "OFF"; }

  std::string reglagesEnJson() {
    const rv::SConfigBus& oBus = m_oMaitre.m_oConfig; auto texte = [](unsigned uiValeur) { return std::to_string(uiValeur); }; auto binaire = [](bool boValeur) { return boValeur ? "1" : "0"; };
    std::string strSortie = "{\"mode\":\"" + std::string(oBus.boMaitre ? "maitre" : "espion") + "\",\"poll\":\"" + binaire(oBus.boRelectures) + "\",\"a2\":\"" + texte(oBus.byAdresse2) + "\",\"prof\":\"" + texte(oBus.byProfil) + "\",\"any\":\"" + binaire(oBus.boAdr2Quelconque) + "\",\"lg\":\"" + binaire(oBus.boJournaliserBruit) + "\"";
    strSortie += ",\"to\":\"" + texte(oBus.uiDelaiReponse) + "\",\"gap\":\"" + texte(oBus.uiSilenceAvantEmission) + "\",\"idle\":\"" + texte(oBus.uiSilenceFinTrame) + "\",\"retry\":\"" + texte(oBus.byEssaisMax) + "\",\"baud\":\"" + texte(oBus.uiBauds) + "\"";
    strSortie += ",\"rt\":\"" + rv::echapperJson(m_oReglages.strTopicAmbiante) + "\",\"rk\":\"" + rv::echapperJson(m_oReglages.strCleAmbiante) + "\",\"ro\":\"" + nombreEnTexte(oBus.fDecalageAmbiante, 1) + "\",\"re\":\"" + texte(oBus.uiRenvoiAmbiante / 1000) + "\",\"rm\":\"" + texte(oBus.uiAgeMaxAmbiante / 1000) + "\",\"ts\":\"" + binaire(m_oReglages.boSynchroHeure) + "\",\"txm\":\"" + texte(m_oReseau.byModeEmission) + "\"}";
    return strSortie;
  }
  // Applique les réglages reçus du formulaire (seuls les champs présents sont modifiés).
  void appliquerReglages() {
    rv::SConfigBus& oBus = m_oMaitre.m_oConfig; Preferences& oMem = m_oMemoireReglages;
    auto argument = [this](const char* pcNom) { return std::string(m_oServeur.arg(pcNom).c_str()); };
    auto present = [&](const char* pcNom) { return !argument(pcNom).empty(); };
    if (present("mode")) { oBus.boMaitre = argument("mode") != "espion"; oMem.putBool("master", oBus.boMaitre); }
    if (present("poll")) { oBus.boRelectures = argument("poll") == "1"; oMem.putBool("poll", oBus.boRelectures); }
    if (present("prof")) { oBus.byProfil = rv::profilValide((uint8_t)atoi(argument("prof").c_str())); oMem.putUChar("prof", oBus.byProfil); }
    if (present("a2")) { oBus.byAdresse2 = (uint8_t)atoi(argument("a2").c_str()); oMem.putUChar("a2", oBus.byAdresse2); }
    if (present("lg")) { oBus.boJournaliserBruit = argument("lg") == "1"; oMem.putBool("lg", oBus.boJournaliserBruit); }
    if (present("any")) { oBus.boAdr2Quelconque = argument("any") == "1"; oMem.putBool("any", oBus.boAdr2Quelconque); }
    if (present("to")) { oBus.uiDelaiReponse = constrain(atoi(argument("to").c_str()), 50, 5000); oMem.putUInt("to", oBus.uiDelaiReponse); }
    if (present("gap")) { oBus.uiSilenceAvantEmission = constrain(atoi(argument("gap").c_str()), 10, 2000); oMem.putUInt("gap", oBus.uiSilenceAvantEmission); }
    if (present("idle")) { oBus.uiSilenceFinTrame = constrain(atoi(argument("idle").c_str()), 20, 1000); oMem.putUInt("idle", oBus.uiSilenceFinTrame); }
    if (present("retry")) { oBus.byEssaisMax = (uint8_t)constrain(atoi(argument("retry").c_str()), 0, 10); oMem.putUChar("retry", oBus.byEssaisMax); }
    if (present("baud")) { uint32_t uiBauds = atoi(argument("baud").c_str()); if (uiBauds >= 1200 && uiBauds <= 115200 && uiBauds != oBus.uiBauds) { oBus.uiBauds = uiBauds; oMem.putUInt("baud", uiBauds); m_boRedemarrer = true; } }
    if (present("ro")) { oBus.fDecalageAmbiante = (float)constrain(atof(argument("ro").c_str()), -10.0, 10.0); oMem.putFloat("ro", oBus.fDecalageAmbiante); }
    if (present("re")) { oBus.uiRenvoiAmbiante = (uint32_t)constrain(atoi(argument("re").c_str()), 5, 600) * 1000; oMem.putUInt("re", oBus.uiRenvoiAmbiante / 1000); }
    if (present("rm")) { oBus.uiAgeMaxAmbiante = (uint32_t)constrain(atoi(argument("rm").c_str()), 30, 86400) * 1000UL; oMem.putUInt("rm", oBus.uiAgeMaxAmbiante / 1000); }
    if (present("txm")) { const int iMode = atoi(argument("txm").c_str()); if (iMode >= 0 && iMode <= 2 && iMode != m_oReseau.byModeEmission) { m_oReseau.byModeEmission = (uint8_t)iMode; m_oMemoireReseau.putUChar("txm", (uint8_t)iMode); m_oMaitre.m_oJournal.ajouterEvenement(millis(), "mode d'émission radio choisi : " + std::to_string(iMode)); } }
    if (present("ts")) { m_oReglages.boSynchroHeure = argument("ts") == "1"; oMem.putBool("ts", m_oReglages.boSynchroHeure); }
    if (m_oServeur.hasArg("rt")) { std::string strTopic = argument("rt"); oMem.putString("rt", strTopic.c_str()); if (strTopic != m_oReglages.strTopicAmbiante) { m_oReglages.strTopicAmbiante = strTopic; reabonnerAmbiante(); } }
    if (m_oServeur.hasArg("rk")) { m_oReglages.strCleAmbiante = argument("rk"); oMem.putString("rk", m_oReglages.strCleAmbiante.c_str()); }
  }

  // ---------------------------------------------------------------------------------------
  //  Outils de format pour les chronos (heures en pas de 10 min, jours « 1 » = lundi à « 7 » = dimanche)
  // ---------------------------------------------------------------------------------------
  static std::string heureEnTexte(uint8_t byPas) { char acTexte[8]; snprintf(acTexte, sizeof acTexte, "%02u:%02u", byPas / 6, (byPas % 6) * 10); return acTexte; }
  static bool texteEnHeure(const std::string& strTexte, uint8_t& byPas) {
    int iHeure, iMinute; if (sscanf(strTexte.c_str(), "%d:%d", &iHeure, &iMinute) != 2 || iHeure < 0 || iHeure > 23 || iMinute < 0 || iMinute > 59) return false;
    byPas = (uint8_t)(iHeure * 6 + iMinute / 10); return true;
  }
  static std::string joursEnTexte(uint8_t byJours) { std::string strSortie; for (int iJour = 0; iJour < 7; iJour++) if (byJours & (1 << iJour)) strSortie += (char)('1' + iJour); return strSortie; }
  static uint8_t texteEnJours(const std::string& strTexte) { uint8_t byJours = 0; for (char chCourant : strTexte) if (chCourant >= '1' && chCourant <= '7') byJours |= 1 << (chCourant - '1'); return byJours; }

  // Réécrit un chrono en ne changeant qu'un champ (les octets non décodés sont conservés).
  void modifierChrono(int iNumero, const std::function<void(rv::SChrono&)>& fnModification) {
    CVerrou oVerrou(m_hMutex); rv::SChrono oChrono = m_oMaitre.m_oEtat.aoChrono[iNumero];
    if (!oChrono.boValide) { oChrono = rv::SChrono(); oChrono.boValide = true; oChrono.byJours = 0x7F; oChrono.byPuissance = 3; oChrono.byConsigne = 21; oChrono.byInconnu1 = 0x14; oChrono.byInconnu2 = 0x14; oChrono.byVentil = 6; }
    fnModification(oChrono);
    std::string strErreur = m_oMaitre.commandeEcrireChrono(iNumero, oChrono.byDebut, oChrono.byFin, oChrono.byJours, oChrono.byPuissance, oChrono.byConsigne, oChrono.byInconnu1, oChrono.byInconnu2, oChrono.byVentil);
    if (strErreur.empty()) m_oMaitre.m_oEtat.aoChrono[iNumero] = oChrono;   // état local immédiat : deux modifications rapprochées ne s'écrasent pas (la relecture confirmera)
  }

  // ---------------------------------------------------------------------------------------
  //  Entités Home Assistant
  // ---------------------------------------------------------------------------------------
  // Entités absentes de Home Assistant selon le profil du poêle (profils_poele.h, F_ENTITES_FUMEES_VENTIL) : le Dual 9, non canalisable, n'a ni température des fumées ni ventilation réglable.
  // Source unique : une entité masquée n'est pas créée, et son ancienne découverte retenue est effacée à la connexion MQTT. Le profil se lit au démarrage : un changement de profil demande un redémarrage.
  bool entiteMasquee(const std::string& strId) const {
    if (rv::fonctionAutorisee(m_oMaitre.m_oConfig.byProfil, rv::F_ENTITES_FUMEES_VENTIL)) return false;
    return strId == "exhaust_temp" || strId == "fan_power" || (strId.size() > 4 && strId.compare(strId.size() - 4, 4, "_fan") == 0);   // fumées, ventilation (0x58), ventilation de chaque chrono
  }
  std::vector<std::string> m_vstrEntitesMasquees;   // sujets de découverte à effacer
  void ajouterEntite(const std::string& strComposant, const std::string& strId, const std::string& strNom, const std::string& strExtra,
                     std::function<std::string()> fnValeur, std::function<void(const std::string&)> fnCommande = nullptr, std::function<std::string()> fnAttributs = nullptr) {
    if (entiteMasquee(strId)) { m_vstrEntitesMasquees.push_back("homeassistant/" + strComposant + "/" MQTT_IDENTIFIANT "/" + strId + "/config"); return; }   // jamais créée dans Home Assistant (voir entiteMasquee)
    SEntite oEntite; oEntite.strComposant = strComposant; oEntite.strIdentifiant = strId; oEntite.strNom = strNom; oEntite.strExtra = strExtra;
    oEntite.fnValeur = fnValeur; oEntite.fnCommande = fnCommande; oEntite.fnAttributs = fnAttributs; m_voEntites.push_back(std::move(oEntite));
  }

  // Attributs d'une alarme pour Home Assistant : code, libellé, cause, solution (cause et solution vides si la notice n'en donne pas).
  static std::string jsonAlarme(uint8_t byCode, const std::string& strLibelle, const std::string& strCause, const std::string& strSolution) {
    return "\"code\":" + std::to_string(byCode) + ",\"libelle\":\"" + rv::echapperJson(strLibelle) + "\",\"cause\":\"" + rv::echapperJson(strCause) + "\",\"solution\":\"" + rv::echapperJson(strSolution) + "\"";
  }
  // Table des alarmes de la notice (codes 1 à 8, 12, 14, 15, 19, 25), même texte que alarmes_poele.h : [{"code":1,"libelle":"...","cause":"...","solution":"..."}, ...].
  // Les codes hors notice (9, 10, 16, 17) n'y figurent pas : ils n'ont ni cause ni solution.
  static std::string jsonTableAlarmes() {
    std::string strSortie = "["; bool boPremier = true;
    for (size_t uiIndice = 0; uiIndice < rv::NB_ALARMES; uiIndice++) {
      const rv::SAlarmeNotice& rAlarme = rv::ALARMES[uiIndice]; if (!rAlarme.boNotice) continue;
      strSortie += std::string(boPremier ? "" : ",") + "{" + jsonAlarme(rAlarme.byCode, rAlarme.pcLibelle, rAlarme.pcCause, rAlarme.pcSolution) + "}"; boPremier = false;
    }
    return strSortie + "]";
  }
  static size_t nombreAlarmesNotice() { size_t uiNombre = 0; for (size_t uiIndice = 0; uiIndice < rv::NB_ALARMES; uiIndice++) if (rv::ALARMES[uiIndice].boNotice) uiNombre++; return uiNombre; }
  // Publie la table (message retenu) : au démarrage et à chaque reconnexion MQTT. Le capteur « Table des alarmes » en tire son attribut « alarmes ».
  void publierTableAlarmes() { m_oMqtt.publish(MQTT_BASE "/alarmes_table", jsonTableAlarmes().c_str(), true); }
  // Historique des alarmes (10 dernières) avec leur libellé ; la plus récente donne aussi code, libellé, cause et solution au premier niveau.
  static std::string jsonHistoriqueAlarmes(const rv::SEtat& oEtat) {
    std::string strSortie = "{";
    if (oEtat.aoAlarme[0].boValide) strSortie += jsonAlarme(oEtat.aoAlarme[0].byCode, rv::libelleAlarme(oEtat.aoAlarme[0].byCode), rv::causeAlarme(oEtat.aoAlarme[0].byCode), rv::solutionAlarme(oEtat.aoAlarme[0].byCode)) + ",";
    strSortie += "\"historique\":["; bool boPremier = true;
    for (int iIndice = 0; iIndice < 10; iIndice++) {
      const rv::SAlarme& oAlarme = oEtat.aoAlarme[iIndice]; if (!oAlarme.boValide) continue;
      char acTexte[40]; snprintf(acTexte, sizeof acTexte, "20%02u-%02u-%02u %02u:%02u", oAlarme.byAn, oAlarme.byMois, oAlarme.byJour, oAlarme.byHeure, oAlarme.byMinute);
      strSortie += std::string(boPremier ? "" : ",") + "{\"n\":" + std::to_string(iIndice + 1) + ",\"code\":" + std::to_string(oAlarme.byCode) + ",\"libelle\":\"" + rv::echapperJson(rv::libelleAlarme(oAlarme.byCode)) + "\",\"date\":\"" + acTexte + "\"}"; boPremier = false;
    }
    return strSortie + "]}";
  }

  void construireEntites() {
    const std::string DIAG = ",\"ent_cat\":\"diagnostic\"", CONFIG = ",\"ent_cat\":\"config\"";
    const std::string TEMPERATURE = ",\"unit_of_meas\":\"°C\",\"dev_cla\":\"temperature\",\"stat_cla\":\"measurement\"";
    rv::SEtat& oEtat = m_oMaitre.m_oEtat; rv::CMaitre* pMaitre = &m_oMaitre;
    auto parametre = [&oEtat](uint8_t byNumero) -> const rv::SParametre& { return oEtat.aoParametre[byNumero]; };
    auto commande = [this](const std::function<void()>& fnAction) { CVerrou oVerrou(m_hMutex); fnAction(); };
    // --- états binaires
    ajouterEntite("binary_sensor", "running", "En marche", "", [&oEtat] { return oEtat.boEtatOk ? marcheArret(rv::etatEnMarche(oEtat.byEtat)) : ""; });
    ajouterEntite("binary_sensor", "alarm", "Alarme", ",\"dev_cla\":\"problem\"", [&oEtat] { return oEtat.boEtatOk ? marcheArret(oEtat.byAlarme == 3 || oEtat.byAlarme == 0x0C || oEtat.byEtat == 0x0A || oEtat.byEtat == 0x0B || oEtat.byEtat == 0x1A) : ""; });
    ajouterEntite("binary_sensor", "online", "Poêle répond", ",\"dev_cla\":\"connectivity\"" + DIAG, [this] { return marcheArret(poeleRepond()); });
    ajouterEntite("binary_sensor", "room_fresh", "Température ambiante à jour", DIAG, [pMaitre] { return marcheArret(pMaitre->ambianteFraiche(millis())); });
    // --- commandes
    ajouterEntite("switch", "power", "Marche", ",\"ic\":\"mdi:fire\"", [&oEtat] { return oEtat.boEtatOk ? marcheArret(rv::etatEnMarche(oEtat.byEtat)) : ""; }, [=](const std::string& strCharge) { commande([&] { pMaitre->commandeMarche(strCharge == "ON"); }); });
    ajouterEntite("switch", "chrono_en", "Chronothermostat", CONFIG, [=] { return parametre(0x61).boValide ? marcheArret(parametre(0x61).byValeur == 1) : ""; }, [=](const std::string& strCharge) { commande([&] { pMaitre->commandeChrono(strCharge == "ON"); }); });
    ajouterEntite("switch", "comfort_en", "Confort climat", CONFIG, [=] { return parametre(0x5E).boValide ? marcheArret(parametre(0x5E).byValeur == 1) : ""; }, [=](const std::string& strCharge) { commande([&] { pMaitre->commandeConfort(strCharge == "ON"); }); });
    ajouterEntite("number", "setpoint", "Consigne", ",\"min\":7,\"max\":35,\"step\":1,\"mode\":\"box\",\"unit_of_meas\":\"°C\",\"dev_cla\":\"temperature\"", [=] { return parametre(0x53).boValide ? nombreEnTexte(parametre(0x53).byValeur) : ""; }, [=](const std::string& strCharge) { commande([&] { pMaitre->commandeConsigne(atoi(strCharge.c_str())); }); });
    ajouterEntite("number", "heat_power", "Puissance de chauffe", ",\"min\":1,\"max\":5,\"step\":1,\"mode\":\"slider\"", [=] { return parametre(0x52).boValide ? nombreEnTexte(parametre(0x52).byValeur) : ""; }, [=](const std::string& strCharge) { commande([&] { pMaitre->commandePuissance(atoi(strCharge.c_str())); }); });
    ajouterEntite("number", "fan_power", "Ventilation (6 = auto)", ",\"min\":0,\"max\":6,\"step\":1,\"mode\":\"slider\"", [=] { return parametre(0x58).boValide ? nombreEnTexte(parametre(0x58).byValeur) : ""; }, [=](const std::string& strCharge) { commande([&] { pMaitre->commandeVentilation(atoi(strCharge.c_str())); }); });
    ajouterEntite("number", "room_temp", "Température ambiante envoyée", ",\"min\":-20,\"max\":60,\"step\":0.1,\"mode\":\"box\",\"unit_of_meas\":\"°C\"", [pMaitre] { return pMaitre->m_boAmbianteConnue ? nombreEnTexte(pMaitre->m_fAmbiante, 1) : ""; }, [=](const std::string& strCharge) { commande([&] { pMaitre->definirAmbiante((float)atof(strCharge.c_str())); }); });
    ajouterEntite("number", "room_offset", "Ajustement de la mesure", ",\"min\":-5,\"max\":5,\"step\":0.1,\"mode\":\"box\",\"unit_of_meas\":\"°C\"" + CONFIG, [pMaitre] { return nombreEnTexte(pMaitre->m_oConfig.fDecalageAmbiante, 1); },
                   [=](const std::string& strCharge) { commande([&] { pMaitre->m_oConfig.fDecalageAmbiante = (float)atof(strCharge.c_str()); m_oMemoireReglages.putFloat("ro", pMaitre->m_oConfig.fDecalageAmbiante); }); });
    ajouterEntite("number", "comfort_delay", "Retard extinction confort (min)", ",\"min\":0,\"max\":255,\"step\":1,\"mode\":\"box\"" + CONFIG, [=] { return parametre(0x5F).boValide ? nombreEnTexte(parametre(0x5F).byValeur) : ""; }, [=](const std::string& strCharge) { commande([&] { pMaitre->commandeRetardConfort(atoi(strCharge.c_str())); }); });
    ajouterEntite("number", "comfort_delta", "Écart redémarrage confort (°C)", ",\"min\":0,\"max\":255,\"step\":1,\"mode\":\"box\"" + CONFIG, [=] { return parametre(0x60).boValide ? nombreEnTexte(parametre(0x60).byValeur) : ""; }, [=](const std::string& strCharge) { commande([&] { pMaitre->commandeEcartConfort(atoi(strCharge.c_str())); }); });
    // --- chronos 1 à 4
    for (int iNumero = 1; iNumero <= 4; iNumero++) {
      std::string strCle = "chrono" + std::to_string(iNumero), strPrefixe = "Chrono " + std::to_string(iNumero) + " ";
      auto chrono = [&oEtat, iNumero]() -> const rv::SChrono& { return oEtat.aoChrono[iNumero]; };
      ajouterEntite("text", strCle + "_start", strPrefixe + "début (HH:MM)", ",\"pattern\":\"^[0-2]?[0-9]:[0-5][0-9]$\",\"max\":5" + CONFIG, [=] { return chrono().boValide ? heureEnTexte(chrono().byDebut) : ""; }, [=](const std::string& strCharge) { uint8_t byPas; if (texteEnHeure(strCharge, byPas)) modifierChrono(iNumero, [byPas](rv::SChrono& rChrono) { rChrono.byDebut = byPas; }); });
      ajouterEntite("text", strCle + "_end", strPrefixe + "fin (HH:MM)", ",\"pattern\":\"^[0-2]?[0-9]:[0-5][0-9]$\",\"max\":5" + CONFIG, [=] { return chrono().boValide ? heureEnTexte(chrono().byFin) : ""; }, [=](const std::string& strCharge) { uint8_t byPas; if (texteEnHeure(strCharge, byPas)) modifierChrono(iNumero, [byPas](rv::SChrono& rChrono) { rChrono.byFin = byPas; }); });
      ajouterEntite("text", strCle + "_days", strPrefixe + "jours (1 = lundi … 7 = dimanche)", ",\"max\":7" + CONFIG, [=] { return chrono().boValide ? joursEnTexte(chrono().byJours) : ""; }, [=](const std::string& strCharge) { uint8_t byJours = texteEnJours(strCharge); modifierChrono(iNumero, [byJours](rv::SChrono& rChrono) { rChrono.byJours = byJours; }); });
      ajouterEntite("number", strCle + "_power", strPrefixe + "puissance", ",\"min\":1,\"max\":5,\"step\":1,\"mode\":\"box\"" + CONFIG, [=] { return chrono().boValide ? nombreEnTexte(chrono().byPuissance) : ""; }, [=](const std::string& strCharge) { uint8_t byValeur = (uint8_t)atoi(strCharge.c_str()); modifierChrono(iNumero, [byValeur](rv::SChrono& rChrono) { rChrono.byPuissance = byValeur; }); });
      ajouterEntite("number", strCle + "_setpoint", strPrefixe + "consigne", ",\"min\":7,\"max\":35,\"step\":1,\"mode\":\"box\",\"unit_of_meas\":\"°C\"" + CONFIG, [=] { return chrono().boValide ? nombreEnTexte(chrono().byConsigne) : ""; }, [=](const std::string& strCharge) { uint8_t byValeur = (uint8_t)atoi(strCharge.c_str()); modifierChrono(iNumero, [byValeur](rv::SChrono& rChrono) { rChrono.byConsigne = byValeur; }); });
      ajouterEntite("number", strCle + "_fan", strPrefixe + "ventilation", ",\"min\":0,\"max\":6,\"step\":1,\"mode\":\"box\"" + CONFIG, [=] { return chrono().boValide ? nombreEnTexte(chrono().byVentil) : ""; }, [=](const std::string& strCharge) { uint8_t byValeur = (uint8_t)atoi(strCharge.c_str()); modifierChrono(iNumero, [byValeur](rv::SChrono& rChrono) { rChrono.byVentil = byValeur; }); });
    }
    // --- capteurs
    ajouterEntite("sensor", "state", "État", ",\"ic\":\"mdi:fire\"", [&oEtat] { return oEtat.boEtatOk ? std::string(rv::nomEtat(oEtat.byEtat)) : ""; });
    ajouterEntite("sensor", "state_code", "Code d'état", DIAG, [&oEtat] { return oEtat.boEtatOk ? nombreEnTexte(oEtat.byEtat) : ""; });
    ajouterEntite("sensor", "alarm_state", "État alarme", "", [&oEtat] { return oEtat.boAlarmeOk ? std::string(rv::nomEtatAlarme(oEtat.byAlarme)) : ""; },
                   nullptr, [&oEtat] { return oEtat.boAlarmeOk ? "{" + jsonAlarme(oEtat.byAlarme, rv::nomEtatAlarme(oEtat.byAlarme), rv::causeEtatAlarme(oEtat.byAlarme), rv::solutionEtatAlarme(oEtat.byAlarme)) + "}" : std::string("{}"); });
    ajouterEntite("sensor", "alarm_table", "Table des alarmes", DIAG + ",\"ic\":\"mdi:alert-circle-outline\",\"json_attributes_topic\":\"" MQTT_BASE "/alarmes_table\",\"json_attributes_template\":\"{{ {'alarmes': value_json} | tojson }}\"", [] { return nombreEnTexte(nombreAlarmesNotice()); });   // attribut « alarmes » = le tableau retenu sur alarmes_table
    ajouterEntite("sensor", "exhaust_temp", "Température fumées", TEMPERATURE, [&oEtat] { return oEtat.boFumeesOk ? nombreEnTexte(oEtat.byFumees) : ""; });
    ajouterEntite("sensor", "board_temp", "Température carte électronique", TEMPERATURE + DIAG, [&oEtat] { return oEtat.boCarteOk ? nombreEnTexte(oEtat.temperatureCarte(), 1) : ""; });
    ajouterEntite("sensor", "hearth_temp", "Température foyer", TEMPERATURE, [&oEtat] { return oEtat.boFoyerOk ? nombreEnTexte(oEtat.temperatureFoyer()) : ""; });
    ajouterEntite("sensor", "fan_speed", "Vitesse ventilateur", ",\"stat_cla\":\"measurement\",\"ic\":\"mdi:fan\"", [&oEtat] { return oEtat.boFoyerOk ? nombreEnTexte(oEtat.vitesseVentil()) : ""; });
    ajouterEntite("sensor", "hours_partial", "Heures depuis entretien", ",\"unit_of_meas\":\"h\",\"dev_cla\":\"duration\",\"stat_cla\":\"total_increasing\"", [&oEtat] { return oEtat.boCompteursOk ? nombreEnTexte(oEtat.partielHeures()) : ""; });
    ajouterEntite("sensor", "hours_total", "Heures totales", ",\"unit_of_meas\":\"h\",\"dev_cla\":\"duration\",\"stat_cla\":\"total_increasing\"", [&oEtat] { return oEtat.boCompteursOk ? nombreEnTexte(oEtat.totalHeures()) : ""; });
    ajouterEntite("sensor", "starts", "Nombre d'allumages", ",\"stat_cla\":\"total_increasing\"", [&oEtat] { return oEtat.boCompteursOk ? nombreEnTexte(oEtat.nbAllumages()) : ""; });
    ajouterEntite("sensor", "screw_time", "Durée chargement vis sans fin", ",\"unit_of_meas\":\"s\"" + DIAG, [&oEtat] { return oEtat.boVisDureeOk ? nombreEnTexte(oEtat.byVisDuree) : ""; });
    ajouterEntite("sensor", "screw_remaining", "Durée restante vis sans fin", ",\"unit_of_meas\":\"s\"" + DIAG, [&oEtat] { return oEtat.boVisResteOk ? nombreEnTexte(oEtat.usVisReste) : ""; });
    ajouterEntite("sensor", "stove_clock", "Horloge du poêle", DIAG, [&oEtat] { if (!oEtat.boDateOk) return std::string(); char acTexte[40]; snprintf(acTexte, sizeof acTexte, "20%02u-%02u-%02u %02u:%02u", oEtat.byDateAn, oEtat.byDateMois, oEtat.byDateJour, oEtat.byDateHeure, oEtat.byDateMinute); return std::string(acTexte); });
    ajouterEntite("sensor", "room_temp_seen", "Température ambiante (télécommande)", TEMPERATURE, [&oEtat] { return oEtat.boAmbianteOk ? nombreEnTexte(oEtat.byAmbiante) : ""; });
    ajouterEntite("sensor", "fw_board", "Firmware carte", DIAG, [&oEtat] { return oEtat.boVersionCarteOk ? std::string(oEtat.acVersionCarte) : ""; });
    ajouterEntite("sensor", "fw_model", "Modèle", DIAG, [&oEtat] { return oEtat.boVersionModeleOk ? std::string(oEtat.acVersionModele) : ""; });
    ajouterEntite("sensor", "fw_module", "Version du module ESP32", DIAG, [] { return std::string(PROJET_VERSION); });
    ajouterEntite("sensor", "alarm_last", "Dernière alarme", "", [&oEtat] { if (!oEtat.aoAlarme[0].boValide) return std::string(); const rv::SAlarme& oAlarme = oEtat.aoAlarme[0]; char acTexte[64]; snprintf(acTexte, sizeof acTexte, " (code %u) – %02u/%02u/20%02u %02u:%02u", oAlarme.byCode, oAlarme.byJour, oAlarme.byMois, oAlarme.byAn, oAlarme.byHeure, oAlarme.byMinute); return rv::libelleAlarme(oAlarme.byCode) + acTexte; },
                   nullptr, [&oEtat] { return jsonHistoriqueAlarmes(oEtat); });
    static const uint8_t ABY_PARAMETRES[] = {0x00, 0x07, 0x0D, 0x15, 0x17, 0x1D, 0x23, 0x26, 0x5C, 0x5D, 0x63};
    for (uint8_t byNumero : ABY_PARAMETRES) {
      char acId[16], acNom[48]; snprintf(acId, sizeof acId, "param_%02x", byNumero); snprintf(acNom, sizeof acNom, "Paramètre 0x%02X %s", byNumero, rv::nomParametre(byNumero));
      ajouterEntite("sensor", acId, acNom, DIAG, [=] { const rv::SParametre& oParam = parametre(byNumero); return oParam.boValide ? nombreEnTexte(oParam.byValeur) : ""; },
                     nullptr, [=] { const rv::SParametre& oParam = parametre(byNumero); char acTexte[96]; snprintf(acTexte, sizeof acTexte, "{\"attr0\":%u,\"attr1\":%u,\"attr2\":%u}", oParam.byAttr0, oParam.byAttr1, oParam.byAttr2); return std::string(acTexte); });
    }
    ajouterEntite("sensor", "bus_timeouts", "Bus : sans réponse", ",\"stat_cla\":\"total_increasing\"" + DIAG, [pMaitre] { return nombreEnTexte(pMaitre->m_oStats.uiSansReponse); });
    ajouterEntite("sensor", "bus_unknown", "Bus : trames inconnues", ",\"stat_cla\":\"total_increasing\"" + DIAG, [pMaitre] { return nombreEnTexte(pMaitre->m_oStats.uiReceptionsInconnues); });
    ajouterEntite("sensor", "bus_tx", "Bus : requêtes émises", ",\"stat_cla\":\"total_increasing\"" + DIAG, [pMaitre] { return nombreEnTexte(pMaitre->m_oStats.uiEmissions); });
    ajouterEntite("sensor", "bus_ok", "Bus : réponses reçues", ",\"stat_cla\":\"total_increasing\"" + DIAG, [pMaitre] { return nombreEnTexte(pMaitre->m_oStats.uiTerminees); });
    ajouterEntite("sensor", "bus_retries", "Bus : reprises", ",\"stat_cla\":\"total_increasing\"" + DIAG, [pMaitre] { return nombreEnTexte(pMaitre->m_oStats.uiRenvois); });
    ajouterEntite("sensor", "bus_abandons", "Bus : requêtes abandonnées (erreurs)", ",\"stat_cla\":\"total_increasing\"" + DIAG, [pMaitre] { return nombreEnTexte(pMaitre->m_oStats.uiAbandons); });
    ajouterEntite("sensor", "bus_rate", "Bus : taux de réussite des requêtes", ",\"unit_of_meas\":\"%\"" + DIAG, [pMaitre] { const uint32_t uiTotal = pMaitre->m_oStats.uiTerminees + pMaitre->m_oStats.uiAbandons; return uiTotal ? nombreEnTexte((float)(pMaitre->m_oStats.uiTerminees * 100.0f / uiTotal)) : std::string(); });
    ajouterEntite("sensor", "bus_spont", "Bus : trames spontanées du poêle", ",\"stat_cla\":\"total_increasing\"" + DIAG, [pMaitre] { return nombreEnTexte(pMaitre->m_oStats.uiSpontanees); });
    ajouterEntite("sensor", "bus_remote", "Bus : trames de la télécommande vues", ",\"stat_cla\":\"total_increasing\"" + DIAG, [pMaitre] { return nombreEnTexte(pMaitre->m_oStats.uiAutresMaitres); });
    ajouterEntite("sensor", "last_sent", "Bus : derniers envois par type de trame", DIAG, [pMaitre] { return nombreEnTexte((uint32_t)pMaitre->m_voDerniersEnvois.size()); }, nullptr, [pMaitre] { return pMaitre->derniersEnvoisJson(); });
    ajouterEntite("sensor", "tx_mode", "Mode d'émission radio", DIAG, [this] { return nombreEnTexte((uint32_t)m_oReseau.byModeEmission); }, nullptr, [this] { return std::string("{\"dernier_test\":") + (m_strDernierTest.empty() ? "null" : m_strDernierTest) + "}"; });
    ajouterEntite("sensor", "bus_unknown_nohdr", "Bus : trames inconnues rejetées (en-tête radio)", ",\"stat_cla\":\"total_increasing\"" + DIAG, [pMaitre] { return nombreEnTexte(pMaitre->m_oStats.uiInconnuesSansEntete); });
    ajouterEntite("sensor", "unknown_frames", "Trames inconnues mémorisées", DIAG, [pMaitre] { return nombreEnTexte((uint32_t)pMaitre->m_oInconnues.nombre()); }, nullptr, [pMaitre] { return pMaitre->m_oInconnues.enJson(10); });
    ajouterEntite("sensor", "bus_garbage", "Bus : octets hors trame", ",\"stat_cla\":\"total_increasing\"" + DIAG, [pMaitre] { return nombreEnTexte(pMaitre->m_oStats.uiOctetsBruit); });
    ajouterEntite("sensor", "bus_rtt", "Bus : délai de réponse moyen", ",\"unit_of_meas\":\"ms\"" + DIAG, [pMaitre] { return nombreEnTexte(pMaitre->m_oStats.fRttMoyen); });
    ajouterEntite("sensor", "wifi_rssi", "Wi-Fi", ",\"unit_of_meas\":\"dBm\",\"dev_cla\":\"signal_strength\"" + DIAG, [] { return nombreEnTexte(WiFi.RSSI()); });
    ajouterEntite("sensor", "uptime", "Démarré depuis", ",\"unit_of_meas\":\"s\",\"dev_cla\":\"duration\"" + DIAG, [] { return nombreEnTexte(millis() / 1000); });
    // --- boutons
    ajouterEntite("button", "screw_load", "Chargement vis sans fin", ",\"ic\":\"mdi:screw-machine-flat-top\"", nullptr, [=](const std::string&) { commande([&] { pMaitre->commandeChargerVis(); }); });
    ajouterEntite("button", "refresh_status", "Rafraîchir statut, consigne et puissance", ",\"ic\":\"mdi:refresh\"", nullptr, [=](const std::string&) { commande([&] { pMaitre->relireStatut(); }); });
    ajouterEntite("button", "refresh", "Rafraîchir tout (TRF, paramètres, chronos…)", ",\"ic\":\"mdi:refresh-circle\"", nullptr, [=](const std::string&) { commande([&] { pMaitre->toutRelire(); }); });
    ajouterEntite("button", "read_alarms", "Relire les alarmes", DIAG, nullptr, [=](const std::string&) { commande([&] { pMaitre->commandeLireAlarmes(); }); });
    ajouterEntite("button", "toggle", "Bascule marche/arrêt forcée", DIAG, nullptr, [=](const std::string&) { commande([&] { pMaitre->commandeBascule(true); }); });
  }

  // Le poêle répond-il ? Sans relectures périodiques, une trame ne passe qu'environ une fois par minute : la tolérance est plus large.
  bool poeleRepond() const { const uint32_t uiDernier = m_oMaitre.m_oEtat.uiDernierRx; return uiDernier && millis() - uiDernier < (m_oMaitre.m_oConfig.boRelectures ? 30000UL : 150000UL); }

  // Entités du module (Wi-Fi, version, statistiques, réglages locaux) : disponibles tant que le module publie sur MQTT.
  static bool entiteDuModule(const std::string& strId) {
    static const char* const APC_MODULE[] = {"online", "room_fresh", "room_temp", "room_offset", "fw_module", "bus_timeouts", "bus_unknown", "bus_garbage", "bus_rtt", "wifi_rssi", "uptime", "refresh", "refresh_status", "bus_tx", "bus_ok", "bus_retries", "bus_abandons", "bus_rate", "bus_spont", "bus_remote", "last_sent", "tx_mode", "bus_unknown_nohdr", "unknown_frames"};
    for (const char* pcId : APC_MODULE) if (strId == pcId) return true;
    return false;
  }
  // Mesures qui bougent tout le temps (états, températures, vitesses, alarme) : sans le module elles n'ont plus de sens, elles passent « indisponible » avec lui.
  // Tout le reste (paramètres, consignes, chronos, compteurs, versions, historique d'alarmes, heure) garde sa dernière valeur : un paramètre ne devient pas indisponible parce que le module redémarre.
  static bool entiteVivante(const std::string& strId) {
    static const char* const APC_VIVANTES[] = {"running", "alarm", "power", "state", "state_code", "alarm_state", "exhaust_temp", "board_temp", "hearth_temp", "fan_speed", "screw_remaining", "room_temp_seen"};
    for (const char* pcId : APC_VIVANTES) if (strId == pcId) return true;
    return false;
  }
  // Disponibilité MQTT d'une entité (avec sa virgule) ; vide = toujours disponible, valeur retenue. Les boutons sont des commandes : disponibles avec le module.
  static std::string disponibiliteEntite(const std::string& strId, const std::string& strComposant) {
    return (entiteDuModule(strId) || entiteVivante(strId) || strComposant == "button") ? "\"avty_t\":\"" MQTT_BASE "/status\"," : "";
  }

  // Fenêtre « thermostat » de Home Assistant (comme pour la clim) : s'appuie sur les entités ci-dessus.
  static std::string chargeClimat(bool boVentilation = false) {   // boVentilation : modes de ventilation du thermostat (poêle canalisable)
    const std::string B = MQTT_BASE;
    return "{\"name\":null,\"unique_id\":\"" MQTT_IDENTIFIANT "_climate\",\"availability\":[{\"topic\":\"" + B + "/status\"}],"
      "\"device\":{\"identifiers\":[\"" MQTT_IDENTIFIANT "\"],\"name\":\"Poêle Ravelli Dual 9\",\"manufacturer\":\"Ravelli\",\"model\":\"Dual 9 (Touch)\"},"
      "\"modes\":[\"off\",\"heat\"],\"mode_state_topic\":\"" + B + "/running/state\",\"mode_state_template\":\"{{ 'heat' if value=='ON' else 'off' }}\","
      "\"mode_command_topic\":\"" + B + "/power/set\",\"mode_command_template\":\"{{ 'ON' if value=='heat' else 'OFF' }}\","
      "\"action_topic\":\"" + B + "/running/state\",\"action_template\":\"{{ 'heating' if value=='ON' else 'off' }}\","
      "\"temperature_state_topic\":\"" + B + "/setpoint/state\",\"temperature_command_topic\":\"" + B + "/setpoint/set\",\"current_temperature_topic\":\"" + B + "/room_temp_seen/state\","
      "\"min_temp\":7,\"max_temp\":35,\"temp_step\":1,\"temperature_unit\":\"C\",\"precision\":1.0," +
      (boVentilation ? std::string("\"fan_modes\":[\"auto\",\"0\",\"1\",\"2\",\"3\",\"4\",\"5\"],\"fan_mode_state_topic\":\"" + B + "/fan_power/state\",\"fan_mode_state_template\":\"{{ 'auto' if value=='6' else value }}\",\"fan_mode_command_topic\":\"" + B + "/fan_power/set\",\"fan_mode_command_template\":\"{{ 6 if value=='auto' else value }}\",") : std::string()) +
      "\"preset_modes\":[\"Puissance 1\",\"Puissance 2\",\"Puissance 3\",\"Puissance 4\",\"Puissance 5\"],\"preset_mode_state_topic\":\"" + B + "/heat_power/state\",\"preset_mode_value_template\":\"{{ 'Puissance ' ~ value }}\","
      "\"preset_mode_command_topic\":\"" + B + "/heat_power/set\",\"preset_mode_command_template\":\"{{ value.split(' ')[1] if ' ' in value else states('number.poele_ravelli_dual_9_puissance_de_chauffe') | int(3) }}\"}";
  }
  std::string blocAppareil() {
    std::string strVersion = m_oMaitre.m_oEtat.boVersionCarteOk ? std::string(",\"sw\":\"") + rv::echapperJson(m_oMaitre.m_oEtat.acVersionCarte) + "\"" : "";
    return "\"dev\":{\"ids\":[\"" MQTT_IDENTIFIANT "\"],\"name\":\"Poêle Ravelli Dual 9\",\"mf\":\"Ravelli\",\"mdl\":\"Dual 9 (Touch)\"" + strVersion + "}";
  }
  std::string chargeDecouverte(const SEntite& oEntite) {
    std::string strTopic = std::string(MQTT_BASE) + "/" + oEntite.strIdentifiant;
    std::string strCharge = "{\"name\":\"" + rv::echapperJson(oEntite.strNom) + "\",\"uniq_id\":\"" MQTT_IDENTIFIANT "_" + oEntite.strIdentifiant + "\"," + disponibiliteEntite(oEntite.strIdentifiant, oEntite.strComposant) + blocAppareil();
    if (oEntite.fnValeur) strCharge += ",\"stat_t\":\"" + strTopic + "/state\"";
    if (oEntite.fnCommande) strCharge += ",\"cmd_t\":\"" + strTopic + "/set\"";
    if (oEntite.strComposant == "switch" || oEntite.strComposant == "binary_sensor") { strCharge += ",\"pl_on\":\"ON\",\"pl_off\":\"OFF\""; if (oEntite.strComposant == "switch") strCharge += ",\"stat_on\":\"ON\",\"stat_off\":\"OFF\""; }
    if (oEntite.strComposant == "button") strCharge += ",\"pl_prs\":\"PRESS\"";
    if (oEntite.fnAttributs) strCharge += ",\"json_attr_t\":\"" + strTopic + "/attr\"";
    return strCharge + oEntite.strExtra + "}";
  }

  // ---------------------------------------------------------------------------------------
  //  MQTT
  // ---------------------------------------------------------------------------------------
  void connecterMqttSiBesoin() {
    if (m_oReseau.strMqttHote.empty() || m_oMqtt.connected() || WiFi.status() != WL_CONNECTED || millis() - m_uiDernierEssaiMqtt < 10000) return;
    m_uiDernierEssaiMqtt = millis();
    bool boAnonyme = m_oReseau.strMqttUtilisateur.empty();
    if (m_oMqtt.connect(m_oReseau.strNomHote.c_str(), boAnonyme ? nullptr : m_oReseau.strMqttUtilisateur.c_str(), boAnonyme ? nullptr : m_oReseau.strMqttMotDePasse.c_str(), MQTT_BASE "/status", 1, true, "offline")) {
      m_oMqtt.publish(MQTT_BASE "/status", "online", true);
      publierTableAlarmes(); m_oMqtt.publish(MQTT_BASE "/alarm_table/attr", "", true);   // table retenue ; l'ancien sujet d'attributs de la v0.65 est effacé
      for (auto& rEntite : m_voEntites) if (rEntite.fnCommande) m_oMqtt.subscribe((std::string(MQTT_BASE) + "/" + rEntite.strIdentifiant + "/set").c_str());
      m_oMqtt.subscribe(MQTT_BASE "/room_temp/set");
      m_strTopicAmbianteAbonne = m_oReglages.strTopicAmbiante; if (!m_strTopicAmbianteAbonne.empty()) m_oMqtt.subscribe(m_strTopicAmbianteAbonne.c_str());
      m_uiIndexDecouverte = 0; m_boDecouverteFaite = false; m_iPoeleEnLigne = -1;
      for (auto& rEntite : m_voEntites) { rEntite.strDernierePublication.clear(); rEntite.strDerniersAttributs.clear(); }
    }
  }
  void reabonnerAmbiante() {
    if (!m_oMqtt.connected()) return;
    if (!m_strTopicAmbianteAbonne.empty()) m_oMqtt.unsubscribe(m_strTopicAmbianteAbonne.c_str());
    m_strTopicAmbianteAbonne = m_oReglages.strTopicAmbiante; if (!m_strTopicAmbianteAbonne.empty()) m_oMqtt.subscribe(m_strTopicAmbianteAbonne.c_str());
  }
  // Message MQTT reçu : température ambiante externe (Zigbee, etc.) ou commande d'une entité.
  void surMessageMqtt(char* pcTopic, uint8_t* pbyCharge, unsigned int uiNb) {
    std::string strTopic = pcTopic, strCharge((char*)pbyCharge, uiNb);
    if (!m_strTopicAmbianteAbonne.empty() && strTopic == m_strTopicAmbianteAbonne) {
      double dValeur = NAN;
      if (m_oReglages.strCleAmbiante.empty()) dValeur = atof(strCharge.c_str());
      else { size_t uiCle = strCharge.find("\"" + m_oReglages.strCleAmbiante + "\""); if (uiCle != std::string::npos) { size_t uiDeuxPoints = strCharge.find(':', uiCle); if (uiDeuxPoints != std::string::npos) dValeur = atof(strCharge.c_str() + uiDeuxPoints + 1); } }
      if (!isnan(dValeur) && dValeur > -40 && dValeur < 80) { CVerrou oVerrou(m_hMutex); m_oMaitre.definirAmbiante((float)dValeur); }
      return;
    }
    if (strTopic == MQTT_BASE "/room_temp/set") { CVerrou oVerrou(m_hMutex); m_oMaitre.definirAmbiante((float)atof(strCharge.c_str())); return; }
    for (auto& rEntite : m_voEntites) if (rEntite.fnCommande && strTopic == std::string(MQTT_BASE) + "/" + rEntite.strIdentifiant + "/set") { rEntite.fnCommande(strCharge); rEntite.uiDatePublication = 0; return; }
  }
  void publierMqtt() {
    if (!m_oMqtt.connected()) return;
    int iPoele; { CVerrou oVerrou(m_hMutex); iPoele = poeleRepond() ? 1 : 0; }
    if (iPoele != m_iPoeleEnLigne) { m_oMqtt.publish(MQTT_BASE "/poele", iPoele ? "online" : "offline", true); m_iPoeleEnLigne = iPoele; }   // disponibilité des entités du poêle
    if (!m_boDecouverteFaite) {   // quelques entités par tour pour ne pas bloquer le reste
      for (int iNb = 0; iNb < 4 && m_uiIndexDecouverte < m_voEntites.size(); iNb++, m_uiIndexDecouverte++) {
        SEntite& rEntite = m_voEntites[m_uiIndexDecouverte];
        m_oMqtt.publish(("homeassistant/" + rEntite.strComposant + "/" MQTT_IDENTIFIANT "/" + rEntite.strIdentifiant + "/config").c_str(), chargeDecouverte(rEntite).c_str(), true);
      }
      if (m_uiIndexDecouverte >= m_voEntites.size()) { for (const std::string& rSujet : m_vstrEntitesMasquees) m_oMqtt.publish(rSujet.c_str(), "", true); m_oMqtt.publish("homeassistant/climate/" MQTT_IDENTIFIANT "/climate/config", chargeClimat(rv::fonctionAutorisee(m_oMaitre.m_oConfig.byProfil, rv::F_ENTITES_FUMEES_VENTIL)).c_str(), true); m_boDecouverteFaite = true; }
      return;
    }
    if (millis() - m_uiDernierBalayage < 500) return;
    m_uiDernierBalayage = millis();
    struct SPublication { size_t uiIndex; std::string strValeur, strAttributs; }; std::vector<SPublication> voAPublier;
    { CVerrou oVerrou(m_hMutex); uint32_t uiMaintenant = millis();
      for (size_t uiIndex = 0; uiIndex < m_voEntites.size(); uiIndex++) {
        SEntite& rEntite = m_voEntites[uiIndex]; if (!rEntite.fnValeur) continue;
        std::string strValeur = rEntite.fnValeur(), strAttributs = rEntite.fnAttributs ? rEntite.fnAttributs() : std::string();
        if ((!strValeur.empty() && (strValeur != rEntite.strDernierePublication || uiMaintenant - rEntite.uiDatePublication > 600000)) || (rEntite.fnAttributs && strAttributs != rEntite.strDerniersAttributs)) voAPublier.push_back({uiIndex, strValeur, strAttributs});
      } }
    for (auto& rPublication : voAPublier) {
      SEntite& rEntite = m_voEntites[rPublication.uiIndex]; std::string strTopic = std::string(MQTT_BASE) + "/" + rEntite.strIdentifiant;
      if (!rPublication.strValeur.empty()) { m_oMqtt.publish((strTopic + "/state").c_str(), rPublication.strValeur.c_str(), true); rEntite.strDernierePublication = rPublication.strValeur; rEntite.uiDatePublication = millis(); }
      if (rEntite.fnAttributs && rPublication.strAttributs != rEntite.strDerniersAttributs) { m_oMqtt.publish((strTopic + "/attr").c_str(), rPublication.strAttributs.c_str(), true); rEntite.strDerniersAttributs = rPublication.strAttributs; }
    }
  }

  // ---------------------------------------------------------------------------------------
  //  Serveur web
  // ---------------------------------------------------------------------------------------
  bool authentifie() {
    if (m_oReseau.strWebUtilisateur.empty()) return true;
    if (m_oServeur.authenticate(m_oReseau.strWebUtilisateur.c_str(), m_oReseau.strWebMotDePasse.c_str())) return true;
    m_oServeur.requestAuthentication(); return false;
  }
  std::string argumentWeb(const char* pcNom) { return std::string(m_oServeur.arg(pcNom).c_str()); }
  void envoyerJson(const std::string& strJson) { m_oServeur.sendHeader("Cache-Control", "no-store"); m_oServeur.send(200, "application/json", strJson.c_str()); }
  // ---------------------------------------------------------------------------------------
  //  Diagnostic de la liaison directe : on envoie une requête avec chaque combinaison (2e octet × façon d'émettre) et on écoute.
  //  La première où le poêle répond est enregistrée. Le thread du bus est suspendu pendant l'essai.
  // ---------------------------------------------------------------------------------------
  std::string diagnostiquerLiaison() {
    CVerrou oVerrou(m_hMutex);
    // On mesure la fiabilité de chaque façon d'émettre : 12 requêtes « état long » (21 xx 10 07 04, la plus souvent confirmée par le poêle),
    // on compte les réponses. Le poêle répond en 160 ms au plus : 300 ms d'écoute suffisent. La meilleure combinaison est enregistrée.
    // Étape 1 : 2e octet 0x51 avec les 3 modes. Étape 2 (seulement si rien n'a répondu) : 0xCC et 0x00.
    struct SEssai { uint8_t byAdresse2; uint8_t byMode; int iTentatives; };
    const SEssai aoEssais[] = {{0x51, 0, 12}, {0x51, 1, 12}, {0x51, 2, 12}, {0xCC, 1, 6}, {0x00, 1, 6}};
    const int iNbEssais = sizeof aoEssais / sizeof aoEssais[0]; const uint32_t uiBauds = m_oMaitre.m_oConfig.uiBauds;
    const uint8_t byModeAvant = m_oReseau.byModeEmission;
    m_oLiaison.ouvrir(uiBauds);
    std::string strJson = "{\"essais\":["; int iMeilleur = -1, iMeilleurScore = 0; bool boPremier = true;
    for (int iEssai = 0; iEssai < iNbEssais; iEssai++) {
      if (iEssai >= 3 && iMeilleurScore > 0) break;   // étape 2 inutile : un mode répond déjà
      m_oReseau.byModeEmission = aoEssais[iEssai].byMode;
      const rv::STrame oRequete = rv::requete::etatLong(aoEssais[iEssai].byAdresse2);
      rv::CAssembleur oAssembleur; oAssembleur.m_boAdr2Quelconque = true;
      int iOctets = 0, iPoele = 0, iEcho = 0, iAutres = 0, iReponses = 0;
      for (int iTentative = 0; iTentative < aoEssais[iEssai].iTentatives; iTentative++) {
        bool boReponse = false; delay(100);
        m_oLiaison.ecrire(oRequete.aby, oRequete.byNb);
        auto classerTrame = [&]() {
          const uint8_t* pbyTrame = oAssembleur.trame(); size_t uiNb = oAssembleur.tailleTrame();
          if (pbyTrame[0] == rv::ADRESSE_POELE) { iPoele++; boReponse = true; } else if (uiNb == oRequete.byNb && memcmp(pbyTrame, oRequete.aby, uiNb) == 0) iEcho++; else iAutres++;
        };
        for (uint32_t uiFin = millis() + 300; millis() < uiFin && !boReponse;) {
          int iOctet; while ((iOctet = m_oLiaison.lire()) >= 0) { iOctets++; if (oAssembleur.ajouterOctet((uint8_t)iOctet, millis())) classerTrame(); }
          while (oAssembleur.traiterSilence(millis(), 80)) classerTrame();
          delay(1);
        }
        if (boReponse) iReponses++;
      }
      if (!boPremier) strJson += ",";
      boPremier = false;
      strJson += "{\"a2\":" + std::to_string(aoEssais[iEssai].byAdresse2) + ",\"mode\":" + std::to_string(aoEssais[iEssai].byMode) + ",\"tentatives\":" + std::to_string(aoEssais[iEssai].iTentatives) + ",\"octets\":" + std::to_string(iOctets) + ",\"poele\":" + std::to_string(iReponses) + ",\"echo\":" + std::to_string(iEcho) + ",\"autres\":" + std::to_string(iAutres) + "}";
      if (iReponses > iMeilleurScore) { iMeilleurScore = iReponses; iMeilleur = iEssai; }
    }
    m_oReseau.byModeEmission = byModeAvant;
    if (iMeilleur >= 0) {   // la meilleure combinaison est enregistrée
      m_oReseau.byModeEmission = aoEssais[iMeilleur].byMode; m_oMemoireReseau.putUChar("txm", aoEssais[iMeilleur].byMode);
      m_oMaitre.m_oConfig.byAdresse2 = aoEssais[iMeilleur].byAdresse2; m_oMemoireReglages.putUChar("a2", aoEssais[iMeilleur].byAdresse2);
      m_oMaitre.m_oJournal.ajouterEvenement(millis(), "test de liaison : mode d'émission " + std::to_string(aoEssais[iMeilleur].byMode) + " et 2e octet " + rv::versHexa(&aoEssais[iMeilleur].byAdresse2, 1) + " enregistrés (mode avant : " + std::to_string(byModeAvant) + ")");
    }
    else m_oMaitre.m_oJournal.ajouterEvenement(millis(), "test de liaison : aucune réponse du poêle, réglages inchangés");
    m_strDernierTest = strJson + "],\"trouve\":" + std::to_string(iMeilleur >= 0 ? aoEssais[iMeilleur].byAdresse2 : -1) + ",\"mode\":" + std::to_string(iMeilleur >= 0 ? aoEssais[iMeilleur].byMode : -1) + "}";   // gardé pour l'attribut du capteur « mode d'émission »
    return m_strDernierTest;
  }

  // ---------------------------------------------------------------------------------------
  //  Analyse du signal brut sur la broche RX, indépendante de la polarité et du découpage en octets : pendant uiSecondes (8 à 120 s,
  //  par tranches de 2 s) on mesure la largeur des impulsions. Un vrai signal à 4800 bauds a des impulsions multiples de 208 µs
  //  (« calées ») ; le bruit d'un récepteur sans porteuse a des largeurs quelconques (environ 30 % calées). Appuyer sur la
  //  télécommande pendant l'analyse doit faire monter le taux d'au moins une tranche.
  // ---------------------------------------------------------------------------------------
  std::string analyserSignalRadio(uint32_t uiSecondes) {
    CVerrou oVerrou(m_hMutex);
    if (uiSecondes < 8) uiSecondes = 8; if (uiSecondes > 120) uiSecondes = 120;
    const uint32_t uiNbTranches = uiSecondes / 2; const uint32_t uiBauds = m_oMaitre.m_oConfig.uiBauds; const float fBit = 1000000.0f / (float)(uiBauds ? uiBauds : 4800);
    Serial2.end(); pinMode(m_oReseau.byBrocheRx, INPUT); digitalWrite(m_oReseau.byBrocheDirection, m_oReseau.byNiveauDirection ? LOW : HIGH);   // réception
    // Une trame de la télécommande ne dure que quelques dizaines de ms : mesurée sur 2 s elle se noierait dans le bruit.
    // On mesure donc par fenêtres de 50 ms, et chaque tranche de 2 s garde sa MEILLEURE fenêtre (au moins 20 fronts).
    const uint32_t uiFenetreUs = 50000UL, uiFrontsMini = 20;
    std::vector<uint32_t> vuiFronts(uiNbTranches, 0), vuiCales(uiNbTranches, 0), vuiTotal(uiNbTranches, 0);
    const uint32_t uiDebut = micros(); uint32_t uiDernierFront = uiDebut, uiDernierRepos = uiDebut; int iPrecedent = digitalRead(m_oReseau.byBrocheRx);
    uint32_t uiFenetre = 0, uiFrontsFenetre = 0, uiCalesFenetre = 0;
    auto cloreFenetre = [&]() {
      uint32_t uiTranche = (uiFenetre * uiFenetreUs) / 2000000UL; if (uiTranche >= uiNbTranches) uiTranche = uiNbTranches - 1;
      vuiTotal[uiTranche] += uiFrontsFenetre;
      if (uiFrontsFenetre >= uiFrontsMini && (uint64_t)uiCalesFenetre * (vuiFronts[uiTranche] ? vuiFronts[uiTranche] : 1) > (uint64_t)vuiCales[uiTranche] * uiFrontsFenetre) { vuiFronts[uiTranche] = uiFrontsFenetre; vuiCales[uiTranche] = uiCalesFenetre; }
      uiFrontsFenetre = 0; uiCalesFenetre = 0;
    };
    for (;;) {
      uint32_t uiMaintenant = micros(); if (uiMaintenant - uiDebut >= uiSecondes * 1000000UL) break;
      if (uiMaintenant - uiDernierRepos > 500000UL) { delay(1); uiDernierRepos = micros(); continue; }   // laisse respirer le Wi-Fi et le chien de garde
      uint32_t uiNumeroFenetre = (uiMaintenant - uiDebut) / uiFenetreUs; if (uiNumeroFenetre != uiFenetre) { cloreFenetre(); uiFenetre = uiNumeroFenetre; }
      int iNiveau = digitalRead(m_oReseau.byBrocheRx); if (iNiveau == iPrecedent) continue;
      float fLargeur = (float)(uiMaintenant - uiDernierFront); uiDernierFront = uiMaintenant; iPrecedent = iNiveau;
      uiFrontsFenetre++;
      if (fLargeur < fBit * 0.6f) continue;
      float fNbBits = fLargeur / fBit; float fEcart = fabsf(fNbBits - roundf(fNbBits));
      if (fNbBits <= 10.0f && fEcart <= 0.15f) uiCalesFenetre++;
    }
    cloreFenetre();
    m_oLiaison.ouvrir(uiBauds);
    std::string strJson = "{\"tranches\":[";
    for (uint32_t uiTranche = 0; uiTranche < uiNbTranches; uiTranche++) {
      if (uiTranche) strJson += ",";
      strJson += "[" + std::to_string(vuiFronts[uiTranche]) + "," + std::to_string(vuiCales[uiTranche]) + "," + std::to_string(vuiTotal[uiTranche]) + "]";
    }
    return strJson + "]}";
  }

  std::string reponseCommande(const std::string& strErreur) { return strErreur.empty() ? std::string("{\"ok\":true}") : "{\"ok\":false,\"err\":\"" + rv::echapperJson(strErreur) + "\"}"; }

  std::string statistiquesWeb() {
    CVerrou oVerrou(m_hMutex); std::string strJson = rv::statistiquesEnJson(m_oMaitre, millis()); strJson.pop_back();
    const rv::SConfigBus& oBus = m_oMaitre.m_oConfig;
    strJson += ",\"mode\":\"" + std::string(oBus.boMaitre ? (oBus.boRelectures ? "maître" : "maître (sans relectures)") : "espion") + " – 0x" + rv::versHexa(&oBus.byAdresse2, 1) + "\",\"wifi\":" + std::to_string(WiFi.RSSI()) + ",\"mqtt\":" + (m_oMqtt.connected() ? "true" : "false") + "}";
    return strJson;
  }

  // Exécute une commande venue de la page de debug. Renvoie le message d'erreur éventuel.
  std::string executerCommandeWeb() {
    std::string strCommande = argumentWeb("c"), strErreur;
    if (strCommande == "reboot") { m_boRedemarrer = true; return ""; }
    CVerrou oVerrou(m_hMutex); rv::CMaitre& oMaitre = m_oMaitre;
    int iValeur = atoi(argumentWeb("v").c_str());
    if (strCommande == "power") strErreur = oMaitre.commandeMarche(argumentWeb("on") == "1");
    else if (strCommande == "toggle") strErreur = oMaitre.commandeBascule(true);
    else if (strCommande == "setpoint") strErreur = oMaitre.commandeConsigne(iValeur);
    else if (strCommande == "heat") strErreur = oMaitre.commandePuissance(iValeur);
    else if (strCommande == "fan") strErreur = oMaitre.commandeVentilation(iValeur);
    else if (strCommande == "screw") strErreur = oMaitre.commandeChargerVis();
    else if (strCommande == "refresh") oMaitre.toutRelire();
    else if (strCommande == "refresh_status") oMaitre.relireStatut();
    else if (strCommande == "alarms") strErreur = oMaitre.commandeLireAlarmes();
    else if (strCommande == "room") oMaitre.definirAmbiante((float)atof(argumentWeb("v").c_str()));
    else if (strCommande == "chrono_en") strErreur = oMaitre.commandeChrono(argumentWeb("on") == "1");
    else if (strCommande == "comfort_en") strErreur = oMaitre.commandeConfort(argumentWeb("on") == "1");
    else if (strCommande == "comfort_delay") strErreur = oMaitre.commandeRetardConfort(iValeur);
    else if (strCommande == "comfort_delta") strErreur = oMaitre.commandeEcartConfort(iValeur);
    else if (strCommande == "param_r") strErreur = oMaitre.commandeLireParametre((uint8_t)strtoul(argumentWeb("x").c_str(), nullptr, 16));
    else if (strCommande == "param_w") strErreur = oMaitre.commandeEcrireParametre((uint8_t)strtoul(argumentWeb("x").c_str(), nullptr, 16), (uint8_t)iValeur);
    else if (strCommande == "raw") strErreur = oMaitre.commandeTrameBrute(argumentWeb("hex"), argumentWeb("crc") == "1", argumentWeb("rep") == "1", argumentWeb("pre") == "1");
    else if (strCommande == "chrono") {
      uint8_t byDebut, byFin; int iNumero = atoi(argumentWeb("n").c_str()); const rv::SChrono& rAncien = oMaitre.m_oEtat.aoChrono[iNumero >= 1 && iNumero <= 4 ? iNumero : 0];
      if (!texteEnHeure(argumentWeb("start"), byDebut) || !texteEnHeure(argumentWeb("end"), byFin)) strErreur = "heures au format HH:MM";
      else strErreur = oMaitre.commandeEcrireChrono(iNumero, byDebut, byFin, texteEnJours(argumentWeb("days")), atoi(argumentWeb("power").c_str()), atoi(argumentWeb("sp").c_str()), rAncien.boValide ? rAncien.byInconnu1 : 0x14, rAncien.boValide ? rAncien.byInconnu2 : 0x14, atoi(argumentWeb("fan").c_str()));
    }
    else if (strCommande == "sync_time") { struct tm oHeure; if (!getLocalTime(&oHeure, 0)) strErreur = "heure du module pas encore synchronisée (NTP)"; else strErreur = oMaitre.commandeEcrireDate(oHeure.tm_year + 1900, oHeure.tm_mon + 1, oHeure.tm_mday, oHeure.tm_wday == 0 ? 7 : oHeure.tm_wday, oHeure.tm_hour, oHeure.tm_min); }
    else strErreur = "commande inconnue : " + strCommande;
    return strErreur;
  }

  void declarerPagesWeb() {
    WebServer& oServeur = m_oServeur;
    oServeur.on("/", HTTP_GET, [this] { if (!authentifie()) return; if (m_boPointAcces && WiFi.status() != WL_CONNECTED) { m_oServeur.sendHeader("Location", "/config", true); m_oServeur.send(302, "text/plain", ""); return; } m_oServeur.send_P(200, "text/html; charset=utf-8", PAGE_DEBUG); });
    oServeur.on("/api/state", HTTP_GET, [this] { if (!authentifie()) return; CVerrou oVerrou(m_hMutex); envoyerJson(rv::etatEnJson(m_oMaitre.m_oEtat)); });
    oServeur.on("/api/log", HTTP_GET, [this] { if (!authentifie()) return; CVerrou oVerrou(m_hMutex); envoyerJson(rv::journalEnJson(m_oMaitre.m_oJournal, (uint32_t)atol(argumentWeb("after").c_str()), 60)); });
    oServeur.on("/api/unknown", HTTP_GET, [this] { if (!authentifie()) return; CVerrou oVerrou(m_hMutex); envoyerJson(m_oMaitre.m_oInconnues.enJson(0, argumentWeb("tri") == "cmd")); });   // toutes les trames inconnues gardées (tri=cmd : par octet de commande puis fréquence)
    oServeur.on("/api/unknown.csv", HTTP_GET, [this] { if (!authentifie()) return; std::string strCsv; { CVerrou oVerrou(m_hMutex); strCsv = m_oMaitre.m_oInconnues.enCsv(); } m_oServeur.sendHeader("Content-Disposition", "attachment; filename=trames_inconnues.csv"); m_oServeur.send(200, "text/csv", strCsv.c_str()); });
    oServeur.on("/api/stats", HTTP_GET, [this] { if (!authentifie()) return; envoyerJson(statistiquesWeb()); });
    oServeur.on("/api/csv", HTTP_GET, [this] { if (!authentifie()) return; std::string strCsv; { CVerrou oVerrou(m_hMutex); strCsv = rv::exportCsv(m_oMaitre.m_oJournal, m_oMaitre.m_oConfig.uiBauds); } m_oServeur.sendHeader("Content-Disposition", "attachment; filename=ravelli.csv"); m_oServeur.send(200, "text/csv", strCsv.c_str()); });
    oServeur.on("/api/config", HTTP_GET, [this] { if (!authentifie()) return; CVerrou oVerrou(m_hMutex); envoyerJson(reglagesEnJson()); });
    oServeur.on("/api/config", HTTP_POST, [this] { if (!authentifie()) return; { CVerrou oVerrou(m_hMutex); appliquerReglages(); } envoyerJson("{\"ok\":true}"); });
    oServeur.on("/api/cmd", HTTP_POST, [this] { if (!authentifie()) return; envoyerJson(reponseCommande(executerCommandeWeb())); });
    declarerPortail();
  }

  // ---------------------------------------------------------------------------------------
  //  Portail de configuration, point d'accès de secours et mise à jour du programme par le Wi-Fi
  // ---------------------------------------------------------------------------------------
  std::string nomPointAcces() {
    unsigned auiMac[6] = {0}; std::string strMac = WiFi.macAddress().c_str(); sscanf(strMac.c_str(), "%x:%x:%x:%x:%x:%x", &auiMac[0], &auiMac[1], &auiMac[2], &auiMac[3], &auiMac[4], &auiMac[5]);
    char acNom[32]; snprintf(acNom, sizeof acNom, "Ravelli-Dual9-%02X%02X", auiMac[4], auiMac[5]); return acNom;
  }
  void demarrerPointAcces(bool boForce) {
    if (m_boPointAcces) { m_boPointAccesForce = m_boPointAccesForce || boForce; return; }
    WiFi.mode(WIFI_AP_STA); WiFi.setSleep(false); WiFi.softAP(nomPointAcces().c_str());
    m_oDns.start(53, "*", WiFi.softAPIP()); m_boPointAcces = true; m_boPointAccesForce = boForce; m_uiDebutPointAcces = millis();
    Serial.printf("point d'accès : %s -> http://%s/\n", nomPointAcces().c_str(), WiFi.softAPIP().toString().c_str());
  }
  void arreterPointAcces() { if (!m_boPointAcces) return; m_oDns.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); WiFi.setSleep(false); m_boPointAcces = false; m_boPointAccesForce = false; }

  std::string infosEnJson() {
    bool boConnecte = WiFi.status() == WL_CONNECTED;
    std::string strJson = std::string("{\"ver\":\"") + PROJET_VERSION + "\",\"build\":\"" + PROJET_COMPILATION + "\",\"chip\":\"" + ESP.getChipModel() + "\",\"rev\":" + std::to_string(ESP.getChipRevision()) + ",\"cores\":" + std::to_string(ESP.getChipCores());
    strJson += ",\"heap\":" + std::to_string(ESP.getFreeHeap()) + ",\"sketch\":" + std::to_string(ESP.getSketchSize()) + ",\"free\":" + std::to_string(ESP.getFreeSketchSpace());
    strJson += ",\"mac\":\"" + std::string(WiFi.macAddress().c_str()) + "\",\"host\":\"" + rv::echapperJson(m_oReseau.strNomHote) + "\",\"sta\":" + (boConnecte ? "true" : "false") + ",\"ssid\":\"" + rv::echapperJson(m_oReseau.strSsid) + "\",\"rssi\":" + std::to_string(WiFi.RSSI());
    strJson += ",\"ip\":\"" + std::string(WiFi.localIP().toString().c_str()) + "\",\"ap\":" + (m_boPointAcces ? "true" : "false") + ",\"apip\":\"" + std::string(WiFi.softAPIP().toString().c_str()) + "\"";
    strJson += ",\"mh\":\"" + rv::echapperJson(m_oReseau.strMqttHote) + "\",\"mqtt\":" + (m_oMqtt.connected() ? "true" : "false") + ",\"mst\":" + std::to_string(m_oMqtt.state()) + ",\"baud\":" + std::to_string(m_oMaitre.m_oConfig.uiBauds) + ",\"up\":" + std::to_string(millis() / 1000) + "}";
    return strJson;
  }
  std::string reseauxEnJson() {
    int iNb = WiFi.scanComplete();
    if (iNb == -2) { WiFi.scanNetworks(true); return "{\"done\":false}"; }   // pas de scan en cours : on le lance
    if (iNb == -1) return "{\"done\":false}";
    std::string strJson = "{\"done\":true,\"nets\":["; bool boPremier = true;
    for (int iIndice = 0; iIndice < iNb && iIndice < 30; iIndice++) {
      std::string strNom = WiFi.SSID(iIndice).c_str(); if (strNom.empty()) continue;
      strJson += std::string(boPremier ? "" : ",") + "{\"s\":\"" + rv::echapperJson(strNom) + "\",\"r\":" + std::to_string(WiFi.RSSI(iIndice)) + ",\"e\":" + (WiFi.encryptionType(iIndice) != WIFI_AUTH_OPEN ? "true" : "false") + "}"; boPremier = false;
    }
    WiFi.scanDelete(); return strJson + "]}";
  }

  void declarerPortail() {
    WebServer& oServeur = m_oServeur;
    oServeur.on("/config", HTTP_GET, [this] { if (!authentifie()) return; m_oServeur.send_P(200, "text/html; charset=utf-8", PAGE_CONFIGURATION); });
    oServeur.on("/api/net", HTTP_GET, [this] { if (!authentifie()) return; envoyerJson(configReseauEnJson(m_oReseau)); });
    oServeur.on("/api/net", HTTP_POST, [this] {
      if (!authentifie()) return;
      std::string strErreur = appliquerConfigReseau(m_oReseau, m_oMemoireReseau, [this](const char* pcNom) { return argumentWeb(pcNom); });
      if (!strErreur.empty()) { envoyerJson("{\"ok\":false,\"err\":\"" + rv::echapperJson(strErreur) + "\"}"); return; }
      envoyerJson("{\"ok\":true}"); m_boRedemarrer = true;
    });
    oServeur.on("/api/info", HTTP_GET, [this] { if (!authentifie()) return; envoyerJson(infosEnJson()); });
    oServeur.on("/api/scan", HTTP_GET, [this] { if (!authentifie()) return; envoyerJson(reseauxEnJson()); });
    oServeur.on("/api/diag", HTTP_POST, [this] { if (!authentifie()) return; envoyerJson(diagnostiquerLiaison()); });
    oServeur.on("/api/scope", HTTP_POST, [this] { if (!authentifie()) return; envoyerJson(analyserSignalRadio((uint32_t)atol(argumentWeb("s").c_str()))); });
    oServeur.on("/api/reboot", HTTP_POST, [this] { if (!authentifie()) return; envoyerJson("{\"ok\":true}"); m_boRedemarrer = true; });
    oServeur.on("/api/factory", HTTP_POST, [this] { if (!authentifie()) return; m_oMemoireReseau.clear(); m_oMemoireReglages.clear(); envoyerJson("{\"ok\":true}"); m_boRedemarrer = true; });
    // Mise à jour du programme par le Wi-Fi : on envoie le fichier .bin compilé (Arduino IDE : Croquis > Exporter le binaire compilé).
    oServeur.on("/update", HTTP_POST, [this] {
      if (!authentifie()) return;
      bool boReussi = m_boMiseAJourOk && !Update.hasError(); envoyerJson(boReussi ? "{\"ok\":true}" : "{\"ok\":false}"); if (boReussi) m_boRedemarrer = true;
    }, [this] {
      HTTPUpload& rEnvoi = m_oServeur.upload();
      if (rEnvoi.status == UPLOAD_FILE_START) { m_boMiseAJourOk = !m_oReseau.strWebUtilisateur.empty() ? m_oServeur.authenticate(m_oReseau.strWebUtilisateur.c_str(), m_oReseau.strWebMotDePasse.c_str()) : true; if (m_boMiseAJourOk) m_boMiseAJourOk = Update.begin(UPDATE_SIZE_UNKNOWN); }
      else if (rEnvoi.status == UPLOAD_FILE_WRITE) { if (m_boMiseAJourOk && Update.write(rEnvoi.buf, rEnvoi.currentSize) != rEnvoi.currentSize) m_boMiseAJourOk = false; }
      else if (rEnvoi.status == UPLOAD_FILE_END) { if (m_boMiseAJourOk && !Update.end(true)) m_boMiseAJourOk = false; }
      else if (rEnvoi.status == UPLOAD_FILE_ABORTED) { Update.end(); m_boMiseAJourOk = false; }
    });
    // Portail captif : tout ce qui n'est pas connu (tests de connectivité Android/iOS/Windows) renvoie vers la configuration.
    oServeur.onNotFound([this] { std::string strLieu = "http://" + std::string(WiFi.softAPIP().toString().c_str()) + "/config"; m_oServeur.sendHeader("Location", strLieu.c_str(), true); m_oServeur.send(302, "text/plain", ""); });
  }

  // Maintien du Wi-Fi, point d'accès de secours et bouton BOOT.
  void surveillerReseau() {
    bool boConnecte = WiFi.status() == WL_CONNECTED;
    if (boConnecte) m_uiPerteReseau = 0; else if (!m_uiPerteReseau) m_uiPerteReseau = millis() | 1;
    if (!boConnecte && !m_oReseau.strSsid.empty() && millis() - m_uiDernierEssaiWifi > 15000) { m_uiDernierEssaiWifi = millis(); WiFi.disconnect(); WiFi.begin(m_oReseau.strSsid.c_str(), m_oReseau.strMotDePasseWifi.c_str()); }   // reconnexion complète (la simple reconnexion reste parfois bloquée)
    if (!boConnecte && m_uiPerteReseau && !m_boPointAcces && millis() - m_uiPerteReseau > DELAI_PERTE_RESEAU_AP_MS) demarrerPointAcces(false);   // réseau perdu depuis plus de 2 min : point d'accès de secours
    if (!boConnecte) m_uiDebutConnecte = 0;
    else if (!m_uiDebutConnecte) m_uiDebutConnecte = millis();
    if (m_boPointAcces) { m_oDns.processNextRequest(); if (!m_boPointAccesForce && m_uiDebutConnecte && millis() - m_uiDebutConnecte > DELAI_ARRET_AP_MS) arreterPointAcces(); }
    bool boAppui = digitalRead(BROCHE_BOUTON_BOOT) == LOW;
    if (boAppui && !m_boBoutonAppuye) { m_boBoutonAppuye = true; m_uiDebutAppui = millis(); }
    if (!boAppui) m_boBoutonAppuye = false;
    if (m_boBoutonAppuye) {
      uint32_t uiDuree = millis() - m_uiDebutAppui;
      if (uiDuree > DUREE_APPUI_USINE_MS) { m_oMemoireReseau.clear(); m_oMemoireReglages.clear(); m_boRedemarrer = true; }
      else if (uiDuree > DUREE_APPUI_AP_MS && !m_boPointAcces) demarrerPointAcces(true);
    }
  }

  // Met l'horloge du poêle à l'heure du module (NTP). La lecture de l'horloge faisant bipper le poêle, elle n'a lieu que :
  //  - au démarrage du module (une fois) : corrigée seulement si l'écart est de 5 minutes ou plus ;
  //  - 30 minutes après un changement d'heure (été/hiver), même la nuit : corrigée si l'écart dépasse 1 minute ;
  //  - une fois par jour à 10 h : corrigée si l'écart dépasse 1 minute.
  void synchroniserHeurePoele() {
    if (!m_oReglages.boSynchroHeure) return;
    struct tm oHeure; const bool boHeureOk = getLocalTime(&oHeure, 0);
    CVerrou oVerrou(m_hMutex); const rv::SEtat& oEtat = m_oMaitre.m_oEtat;
    if (m_boLectureDemandee) {   // une lecture est en attente de réponse : on compare dès qu'elle est arrivée
      if (oEtat.uiNbDateLues <= m_uiNbDateAvant || m_oMaitre.nbEnAttente() > 3) return;
      m_boLectureDemandee = false; if (!boHeureOk) return;
      struct tm oHeurePoele = {}; oHeurePoele.tm_year = 100 + oEtat.byDateAn; oHeurePoele.tm_mon = oEtat.byDateMois - 1; oHeurePoele.tm_mday = oEtat.byDateJour; oHeurePoele.tm_hour = oEtat.byDateHeure; oHeurePoele.tm_min = oEtat.byDateMinute; oHeurePoele.tm_isdst = -1;
      struct tm oHeureModule = oHeure; const double dEcart = difftime(mktime(&oHeureModule), mktime(&oHeurePoele));
      if (fabs(dEcart) >= m_iSeuilEcartS) m_oMaitre.commandeEcrireDate(oHeure.tm_year + 1900, oHeure.tm_mon + 1, oHeure.tm_mday, oHeure.tm_wday == 0 ? 7 : oHeure.tm_wday, oHeure.tm_hour, oHeure.tm_min);
      return;
    }
    if (!boHeureOk) return;
    if (m_iJourVerifie == -2) m_iJourVerifie = oHeure.tm_hour >= 10 ? oHeure.tm_yday : -1;   // la lecture du démarrage vaut vérification du jour si l'on est déjà passé 10 h
    if (m_iEtePrecedent >= 0 && oHeure.tm_isdst != m_iEtePrecedent) { m_boChangementHeure = true; m_uiEcheanceChangement = millis() + DELAI_APRES_CHANGEMENT_HEURE_MS; }
    m_iEtePrecedent = oHeure.tm_isdst;
    bool boDemande = false;
    if (m_boChangementHeure && (int32_t)(millis() - m_uiEcheanceChangement) >= 0) { m_boChangementHeure = false; boDemande = true; }
    else if (oHeure.tm_hour == 10 && oHeure.tm_yday != m_iJourVerifie) { m_iJourVerifie = oHeure.tm_yday; boDemande = true; }
    if (boDemande) { m_uiNbDateAvant = oEtat.uiNbDateLues; m_iSeuilEcartS = 60; m_boLectureDemandee = true; m_oMaitre.relireHeure(); }
  }
};

// =============================================================================================
//  Maître du bus : le module joue le rôle de la télécommande.
//  Contient aussi : le mode espion, le journal des trames, les statistiques et toutes les commandes.
//  Aucune dépendance à Arduino : se teste sur PC avec un poêle simulé.
// =============================================================================================
#pragma once
#include "ravelli_protocole.h"
#include "registre_inconnues.h"
#include "profils_poele.h"
#include <deque>
#include <functional>
#include <math.h>
#include <time.h>

namespace rv {

// Accès au bus série. Le firmware fournit la vraie liaison, les tests fournissent un poêle simulé.
class IBus {
 public:
  virtual ~IBus() {}
  virtual void ecrire(const uint8_t* pbyDonnees, size_t uiNb) = 0;
  virtual int lire() = 0;              // un octet reçu, ou -1 s'il n'y en a pas
  virtual uint32_t maintenant() = 0;   // horloge en ms
};

// Sens d'une entrée du journal (ces valeurs sont aussi utilisées par la page web).
enum EDirection : uint8_t { E_DIR_EMISSION = 0, E_DIR_RECEPTION = 1, E_DIR_ECHO = 2, E_DIR_BRUIT = 3, E_DIR_REQUETE = 4, E_DIR_EVENEMENT = 5, E_DIR_SANS_REPONSE = 6 };
enum EDrapeau : uint8_t { E_DRAPEAU_CRC = 1, E_DRAPEAU_INCONNUE = 2, E_DRAPEAU_SPONTANEE = 4, E_DRAPEAU_MANUELLE = 8 };

struct SEntreeJournal {
  uint32_t uiNumero = 0, uiDebut = 0, uiFin = 0; uint8_t byDirection = 0, byNb = 0, byDrapeaux = 0; int16_t sRtt = -1;
  uint8_t aby[TAILLE_MAX_TRAME]; char acDescription[112];
};

// Journal circulaire des trames échangées (les plus anciennes sont écrasées).
class CJournal {
 public:
  explicit CJournal(size_t uiCapacite = 300) : m_voEntrees(uiCapacite) {}
  uint32_t m_uiDernierNumero = 0;
  SEntreeJournal& ajouter(uint8_t byDirection, uint32_t uiDebut, uint32_t uiFin, const uint8_t* pbyTrame, size_t uiNb, const std::string& strDescription, uint8_t byDrapeaux = 0, int iRtt = -1) {
    SEntreeJournal& oEntree = m_voEntrees[m_uiDernierNumero % m_voEntrees.size()];
    oEntree.uiNumero = ++m_uiDernierNumero; oEntree.uiDebut = uiDebut; oEntree.uiFin = uiFin; oEntree.byDirection = byDirection; oEntree.byDrapeaux = byDrapeaux; oEntree.sRtt = (int16_t)iRtt;
    oEntree.byNb = (uint8_t)(uiNb > TAILLE_MAX_TRAME ? TAILLE_MAX_TRAME : uiNb); if (uiNb) memcpy(oEntree.aby, pbyTrame, oEntree.byNb);
    strncpy(oEntree.acDescription, strDescription.c_str(), sizeof oEntree.acDescription - 1); oEntree.acDescription[sizeof oEntree.acDescription - 1] = 0;
    return oEntree;
  }
  void ajouterEvenement(uint32_t uiDate, const std::string& strTexte) { ajouter(E_DIR_EVENEMENT, uiDate, uiDate, nullptr, 0, strTexte); }
  size_t capacite() const { return m_voEntrees.size(); }
  // Entrée portant ce numéro, ou nullptr si elle a été écrasée ou n'existe pas encore.
  const SEntreeJournal* parNumero(uint32_t uiNumero) const {
    if (uiNumero == 0 || uiNumero > m_uiDernierNumero || m_uiDernierNumero - uiNumero >= m_voEntrees.size()) return nullptr;
    return &m_voEntrees[(uiNumero - 1) % m_voEntrees.size()];
  }
  uint32_t plusAncienNumero() const { return m_uiDernierNumero > m_voEntrees.size() ? m_uiDernierNumero - (uint32_t)m_voEntrees.size() + 1 : 1; }
  void vider() { m_uiDernierNumero = 0; }
 private:
  std::vector<SEntreeJournal> m_voEntrees;
};

struct SStatistiques {
  uint32_t uiEmissions = 0, uiReceptionsOk = 0, uiReceptionsInconnues = 0, uiOctetsBruit = 0, uiEvenementsBruit = 0, uiSansReponse = 0, uiRenvois = 0, uiAbandons = 0, uiTerminees = 0;
  uint32_t uiEchosOk = 0, uiInconnuesSansEntete = 0, uiAutresMaitres = 0, uiSpontanees = 0, uiRttDernier = 0, uiRttMax = 0; float fRttMoyen = 0;
};

// Réglages du bus (mémorisés par l'application).
struct SConfigBus {
  uint8_t byAdresse2 = 0x00;           // 0x00 filaire, 0x51 « mode sans fil » (note de 2022)
  bool boJournaliserBruit = false;     // journaliser le bruit radio (sinon il est seulement compté : il remplirait le journal)
  bool boAdr2Quelconque = false;       // espion : accepte n'importe quel 2e octet
  bool boMaitre = true;                // false = espion pur (n'envoie rien)
  bool boRelectures = true;            // false = n'envoie que les commandes
  uint8_t byProfil = 0;                // profil du poêle (profils_poele.h) : ce qui est permis d'envoyer ; 0 = Dual 9
  uint32_t uiDelaiReponse = 500;       // ms
  uint32_t uiSilenceAvantEmission = 80;// ms de silence sur le bus avant d'émettre
  uint32_t uiSilenceFinTrame = 80;     // ms de silence qui clôt une trame incomplète
  uint32_t uiRenvoiAmbiante = 30000;   // ms entre deux envois de la température ambiante
  uint32_t uiAgeMaxAmbiante = 900000;  // ms : au-delà, la température est périmée et n'est plus envoyée
  float fDecalageAmbiante = 0.0f;      // « ajustement de la mesure » (la télécommande le fait chez elle)
  uint8_t byEssaisMax = 2;
  uint32_t uiBauds = 4800;
};

// Une opération à envoyer au poêle (avec ce qui doit suivre en cas de succès).
struct SOperation {
  STrame oRequete; bool boAttendReponse = true; uint8_t byEssais = 0; uint8_t byDrapeaux = 0; std::string strEtiquette;
  std::vector<STrame> voSuite;                   // trames à enchaîner si succès (ex. suite ventilation, relecture)
  uint8_t byValeurAttendue = 0; bool boVerifierEcho = false;   // vérifie que la valeur écrite est bien renvoyée
  bool boSansRenvoi = false;                     // jamais renvoyée sans réponse (la bascule marche/arrêt : un renvoi pourrait la défaire)
};

class CMaitre {
 public:
  struct SDernierEnvoi { std::string strCle; uint32_t uiDate = 0, uiNb = 0; };
  std::vector<SDernierEnvoi> m_voDerniersEnvois;   // dernière émission par type de trame (pour retrouver ce qui fait bipper le poêle)
  static const size_t MAX_TYPES_ENVOYES = 100;
  CRegistreInconnues m_oInconnues;   // trames inconnues gardées (origine, nombre, dates)
  SConfigBus m_oConfig; SEtat m_oEtat; CJournal m_oJournal; SStatistiques m_oStats; CAssembleur m_oAssembleur;
  float m_fAmbiante = 0; bool m_boAmbianteConnue = false; uint32_t m_uiDateAmbiante = 0, m_uiDernierEnvoiAmbiante = 0;
  uint32_t m_uiRapideJusqua = 0, m_uiVisJusqua = 0;   // fenêtres de relecture rapide (ms)
  static const uint32_t DELAI_BASCULE_MS = 5000;      // une relecture dure au plus 6 essais x (500 ms d'attente + 300 ms de silence) : même durée pour le verrou et pour la 2e bascule
  bool m_boVerrouBascule = false; uint32_t m_uiVerrouBasculeJusqua = 0; uint8_t m_byEtatVerrou = 0;   // un nouvel appui est refusé tant que l'état n'a pas changé (5 s au plus)
  bool m_boRedemarrageEnAttente = false; uint32_t m_uiRedemarrageJusqua = 0; uint8_t m_byAlarmeVue = 0;   // après 0x1A : 2e bascule quand l'état passe à 0x00

  explicit CMaitre(size_t uiCapaciteJournal = 300) : m_oJournal(uiCapaciteJournal) {}

  // Démarre le maître sur ce bus et programme les relectures périodiques.
  void demarrer(IBus* pBus) {
    m_pBus = pBus; uint32_t uiMaintenant = pBus->maintenant(); m_oAssembleur.m_boAdr2Quelconque = m_oConfig.boAdr2Quelconque && !m_oConfig.boMaitre;
    static const struct { uint8_t byType, byArg; uint32_t uiPeriode; } TABLE[] = {
      {S_ETAT_LONG, 0, 3000}, {S_FOYER, 0, 5000}, {S_CARTE, 0, 10000},
      {S_FUMEES, 0, 10000}, {S_SYNTHESE1, 0, 60000}, {S_SYNTHESE2, 0, 60000}, {S_AFF_ALARME_SUITE, 0, 300000},   // envoyées seulement si le profil les permet (profils_poele.h) ; reçues, elles sont toujours décodées
      {S_PARAM, 0x52, 10000}, {S_PARAM, 0x53, 10000}, {S_PARAM, 0x58, 10000},
      {S_VIS_RESTE, 0, 60000}, {S_VIS_DUREE, 0, 60000}, {S_COMPTEURS, 0, 120000}, {S_DATE, 0, 300000},
      {S_CHRONOS, 0, 300000}, {S_CONFORT, 0, 300000}, {S_AFF_ALARME, 0, 300000}, {S_LISTE_ALARMES, 0, 600000},
      {S_ETAT_COURT, 0, 60000}, {S_DIVERS, 0, 3600000}};
    m_voSondages.clear(); uint32_t uiRang = 0;
    for (const auto& rLigne : TABLE) {
      SSondage oSondage; oSondage.byType = rLigne.byType; oSondage.byArg = rLigne.byArg; oSondage.uiPeriode = rLigne.uiPeriode;
      oSondage.uiDernier = uiMaintenant - rLigne.uiPeriode + 200 + uiRang * 250;   // premières lectures étalées dans le temps
      m_voSondages.push_back(oSondage); uiRang++;
    }
    m_uiDernierSurBus = uiMaintenant; m_oJournal.ajouterEvenement(uiMaintenant, "démarrage");
  }

  // Boucle principale : à appeler très souvent.
  void traiter() {
    uint32_t uiMaintenant = m_pBus->maintenant(); int iOctet;
    m_oAssembleur.m_boAdr2Quelconque = m_oConfig.boAdr2Quelconque && !m_oConfig.boMaitre;   // « tout 2e octet » : espion seulement (en maître, le bruit passerait pour des trames)
    while ((iOctet = m_pBus->lire()) >= 0) {
      // Seule une trame valide compte comme activité du bus : le bruit d'un récepteur radio sans porteuse arrive en continu et empêcherait toute émission.
      if (m_oAssembleur.ajouterOctet((uint8_t)iOctet, uiMaintenant)) { m_uiDernierSurBus = uiMaintenant; traiterTrameRecue(uiMaintenant); }
      viderBruit(uiMaintenant);
    }
    while (m_oAssembleur.traiterSilence(uiMaintenant, m_oConfig.uiSilenceFinTrame)) traiterTrameRecue(uiMaintenant);
    viderBruit(uiMaintenant);
    if (m_ePhase == PHASE_ATTENTE && uiMaintenant - m_uiDateEmission >= m_oConfig.uiDelaiReponse) traiterDelaiDepasse(uiMaintenant);
    if (m_ePhase == PHASE_LIBRE && m_oConfig.boMaitre && (int32_t)(uiMaintenant - m_uiOccupeJusqua) >= 0 && uiMaintenant - m_uiDernierSurBus >= m_oConfig.uiSilenceAvantEmission) {
      SOperation oOperation; if (choisirOperation(oOperation, uiMaintenant)) emettre(oOperation, uiMaintenant);
    }
  }

  bool occupe() const { return m_ePhase != PHASE_LIBRE || !m_dqCommandes.empty() || !m_dqLectures.empty(); }
  size_t nbEnAttente() const { return m_dqCommandes.size() + m_dqLectures.size(); }
  // Force la relecture immédiate de toutes les valeurs (même en mode passif).
  // Relit seulement l'état courant : état long, foyer, puissance (0x52), consigne (0x53). Pas de TRF ni de paramètres rares.
  static const uint32_t ECHEANCE_FORCEE_MS = 4000000UL;   // plus que la plus longue période : la relecture est due tout de suite
  void relireStatut() {
    uint32_t uiMaintenant = m_pBus->maintenant();
    for (auto& rSondage : m_voSondages) {
      const bool boStatut = rSondage.byType == S_ETAT_LONG || rSondage.byType == S_FOYER || (rSondage.byType == S_PARAM && (rSondage.byArg == 0x52 || rSondage.byArg == 0x53));
      if (boStatut) { rSondage.uiDernier = uiMaintenant - ECHEANCE_FORCEE_MS; rSondage.boUneFois = true; }   // l'état long est sinon lu une fois par minute en mode passif
    }
  }
  // Relit seulement l'horloge du poêle (lecture 0F), une fois.
  void relireHeure() { uint32_t uiMaintenant = m_pBus->maintenant(); for (auto& rSondage : m_voSondages) if (rSondage.byType == S_DATE) { rSondage.uiDernier = uiMaintenant - ECHEANCE_FORCEE_MS; rSondage.boUneFois = true; } }
  void toutRelire() { uint32_t uiMaintenant = m_pBus->maintenant(); for (auto& rSondage : m_voSondages) { rSondage.uiDernier = uiMaintenant - ECHEANCE_FORCEE_MS; rSondage.boUneFois = true; } }

  // ---- Température ambiante (donnée par Home Assistant, la télécommande n'étant plus le thermostat de la pièce) ----
  void definirAmbiante(float fTemperature) { m_fAmbiante = fTemperature; m_boAmbianteConnue = true; m_uiDateAmbiante = m_pBus ? m_pBus->maintenant() : 0; }
  bool ambianteFraiche(uint32_t uiMaintenant) const { return m_boAmbianteConnue && uiMaintenant - m_uiDateAmbiante <= m_oConfig.uiAgeMaxAmbiante; }
  uint8_t octetAmbiante() const {
    int iValeur = (int)lroundf(m_fAmbiante + m_oConfig.fDecalageAmbiante);
    return (uint8_t)(iValeur < 0 ? 0 : iValeur > 99 ? 99 : iValeur);
  }

  // ---- Commandes. Elles renvoient un message d'erreur, ou une chaîne vide si tout va bien. ----

  // La trame marche/arrêt est une bascule : jamais renvoyée automatiquement, puis l'état est relu tout de suite. Un nouvel appui est refusé
  // tant que l'état n'a pas changé, au plus DELAI_BASCULE_MS (même sans réponse du poêle), sauf si boForcer.
  std::string commandeBascule(bool boForcer = false) {
    uint32_t uiMaintenant = m_pBus->maintenant();
    if (!boForcer && m_boVerrouBascule && (int32_t)(uiMaintenant - m_uiVerrouBasculeJusqua) < 0) return "bascule en cours : état du poêle pas encore relu";
    SOperation oBascule = creerOperation(requete::marcheArret(m_oConfig.byAdresse2), "marche/arrêt"); oBascule.boSansRenvoi = true;
    ajouterCommande(oBascule, true); ajouterCommande(creerOperation(requete::etatLong(m_oConfig.byAdresse2), "lecture"), true);
    m_boVerrouBascule = true; m_uiVerrouBasculeJusqua = uiMaintenant + DELAI_BASCULE_MS; m_byEtatVerrou = m_oEtat.byEtat; m_uiRapideJusqua = uiMaintenant + 40000; return "";
  }
  // Allume ou éteint selon l'état lu. Rien n'est envoyé si le poêle est déjà dans l'état demandé.
  // L'état 8 (arrêt en cours, nettoyage final) accepte un ordre de marche : le poêle passe à l'état 1 et redémarre.
  std::string commandeMarche(bool boMarche) {
    if (!m_oEtat.boEtatOk) return "état du poêle inconnu (pas encore lu)";
    if (boMarche == etatEnMarche(m_oEtat.byEtat)) return "";
    if (boMarche && m_oEtat.byEtat == 0x1A) {   // arrêt sur erreur : une 1re bascule remet à 0x00, une 2e allume (2 bascules, voir MQTT2Ravelli)
      std::string strErreur = commandeBascule(false);
      if (strErreur.empty()) { m_boRedemarrageEnAttente = true; m_uiRedemarrageJusqua = m_pBus->maintenant() + DELAI_BASCULE_MS; }
      return strErreur;
    }
    return commandeBascule(false);
  }
  std::string commandeConsigne(int iValeur)    { return ecrireParametreVerifie(0x53, iValeur, 7, 35, "consigne"); }
  std::string commandePuissance(int iValeur)   { return ecrireParametreVerifie(0x52, iValeur, 1, 5, "puissance de chauffe"); }
  std::string commandeVentilation(int iValeur) { return ecrireParametreVerifie(0x58, iValeur, 0, 6, "ventilation", true); }
  std::string commandeChargerVis() {
    SOperation oOperation = creerOperation(requete::chargerVis(m_oConfig.byAdresse2), "chargement vis sans fin");
    oOperation.voSuite = {requete::dureeChargementVis(m_oConfig.byAdresse2), requete::resteChargementVis(m_oConfig.byAdresse2)};
    ajouterCommande(oOperation, true); m_uiVisJusqua = m_pBus->maintenant() + 90000; return "";
  }
  std::string commandeChrono(bool boActif)          { return ecrireParametreVerifie(0x61, boActif ? 1 : 0, 0, 1, "chronothermostat", false, false); }
  std::string commandeConfort(bool boActif)         { return ecrireParametreVerifie(0x5E, boActif ? 1 : 0, 0, 1, "confort climat", false, false); }
  std::string commandeRetardConfort(int iMinutes)   { return ecrireParametreVerifie(0x5F, iMinutes, 0, 255, "retard extinction", false, false); }
  std::string commandeEcartConfort(int iDegres)     { return ecrireParametreVerifie(0x60, iDegres, 0, 255, "écart redémarrage", false, false); }
  std::string commandeEcrireParametre(uint8_t byNumero, uint8_t byValeur) {
    SOperation oOperation = creerOperation(requete::ecrireParametre(m_oConfig.byAdresse2, byNumero, byValeur), std::string("écriture param 0x") + hexa2(byNumero));
    oOperation.voSuite = {requete::lireParametre(m_oConfig.byAdresse2, byNumero)}; ajouterCommande(oOperation, true); return "";
  }
  std::string commandeLireParametre(uint8_t byNumero) { ajouterCommande(creerOperation(requete::lireParametre(m_oConfig.byAdresse2, byNumero), std::string("lecture param 0x") + hexa2(byNumero)), true); return ""; }
  // iNumero 1..4 ; iDebut et iFin en pas de 10 min (0..143) ; iJours : bit 0 = lundi
  std::string commandeEcrireChrono(int iNumero, int iDebut, int iFin, int iJours, int iPuissance, int iConsigne, int iInconnu1, int iInconnu2, int iVentil) {
    if (iNumero < 1 || iNumero > 4) return "numéro de chrono 1 à 4";
    if (iDebut < 0 || iDebut > 143 || iFin < 0 || iFin > 143) return "heures en pas de 10 min : 0 à 143";
    if (iPuissance < 1 || iPuissance > 5) return "puissance 1 à 5";
    if (iVentil < 0 || iVentil > 6) return "ventilation 0 à 6";
    SOperation oOperation = creerOperation(requete::ecrireChrono(m_oConfig.byAdresse2, iNumero, iDebut, iFin, iJours & 0x7F, iPuissance, iConsigne, iInconnu1, iInconnu2, iVentil), "écriture chrono " + std::to_string(iNumero));
    oOperation.voSuite = {requete::lireChrono(m_oConfig.byAdresse2, iNumero)}; ajouterCommande(oOperation, true); return "";
  }
  // iJourSemaine : 1 = lundi … 7 = dimanche
  std::string commandeEcrireDate(int iAn, int iMois, int iJour, int iJourSemaine, int iHeure, int iMinute) {
    if (iMois < 1 || iMois > 12 || iJour < 1 || iJour > 31 || iJourSemaine < 1 || iJourSemaine > 7 || iHeure < 0 || iHeure > 23 || iMinute < 0 || iMinute > 59) return "date/heure invalide";
    SOperation oOperation = creerOperation(requete::ecrireDate(m_oConfig.byAdresse2, iMinute, iHeure, iJourSemaine, iJour, iMois, iAn % 100), "écriture date/heure");
    oOperation.voSuite = {requete::lireDate(m_oConfig.byAdresse2)}; ajouterCommande(oOperation, true); return "";
  }
  std::string commandeLireAlarmes() {
    for (int iIndice = -1; iIndice < 10; iIndice++)
      m_dqLectures.push_back(creerOperation(iIndice < 0 ? requete::lireParametre(m_oConfig.byAdresse2, 0x1F) : requete::entreeAlarme(m_oConfig.byAdresse2, iIndice), "alarmes"));
    return "";
  }
  // Trame brute saisie en hexadécimal libre (« 21 00 07 01 », « 0x21,0x00 »…).
  //  boCrcAuto : ajoute le CRC ; boPrefixe : ajoute « 21 + adresse 2 » devant si la trame ne commence pas par 21 ou 11.
  std::string commandeTrameBrute(const std::string& strTexte, bool boCrcAuto, bool boAttendReponse, bool boPrefixe) {
    std::vector<uint8_t> vbyOctets; std::string strCourant;
    auto validerOctet = [&]() { if (strCourant.empty()) return; vbyOctets.push_back((uint8_t)strtoul(strCourant.c_str(), nullptr, 16)); strCourant.clear(); };
    for (size_t uiRang = 0; uiRang < strTexte.size(); uiRang++) {
      char chCourant = strTexte[uiRang];
      if (chCourant == 'x' || chCourant == 'X') { if (strCourant == "0") strCourant.clear(); else return "caractère x inattendu"; }
      else if (isxdigit((unsigned char)chCourant)) { strCourant += chCourant; if (strCourant.size() > 2) return "octet hexadécimal trop long"; }
      else validerOctet();
    }
    validerOctet();
    if (vbyOctets.empty()) return "trame vide";
    if (boPrefixe && vbyOctets[0] != 0x21 && vbyOctets[0] != 0x11) { vbyOctets.insert(vbyOctets.begin(), m_oConfig.byAdresse2); vbyOctets.insert(vbyOctets.begin(), 0x21); }
    if (boCrcAuto) { uint16_t usCrc = calculerCrc16(vbyOctets.data(), vbyOctets.size()); vbyOctets.push_back(usCrc >> 8); vbyOctets.push_back(usCrc & 0xFF); }
    if (vbyOctets.size() < 5 || vbyOctets.size() > TAILLE_MAX_TRAME) return "longueur invalide (5 à 48 octets)";
    if (calculerCrc16(vbyOctets.data(), vbyOctets.size()) != 0) return "CRC invalide (cocher « ajouter le CRC »)";
    SOperation oOperation; oOperation.oRequete.vider(); for (uint8_t byOctet : vbyOctets) oOperation.oRequete.ajouter(byOctet);
    oOperation.boAttendReponse = boAttendReponse; oOperation.byDrapeaux = E_DRAPEAU_MANUELLE; oOperation.strEtiquette = "trame brute";
    ajouterCommande(oOperation, true); return "";
  }

  // Description lisible d'une trame, sans modifier l'état réel du poêle.
  std::string decrireTrame(const uint8_t* pbyTrame, size_t uiNb) { std::string strDescription; decoderTrame(pbyTrame, uiNb, m_oEtatTemporaire, 0, strDescription); return strDescription; }

 private:
  enum EPhase { PHASE_LIBRE, PHASE_ATTENTE };
  // Types de relectures périodiques.
  enum ESondageType : uint8_t { S_ETAT_LONG, S_ETAT_COURT, S_FOYER, S_FUMEES, S_CARTE, S_PARAM, S_VIS_RESTE, S_VIS_DUREE, S_COMPTEURS, S_DATE, S_CHRONOS, S_CONFORT, S_AFF_ALARME, S_LISTE_ALARMES, S_DIVERS, S_SYNTHESE1, S_SYNTHESE2, S_AFF_ALARME_SUITE };
  // Une relecture périodique. boUneFois : en mode passif, à lire une fois seulement (démarrage ou « tout relire »).
  struct SSondage { uint8_t byType = 0, byArg = 0; uint32_t uiPeriode = 0, uiDernier = 0; bool boUneFois = true; };

  IBus* m_pBus = nullptr; EPhase m_ePhase = PHASE_LIBRE; SOperation m_oEnCours; STrame m_oDerniereEmise;
  uint32_t m_uiDateEmission = 0, m_uiDernierSurBus = 0, m_uiOccupeJusqua = 0; bool m_boEchoVu = false; SEtat m_oEtatTemporaire;
  std::deque<SOperation> m_dqCommandes, m_dqLectures; std::vector<SSondage> m_voSondages;

  static std::string hexa2(uint8_t byValeur) { char acTexte[4]; snprintf(acTexte, sizeof acTexte, "%02X", byValeur); return acTexte; }
  SOperation creerOperation(const STrame& oTrame, const std::string& strEtiquette) { SOperation oOperation; oOperation.oRequete = oTrame; oOperation.strEtiquette = strEtiquette; return oOperation; }
  // Une commande passe devant les relectures. boALaFin : en queue de file (sinon en tête).
  void ajouterCommande(SOperation oOperation, bool boALaFin) { if (boALaFin) m_dqCommandes.push_back(std::move(oOperation)); else m_dqCommandes.push_front(std::move(oOperation)); }

  // Écrit un paramètre après avoir vérifié les bornes. Les bornes lues dans les attributs du paramètre (d1 = min, d2 = max)
  // remplacent celles par défaut, sauf pour la consigne (0x53) dont le sens des attributs reste incertain.
  std::string ecrireParametreVerifie(uint8_t byNumero, int iValeur, int iMin, int iMax, const char* pcNom, bool boSuiteVentil = false, bool boUtiliserAttributs = true) {
    int iBorneBasse = iMin, iBorneHaute = iMax;
    const SParametre& oParam = m_oEtat.aoParametre[byNumero];
    if (boUtiliserAttributs && byNumero != 0x53 && oParam.boValide && oParam.byAttr2 >= oParam.byAttr1 && oParam.byAttr2 > 0) { iBorneBasse = oParam.byAttr1; iBorneHaute = oParam.byAttr2; }
    if (iValeur < iBorneBasse || iValeur > iBorneHaute) { char acTexte[96]; snprintf(acTexte, sizeof acTexte, "%s : valeur %d hors limites (%d à %d)", pcNom, iValeur, iBorneBasse, iBorneHaute); return acTexte; }
    SOperation oOperation = creerOperation(requete::ecrireParametre(m_oConfig.byAdresse2, byNumero, (uint8_t)iValeur), std::string("écriture ") + pcNom);
    oOperation.byValeurAttendue = (uint8_t)iValeur; oOperation.boVerifierEcho = true;
    if (boSuiteVentil) oOperation.voSuite.push_back(requete::suiteVentilation(m_oConfig.byAdresse2));
    oOperation.voSuite.push_back(requete::lireParametre(m_oConfig.byAdresse2, byNumero));
    ajouterCommande(oOperation, true); return "";
  }

  // Trame à envoyer pour une relecture périodique ; voAutres reçoit les trames supplémentaires de la même relecture.
  STrame trameDeSondage(const SSondage& oSondage, std::vector<STrame>& voAutres) {
    uint8_t byAdr2 = m_oConfig.byAdresse2;
    switch (oSondage.byType) {
      case S_ETAT_LONG: return requete::etatLong(byAdr2);
      case S_ETAT_COURT: return requete::etatCourt(byAdr2);
      case S_FOYER: return requete::foyer(byAdr2);
      case S_FUMEES: return requete::temperatureFumees(byAdr2);
      case S_SYNTHESE1: return requete::synthese1(byAdr2);
      case S_SYNTHESE2: return requete::synthese2(byAdr2);
      case S_AFF_ALARME_SUITE: return requete::affichageAlarmeSuite(byAdr2);
      case S_CARTE: return requete::temperatureCarte(byAdr2);
      case S_PARAM: return requete::lireParametre(byAdr2, oSondage.byArg);
      case S_VIS_RESTE: return requete::resteChargementVis(byAdr2);
      case S_VIS_DUREE: return requete::dureeChargementVis(byAdr2);
      case S_COMPTEURS: return requete::compteurs(byAdr2);
      case S_DATE: return requete::lireDate(byAdr2);
      case S_AFF_ALARME: return requete::affichageAlarme(byAdr2);
      case S_CHRONOS: voAutres = {requete::lireChrono(byAdr2, 1), requete::lireChrono(byAdr2, 2), requete::lireChrono(byAdr2, 3), requete::lireChrono(byAdr2, 4)}; return requete::lireParametre(byAdr2, 0x61);
      case S_CONFORT: voAutres = {requete::lireParametre(byAdr2, 0x5F), requete::lireParametre(byAdr2, 0x60)}; return requete::lireParametre(byAdr2, 0x5E);
      case S_LISTE_ALARMES: for (int iIndice = 0; iIndice < 10; iIndice++) voAutres.push_back(requete::entreeAlarme(byAdr2, iIndice)); return requete::lireParametre(byAdr2, 0x1F);
      case S_DIVERS: {
        voAutres = {requete::lireParametre(byAdr2, 0x5D), requete::lireParametre(byAdr2, 0x63), requete::versionCarte(byAdr2), requete::versionModele(byAdr2)};
        static const uint8_t ABY_TRF[] = {0x00, 0x07, 0x0D, 0x15, 0x17, 0x1D, 0x23, 0x26};
        for (uint8_t byNumero : ABY_TRF) voAutres.push_back(requete::lireParametre(byAdr2, byNumero));
        return requete::lireParametre(byAdr2, 0x5C); }
    }
    return requete::etatLong(byAdr2);
  }
  // Période effective d'une relecture : plus rapide juste après une bascule ou pendant un chargement de la vis sans fin, ou en cas d'alarme.
  uint32_t periodeEffective(const SSondage& oSondage, uint32_t uiMaintenant) {
    switch (oSondage.byType) {
      case S_ETAT_LONG: return uiMaintenant < m_uiRapideJusqua ? 1000 : m_oConfig.boRelectures ? oSondage.uiPeriode : 60000;   // en mode passif : un battement par minute
      case S_VIS_RESTE: return uiMaintenant < m_uiVisJusqua ? 1500 : oSondage.uiPeriode;
      case S_AFF_ALARME: return (m_oEtat.boAlarmeOk && (m_oEtat.byAlarme == 3 || m_oEtat.byEtat == 0x0A || m_oEtat.byEtat == 0x0B || m_oEtat.byEtat == 0x1A)) ? 5000 : oSondage.uiPeriode;
      default: return oSondage.uiPeriode;
    }
  }

  // Le profil du poêle permet-il d'envoyer cette relecture ? Les relectures de base sont toujours permises.
  bool sondagePermis(uint8_t byType) const {
    switch (byType) {
      case S_FUMEES: return fonctionAutorisee(m_oConfig.byProfil, F_LECTURE_FUMEES);
      case S_SYNTHESE1: return fonctionAutorisee(m_oConfig.byProfil, F_LECTURE_SYNTHESE1);
      case S_SYNTHESE2: return fonctionAutorisee(m_oConfig.byProfil, F_LECTURE_SYNTHESE2);
      case S_AFF_ALARME_SUITE: return fonctionAutorisee(m_oConfig.byProfil, F_LECTURE_ALARME_SUITE);
      default: return true;
    }
  }

  // Choisit la prochaine opération : commandes d'abord, puis lectures en attente, température ambiante, puis relecture périodique la plus en retard.
  bool choisirOperation(SOperation& rOperation, uint32_t uiMaintenant) {
    if (!m_dqCommandes.empty()) { rOperation = m_dqCommandes.front(); m_dqCommandes.pop_front(); return true; }
    if (!m_dqLectures.empty()) { rOperation = m_dqLectures.front(); m_dqLectures.pop_front(); return true; }
    if (m_oConfig.boRelectures && ambianteFraiche(uiMaintenant) && uiMaintenant - m_uiDernierEnvoiAmbiante >= m_oConfig.uiRenvoiAmbiante) {
      rOperation = creerOperation(requete::temperatureAmbiante(m_oConfig.byAdresse2, octetAmbiante()), "température ambiante"); m_uiDernierEnvoiAmbiante = uiMaintenant; return true;
    }
    int iMeilleur = -1; int64_t i64MeilleurRetard = -1;
    for (size_t uiRang = 0; uiRang < m_voSondages.size(); uiRang++) {
      if (!sondagePermis(m_voSondages[uiRang].byType)) continue;
      if (!m_oConfig.boRelectures && !m_voSondages[uiRang].boUneFois && m_voSondages[uiRang].byType != S_ETAT_LONG) continue;
      if (m_voSondages[uiRang].byType == S_DATE && !m_voSondages[uiRang].boUneFois) continue;   // l'horloge du poêle n'est lue qu'au démarrage ou sur demande (« Tout relire », mise à l'heure) : sa lecture périodique faisait bipper le poêle
      int64_t i64Retard = (int64_t)(uiMaintenant - m_voSondages[uiRang].uiDernier) - (int64_t)periodeEffective(m_voSondages[uiRang], uiMaintenant);
      if (i64Retard >= 0 && i64Retard > i64MeilleurRetard) { iMeilleur = (int)uiRang; i64MeilleurRetard = i64Retard; }
    }
    if (iMeilleur < 0) return false;
    m_voSondages[iMeilleur].uiDernier = uiMaintenant; m_voSondages[iMeilleur].boUneFois = false;
    std::vector<STrame> voAutres; STrame oTrame = trameDeSondage(m_voSondages[iMeilleur], voAutres);
    rOperation = creerOperation(oTrame, "lecture"); for (auto& rAutre : voAutres) m_dqLectures.push_back(creerOperation(rAutre, "lecture"));
    return true;
  }

  // Note la date de l'émission, par type de trame (commande + au plus 2 octets suivants, sans le CRC).
  void noterEnvoi(const uint8_t* pbyTrame, size_t uiNb, uint32_t uiMaintenant) {
    if (uiNb < 5) return;
    size_t uiNbCle = uiNb - 4; if (uiNbCle > 3) uiNbCle = 3;
    const std::string strCle = versHexa(pbyTrame + 2, uiNbCle);
    for (auto& rEnvoi : m_voDerniersEnvois) if (rEnvoi.strCle == strCle) { rEnvoi.uiDate = uiMaintenant; rEnvoi.uiNb++; return; }
    if (m_voDerniersEnvois.size() >= MAX_TYPES_ENVOYES) return;
    SDernierEnvoi oEnvoi; oEnvoi.strCle = strCle; oEnvoi.uiDate = uiMaintenant; oEnvoi.uiNb = 1; m_voDerniersEnvois.push_back(oEnvoi);
  }
public:
  // Derniers envois par type : heure locale (si le module la connaît), ancienneté en secondes et nombre d'envois.
  std::string derniersEnvoisJson() const {
    const uint32_t uiMaintenant = m_pBus ? m_pBus->maintenant() : 0; const time_t tMaintenant = time(nullptr);
    std::string strJson = "{\"envois\":[";
    for (size_t uiRang = 0; uiRang < m_voDerniersEnvois.size(); uiRang++) {
      const SDernierEnvoi& rEnvoi = m_voDerniersEnvois[uiRang]; const uint32_t uiAgeS = (uiMaintenant - rEnvoi.uiDate) / 1000;
      char acHeure[16] = ""; if (tMaintenant > 1000000000) { time_t tEnvoi = tMaintenant - uiAgeS; struct tm oHeure; localtime_r(&tEnvoi, &oHeure); snprintf(acHeure, sizeof acHeure, "%02d:%02d:%02d", oHeure.tm_hour, oHeure.tm_min, oHeure.tm_sec); }
      if (uiRang) strJson += ",";
      strJson += "{\"trame\":\"" + rEnvoi.strCle + "\",\"heure\":\"" + acHeure + "\",\"il_y_a_s\":" + std::to_string(uiAgeS) + ",\"nb\":" + std::to_string(rEnvoi.uiNb) + "}";
    }
    return strJson + "]}";
  }
private:
  // Envoie la requête sur le bus et la note dans le journal.
  void emettre(const SOperation& oOperation, uint32_t uiMaintenant) {
    m_oEnCours = oOperation; m_oDerniereEmise = oOperation.oRequete; m_boEchoVu = false; m_uiDateEmission = uiMaintenant;
    m_pBus->ecrire(oOperation.oRequete.aby, oOperation.oRequete.byNb); m_oStats.uiEmissions++;
    noterEnvoi(oOperation.oRequete.aby, oOperation.oRequete.byNb, uiMaintenant);
    std::string strDescription = decrireTrame(oOperation.oRequete.aby, oOperation.oRequete.byNb);
    if (!oOperation.strEtiquette.empty() && oOperation.strEtiquette != "lecture") strDescription = oOperation.strEtiquette + " - " + strDescription;
    if (oOperation.byEssais) strDescription += " (essai " + std::to_string(oOperation.byEssais + 1) + ")";
    m_oJournal.ajouter(E_DIR_EMISSION, uiMaintenant, uiMaintenant, oOperation.oRequete.aby, oOperation.oRequete.byNb, strDescription, E_DRAPEAU_CRC | oOperation.byDrapeaux);
    m_uiOccupeJusqua = uiMaintenant + (uint32_t)((oOperation.oRequete.byNb * 20000UL) / (m_oConfig.uiBauds ? m_oConfig.uiBauds : 4800));   // durée de la trame + écho éventuel
    if (oOperation.boAttendReponse) m_ePhase = PHASE_ATTENTE; else { m_ePhase = PHASE_LIBRE; m_oStats.uiTerminees++; }
  }

  // Pas de réponse dans le délai : on recommence (nombre d'essais limité) puis on abandonne.
  void traiterDelaiDepasse(uint32_t uiMaintenant) {
    m_oStats.uiSansReponse++;
    std::string strDescription = "pas de réponse : " + decrireTrame(m_oEnCours.oRequete.aby, m_oEnCours.oRequete.byNb);
    m_oJournal.ajouter(E_DIR_SANS_REPONSE, m_uiDateEmission, uiMaintenant, m_oEnCours.oRequete.aby, m_oEnCours.oRequete.byNb, strDescription, E_DRAPEAU_CRC | m_oEnCours.byDrapeaux);
    m_ePhase = PHASE_LIBRE; m_uiDernierSurBus = uiMaintenant;
    if (!m_oEnCours.boSansRenvoi && m_oEnCours.byEssais < m_oConfig.byEssaisMax) { m_oEnCours.byEssais++; m_oStats.uiRenvois++; m_dqCommandes.push_front(m_oEnCours); }
    else m_oStats.uiAbandons++;
  }

  // Après une réponse « état long » : libère le verrou de bascule si l'état a changé, enchaîne la 2e bascule d'un redémarrage après 0x1A, et note l'alarme 0x0C (AL-06, vue seulement par MQTT2Ravelli).
  void etatLuApresBascule(const uint8_t* pbyTrame, uint32_t uiMaintenant) {
    if (m_boVerrouBascule && m_oEtat.byEtat != m_byEtatVerrou) m_boVerrouBascule = false;
    if (m_oEtat.byAlarme == 0x0C && m_byAlarmeVue != 0x0C) { char acTexte[96]; snprintf(acTexte, sizeof acTexte, "alarme 0x0C (AL-06 ?) : octet [5] = %02X, octet [8] = %02X", pbyTrame[5], pbyTrame[8]); m_oJournal.ajouterEvenement(uiMaintenant, acTexte); }
    m_byAlarmeVue = m_oEtat.byAlarme;
    if (!m_boRedemarrageEnAttente) return;
    if ((int32_t)(uiMaintenant - m_uiRedemarrageJusqua) >= 0) { m_boRedemarrageEnAttente = false; m_oJournal.ajouterEvenement(uiMaintenant, "redémarrage : état 0x00 non vu à temps, 2e bascule abandonnée"); }
    else if (m_oEtat.byEtat == 0x00) { m_boRedemarrageEnAttente = false; m_oJournal.ajouterEvenement(uiMaintenant, "redémarrage : état 0x00, 2e bascule"); commandeBascule(false); }
    else if (m_oEtat.byEtat != 0x1A) m_boRedemarrageEnAttente = false;
  }

  // Les octets hors trame sont comptés ; ils ne sont journalisés que si demandé.
  void viderBruit(uint32_t uiMaintenant) {
    uint8_t abyBruit[TAILLE_MAX_TRAME]; size_t uiNb; uint32_t uiDate;
    while (m_oAssembleur.recupererOctetsRejetes(abyBruit, uiNb, uiDate, uiMaintenant)) {
      m_oStats.uiEvenementsBruit++; m_oStats.uiOctetsBruit += (uint32_t)uiNb;
      if (m_oConfig.boJournaliserBruit) m_oJournal.ajouter(E_DIR_BRUIT, uiDate, uiMaintenant, abyBruit, uiNb, "octets hors trame (bruit, collision ou CRC faux)", E_DRAPEAU_INCONNUE);
    }
  }

  // Traite une trame complète sortie de l'assembleur : écho de notre émission, réponse attendue, trame spontanée ou d'un autre maître.
  void traiterTrameRecue(uint32_t uiMaintenant) {
    const uint8_t* pbyTrame = m_oAssembleur.trame(); size_t uiNb = m_oAssembleur.tailleTrame(); uint32_t uiDebut = m_oAssembleur.dateTrame();
    uint8_t byAnnonce = 0;
    if (m_oAssembleur.prendreEnteteIncoherent(byAnnonce)) { char acTexte[96]; snprintf(acTexte, sizeof acTexte, "en-tête radio incohérent : annonce %u octets, trame de %u octets", byAnnonce, (unsigned)uiNb); m_oJournal.ajouterEvenement(uiMaintenant, acTexte); }
    bool boDuPoele = pbyTrame[0] == ADRESSE_POELE;
    if (!boDuPoele && m_oDerniereEmise.byNb == uiNb && memcmp(m_oDerniereEmise.aby, pbyTrame, uiNb) == 0 && !m_boEchoVu && uiMaintenant - m_uiDateEmission < 1500) {
      m_boEchoVu = true; m_oStats.uiEchosOk++; m_oJournal.ajouter(E_DIR_ECHO, uiDebut, uiMaintenant, pbyTrame, uiNb, "écho de la trame émise", E_DRAPEAU_CRC); return;
    }
    std::string strDescription; ETypeTrame eType = decoderTrame(pbyTrame, uiNb, m_oEtat, uiMaintenant, strDescription);
    bool boConnue = eType != E_TRAME_INCONNUE;
    if (boDuPoele && eType == E_TRAME_ETAT_LONG && uiNb >= 9) etatLuApresBascule(pbyTrame, uiMaintenant);
    bool boSollicitee = m_ePhase == PHASE_ATTENTE && boDuPoele && reponseCorrespond(m_oEnCours.oRequete.aby, m_oEnCours.oRequete.byNb, pbyTrame, uiNb);
    uint8_t byDrapeaux = E_DRAPEAU_CRC | (boConnue ? 0 : E_DRAPEAU_INCONNUE) | ((boDuPoele && !boSollicitee) ? E_DRAPEAU_SPONTANEE : 0);
    int iRtt = boSollicitee ? (int)(uiMaintenant - m_uiDateEmission) : -1;
    m_oJournal.ajouter(boDuPoele ? E_DIR_RECEPTION : E_DIR_REQUETE, uiDebut, uiMaintenant, pbyTrame, uiNb, (boDuPoele ? "" : "(trame 0x21 reçue) ") + strDescription, byDrapeaux, iRtt);
    if (!boConnue) { if (m_oAssembleur.enteteValide()) m_oInconnues.noter(pbyTrame, uiNb, !boSollicitee); else m_oStats.uiInconnuesSansEntete++; }   // gardée pour compléter le dictionnaire (origine : 1er octet) ; seulement si CRC bon ET en-tête radio « CB LL » valide : sinon c'est du bruit
    if (boDuPoele) { m_oStats.uiReceptionsOk++; if (!boConnue) m_oStats.uiReceptionsInconnues++; if (!boSollicitee) m_oStats.uiSpontanees++; }
    else m_oStats.uiAutresMaitres++;
    if (boSollicitee) {
      m_oStats.uiTerminees++; m_oStats.uiRttDernier = (uint32_t)iRtt; if ((uint32_t)iRtt > m_oStats.uiRttMax) m_oStats.uiRttMax = iRtt;
      m_oStats.fRttMoyen = m_oStats.fRttMoyen ? m_oStats.fRttMoyen * 0.9f + iRtt * 0.1f : (float)iRtt;   // moyenne glissante
      m_ePhase = PHASE_LIBRE; m_uiDernierSurBus = uiMaintenant;
      if (m_oEnCours.boVerifierEcho && uiNb >= 8 && pbyTrame[5] != m_oEnCours.byValeurAttendue) {
        char acTexte[96]; snprintf(acTexte, sizeof acTexte, "valeur écrite %u mais le poêle répond %u (refus ou autre valeur)", m_oEnCours.byValeurAttendue, pbyTrame[5]); m_oJournal.ajouterEvenement(uiMaintenant, acTexte);
      }
      // La suite est placée en tête de file, dans l'ordre, pour s'exécuter tout de suite.
      for (size_t uiRang = m_oEnCours.voSuite.size(); uiRang-- > 0;) m_dqCommandes.push_front(creerOperation(m_oEnCours.voSuite[uiRang], "lecture"));
    }
  }
};

}  // namespace rv

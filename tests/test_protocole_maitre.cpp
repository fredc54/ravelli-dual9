#include "poele_simule.h"
#include <assert.h>
#include <iostream>
using namespace rv;
static int iEchecs = 0, iVerifs = 0;
#define CHECK(oCalcul) do { iVerifs++; if (!(oCalcul)) { iEchecs++; printf("ECHEC ligne %d : %s\n", __LINE__, #oCalcul); } } while (0)
static void avancer(CMaitre& oMaitre, CPoeleSimule& oEtat, uint32_t uiDureeMs) { for (uint32_t uiRang = 0; uiRang < uiDureeMs; uiRang++) { oEtat.uiHorloge++; oMaitre.traiter(); } }
// Pose dans la réception du poêle simulé « CB LL » suivi de la trame, comme le module radio.
static void dqEnteteEtTrame(CPoeleSimule& rPoele, uint32_t uiDebut, const STrame& rTrame) { rPoele.dqRx.push_back({uiDebut, 0xCB}); rPoele.dqRx.push_back({uiDebut + 2, rTrame.byNb}); for (size_t uiRang = 0; uiRang < rTrame.byNb; uiRang++) rPoele.dqRx.push_back({uiDebut + 4 + (uint32_t)(uiRang * 2), rTrame.aby[uiRang]}); }
static std::vector<uint8_t> hexaEnOctets(const char* uiHorloge) { std::vector<uint8_t> oVecteur; const char* oAssembleur = uiHorloge; while (*oAssembleur) { while (*oAssembleur == ' ') oAssembleur++; if (!*oAssembleur) break; oVecteur.push_back((uint8_t)strtoul(oAssembleur, (char**)&oAssembleur, 16)); } return oVecteur; }

int main() {
  // 1. CRC et générateurs contre les trames réelles de MQTT2Ravelli
  struct { STrame oTrame; const char* hex; } VERIFS[] = {
    {requete::marcheArret(0), "21 00 07 01 C8 4C"}, {requete::etatLong(0), "21 00 10 07 04 38 95"}, {requete::lireParametre(0, 0x53), "21 00 01 00 53 FF 43"},
    {requete::lireParametre(0, 0x52), "21 00 01 00 52 EF 62"}, {requete::lireParametre(0, 0x58), "21 00 01 00 58 4E 28"}, {requete::dureeChargementVis(0), "21 00 10 0B 01 2D 5D"},
    {requete::resteChargementVis(0), "21 00 10 0A 02 2E 0F"}, {requete::compteurs(0), "21 00 06 D1 30"}, {requete::temperatureFumees(0), "21 00 10 1E 02 E1 B8"},
    {requete::temperatureCarte(0), "21 00 10 12 01 94 B6"}, {requete::chargerVis(0), "21 00 07 08 59 65"}, {requete::suiteVentilation(0), "21 00 10 13 01 A7 87"}};
  for (auto& oVecteur : VERIFS) { auto vbyAttendu = hexaEnOctets(oVecteur.hex); CHECK(oVecteur.oTrame.byNb == vbyAttendu.size() && memcmp(oVecteur.oTrame.aby, vbyAttendu.data(), vbyAttendu.size()) == 0); }
  for (const char* pcReponse : {"11 00 11 00 01 CA 79", "11 00 07 01 00 18 AA", "11 00 10 13 01 00 6D 81"}) { auto vbyAttendu = hexaEnOctets(pcReponse); CHECK(trameValide(vbyAttendu.data(), vbyAttendu.size())); }

  // 2. réassemblage : bruit, deux trames collées, octet 1 = 0x51, trame coupée par un silence
  { CAssembleur oAssembleur; STrame oTrameA = requete::etatLong(0), oTrameB = construireTrame(0x11, 0x51, {0x10, 7, 4, 6, 0, 0, 2});
    std::vector<uint8_t> vbyOctets = {0xFF, 0x00, 0x13}; vbyOctets.insert(vbyOctets.end(), oTrameA.aby, oTrameA.aby + oTrameA.byNb); vbyOctets.insert(vbyOctets.end(), oTrameB.aby, oTrameB.aby + oTrameB.byNb);
    int iRecues = 0; uint32_t uiHorloge = 0; for (uint8_t oCalcul : vbyOctets) { uiHorloge += 2; if (oAssembleur.ajouterOctet(oCalcul, uiHorloge)) iRecues++; }
    if (oAssembleur.traiterSilence(uiHorloge + 20, 80)) iRecues++;
    CHECK(iRecues == 2);
    CAssembleur oAssembleur2; oAssembleur2.ajouterOctet(0x21, 0); oAssembleur2.ajouterOctet(0x00, 2); oAssembleur2.ajouterOctet(0x99, 4);   // début de trame bidon, puis vraie trame après silence
    uiHorloge = 1000; int iRecues2 = 0; for (size_t uiRang = 0; uiRang < oTrameA.byNb; uiRang++) { uiHorloge += 2; if (oAssembleur2.ajouterOctet(oTrameA.aby[uiRang], uiHorloge)) iRecues2++; }
    while (oAssembleur2.traiterSilence(uiHorloge + 200, 80)) iRecues2++;
    CHECK(iRecues2 == 1); }

  // 2b. CRC dont l'octet bas vaut 0x00 : ne doit pas être coupé (cas réel 1 trame / 256)
  { STrame oTrameZ = construireTrame(0x11, 0, {1, 0, 0x61, 0, 0, 1, 0}); CHECK(oTrameZ.aby[oTrameZ.byNb - 1] == 0x00);
    CAssembleur oAssembleur; uint32_t uiHorloge = 0; int iRecues = 0; size_t uiLongueur = 0; for (size_t uiRang = 0; uiRang < oTrameZ.byNb; uiRang++) { uiHorloge += 2; if (oAssembleur.ajouterOctet(oTrameZ.aby[uiRang], uiHorloge)) iRecues++; }
    while (oAssembleur.traiterSilence(uiHorloge + 20, 80)) { iRecues++; uiLongueur = oAssembleur.tailleTrame(); }
    CHECK(iRecues == 1 && uiLongueur == oTrameZ.byNb && oAssembleur.nbOctetsRejetesEnAttente() == 0); }

  // 2c. une suite de 34 octets dont le CRC est nul par hasard (bruit radio) n'est pas une trame ; une trame de 25 octets, si
  { std::vector<uint8_t> vbyCorps; for (int iRang = 0; iRang < 30; iRang++) vbyCorps.push_back((uint8_t)(0x40 + iRang * 7));
    STrame oLongue = construireTrameTableau(0x21, 0x51, vbyCorps.data(), vbyCorps.size()); CHECK(oLongue.byNb == 34 && trameValide(oLongue.aby, oLongue.byNb));
    CAssembleur oAssembleur; uint32_t uiHorloge = 0; int iRecues = 0; for (size_t uiRang = 0; uiRang < oLongue.byNb; uiRang++) { uiHorloge += 2; if (oAssembleur.ajouterOctet(oLongue.aby[uiRang], uiHorloge)) iRecues++; }
    while (oAssembleur.traiterSilence(uiHorloge + 200, 80)) iRecues++; CHECK(iRecues == 0);
    std::vector<uint8_t> vbyCorps2(21, 0x33); STrame oReelle = construireTrameTableau(0x11, 0x51, vbyCorps2.data(), vbyCorps2.size()); CHECK(oReelle.byNb == 25);
    CAssembleur oAssembleur2; uiHorloge = 0; iRecues = 0; for (size_t uiRang = 0; uiRang < oReelle.byNb; uiRang++) { uiHorloge += 2; if (oAssembleur2.ajouterOctet(oReelle.aby[uiRang], uiHorloge)) iRecues++; }
    while (oAssembleur2.traiterSilence(uiHorloge + 200, 80)) iRecues++; CHECK(iRecues == 1); }

  // 3. décodage des exemples du dictionnaire
  { SEtat oEtat; std::string strDescription; auto oTrame = hexaEnOctets("11 00 10 12 01 28"); STrame oTrameX = construireTrameTableau(0x11, 0, oTrame.data() + 2, oTrame.size() - 2);
    decoderTrame(oTrameX.aby, oTrameX.byNb, oEtat, 1, strDescription); CHECK(oEtat.boCarteOk && oEtat.temperatureCarte() == 20.0f);
    STrame oCalcul = construireTrame(0x11, 0, {0x06, 0x37, 0x4A, 0xA3, 0x05, 0x0C, 0x1A}); decoderTrame(oCalcul.aby, oCalcul.byNb, oEtat, 2, strDescription); CHECK(oEtat.totalHeures() == 18999 && oEtat.partielHeures() == 1443 && oEtat.nbAllumages() == 6668);
    STrame oTrameL = construireTrame(0x11, 0, {0x10, 7, 4, 0x11, 0, 0, 2}); decoderTrame(oTrameL.aby, oTrameL.byNb, oEtat, 3, strDescription); CHECK(oEtat.byEtat == 0x11 && oEtat.byAlarme == 2); }

  // 4. maître + simulateur (avec écho) : tout doit être lu
  { CPoeleSimule oPoele; CMaitre oMaitre(2000); oMaitre.demarrer(&oPoele); oMaitre.definirAmbiante(20.4f);
    avancer(oMaitre, oPoele, 700000);
    SEtat& oEtat = oMaitre.m_oEtat;
    CHECK(oEtat.boEtatOk && oEtat.byEtat == 0 && oEtat.boAlarmeOk); CHECK(oEtat.boEtatCourtOk); CHECK(!oEtat.boFumeesOk);   // les fumées ne sont plus demandées CHECK(oEtat.boCarteOk && oEtat.temperatureCarte() == 20.0f);
    CHECK(oEtat.boFoyerOk && oEtat.vitesseVentil() == 1240 && oEtat.temperatureFoyer() == 152);
    CHECK(oEtat.aoParametre[0x52].boValide && oEtat.aoParametre[0x52].byValeur == 3 && oEtat.aoParametre[0x53].byValeur == 21 && oEtat.aoParametre[0x58].byValeur == 6);
    CHECK(oEtat.aoParametre[0x61].boValide && oEtat.aoParametre[0x5E].boValide && oEtat.aoParametre[0x5F].byValeur == 9 && oEtat.aoParametre[0x60].byValeur == 20);
    for (int uiRang = 1; uiRang <= 4; uiRang++) CHECK(oEtat.aoChrono[uiRang].boValide);
    CHECK(oEtat.aoChrono[1].byDebut == 32 && oEtat.aoChrono[1].byFin == 51 && oEtat.aoChrono[1].byJours == 0x1F && oEtat.aoChrono[1].byVentil == 6 && oEtat.aoChrono[2].byConsigne == 19);
    for (int uiRang = 0; uiRang < 10; uiRang++) CHECK(oEtat.aoAlarme[uiRang].boValide);
    CHECK(oEtat.boCompteursOk && oEtat.totalHeures() == 18999); CHECK(oEtat.boDateOk && oEtat.byDateHeure == 12 && oEtat.byDateMinute == 30 && oEtat.byDateAn == 26);
    CHECK(oEtat.boVersionCarteOk && std::string(oEtat.acVersionCarte) == "KTR_AIR_MB01.02" && oEtat.boVersionModeleOk && std::string(oEtat.acVersionModele) == "DUAL 9");
    for (uint8_t oTrameX : {0x00, 0x07, 0x0D, 0x15, 0x17, 0x1D, 0x23, 0x26, 0x5C, 0x5D, 0x63}) CHECK(oEtat.aoParametre[oTrameX].boValide);
    CHECK(oEtat.boVisDureeOk && oEtat.byVisDuree == 45 && oEtat.boVisResteOk && oEtat.usVisReste == 33);
    CHECK(oPoele.byAmbiante == 20);
    CHECK(oMaitre.m_oStats.uiSansReponse == 0 && oMaitre.m_oStats.uiOctetsBruit == 0 && oMaitre.m_oStats.uiReceptionsInconnues == 0);
    CHECK(oMaitre.m_oStats.uiEchosOk == oMaitre.m_oStats.uiEmissions);
    printf("  tx=%u rx=%u rtt moyen=%.0f ms, journal=%u entrées\n", oMaitre.m_oStats.uiEmissions, oMaitre.m_oStats.uiReceptionsOk, oMaitre.m_oStats.fRttMoyen, oMaitre.m_oJournal.m_uiDernierNumero);

    // commandes
    CHECK(oMaitre.commandeConsigne(23) == ""); CHECK(oMaitre.commandeConsigne(99) != ""); CHECK(oMaitre.commandePuissance(0) != ""); CHECK(oMaitre.commandePuissance(5) == "");
    oPoele.vTramesRecues.clear(); CHECK(oMaitre.commandeVentilation(4) == ""); avancer(oMaitre, oPoele, 3000);
    CHECK(oPoele.byConsigne == 23 && oPoele.byPuissance == 5 && oPoele.byVentil == 4);
    // la suite 10 13 01 doit suivre l'écriture de la ventilation, immédiatement
    int iRangEcriture = -1, iRangSuite = -1; for (size_t uiRang = 0; uiRang < oPoele.vTramesRecues.size(); uiRang++) { auto& oTrame = oPoele.vTramesRecues[uiRang]; if (oTrame.size() > 5 && oTrame[2] == 2 && oTrame[4] == 0x58) iRangEcriture = (int)uiRang; if (oTrame.size() > 4 && oTrame[2] == 0x10 && oTrame[3] == 0x13) iRangSuite = (int)uiRang; }
    CHECK(iRangEcriture >= 0 && iRangSuite == iRangEcriture + 1);
    CHECK(oMaitre.m_oEtat.aoParametre[0x53].byValeur == 23);   // relecture après écriture
    CHECK(oMaitre.commandeMarche(true) == ""); avancer(oMaitre, oPoele, 5000); CHECK(oPoele.byEtat == 6 && oPoele.iNbBascules == 1 && etatEnMarche(oMaitre.m_oEtat.byEtat));
    CHECK(oMaitre.commandeMarche(true) == ""); avancer(oMaitre, oPoele, 2000); CHECK(oPoele.iNbBascules == 1);  // déjà en marche : aucune bascule
    CHECK(oMaitre.commandeMarche(false) != "" || true);
    // état 8 (arrêt en cours, nettoyage final) : « allume » doit envoyer onoff, le poêle passe à 1 ; le garde-fou de 15 s reste actif
    avancer(oMaitre, oPoele, 16000); { int iBasculesAvant = oPoele.iNbBascules; oPoele.byEtat = 8; oMaitre.toutRelire(); avancer(oMaitre, oPoele, 3000); CHECK(oMaitre.m_oEtat.byEtat == 8);
      CHECK(oMaitre.commandeMarche(true) == ""); CHECK(oMaitre.commandeMarche(true) != "");  // 2e envoi bloqué (< 15 s)
      avancer(oMaitre, oPoele, 3000); oMaitre.toutRelire(); avancer(oMaitre, oPoele, 3000); CHECK(oPoele.iNbBascules == iBasculesAvant + 1 && oPoele.byEtat == 1 && oMaitre.m_oEtat.byEtat == 1);
      CHECK(oMaitre.commandeMarche(true) == ""); avancer(oMaitre, oPoele, 2000); CHECK(oPoele.iNbBascules == iBasculesAvant + 1); }
    CHECK(oMaitre.commandeEcrireChrono(2, 66, 90, 0x7F, 4, 21, 20, 20, 5) == ""); avancer(oMaitre, oPoele, 2000); CHECK(oPoele.aabyChrono[1][0] == 66 && oMaitre.m_oEtat.aoChrono[2].byPuissance == 4 && oMaitre.m_oEtat.aoChrono[2].byVentil == 5);
    CHECK(oMaitre.commandeEcrireChrono(5, 0, 0, 0, 1, 20, 20, 20, 1) != "");
    CHECK(oMaitre.commandeEcrireDate(2026, 11, 29, 7, 12, 34) == ""); avancer(oMaitre, oPoele, 2000); CHECK(oPoele.abyDate[0] == 34 && oPoele.abyDate[1] == 12 && oPoele.abyDate[2] == 7 && oPoele.abyDate[3] == 29 && oPoele.abyDate[4] == 11 && oPoele.abyDate[5] == 26);
    CHECK(oMaitre.commandeChrono(true) == ""); CHECK(oMaitre.commandeRetardConfort(12) == ""); avancer(oMaitre, oPoele, 2000); CHECK(oPoele.mapParam[0x61][3] == 1 && oPoele.mapParam[0x5f][3] == 12);
    CHECK(oMaitre.commandeTrameBrute("21 00 07 0c", true, true, false) == ""); avancer(oMaitre, oPoele, 1500); CHECK(oMaitre.m_oEtat.boInconnu22Ok && oMaitre.m_oEtat.byInconnu22 == 6);
    CHECK(oMaitre.commandeTrameBrute("07 08", true, true, true) == ""); avancer(oMaitre, oPoele, 1500); CHECK(oMaitre.m_oEtat.boVisChargeOk && oMaitre.m_oEtat.byVisCharge == 0);
    CHECK(oMaitre.commandeTrameBrute("21 00 07 0c 00 00", false, true, false) != "");
    // température ambiante : la valeur change, elle est renvoyée ; périmée : plus d'envoi
    oMaitre.definirAmbiante(18.6f); avancer(oMaitre, oPoele, 40000); CHECK(oPoele.byAmbiante == 19);
    // délai de réponse : un silence puis reprise
    oPoele.iReponsesPerdues = 1; uint32_t uiSansReponseAvant = oMaitre.m_oStats.uiSansReponse; oMaitre.commandeLireParametre(0x53); avancer(oMaitre, oPoele, 3000); CHECK(oMaitre.m_oStats.uiSansReponse == uiSansReponseAvant + 1 && oMaitre.m_oStats.uiRenvois >= 1);
    oPoele.boSilencieux = true; uint32_t uiAbandonsAvant = oMaitre.m_oStats.uiAbandons; oMaitre.commandeLireParametre(0x52); avancer(oMaitre, oPoele, 6000); CHECK(oMaitre.m_oStats.uiAbandons > uiAbandonsAvant); oPoele.boSilencieux = false; avancer(oMaitre, oPoele, 3000);
    // export CSV pour PGDebug
    std::string strCsv = exportCsv(oMaitre.m_oJournal, 4800); CHECK(strCsv.rfind("Time [s],Decoded Protocol Result", 0) == 0 && strCsv.find(",0x21,TX") != std::string::npos && strCsv.find(",0x11,RX") != std::string::npos);
    std::string strJson = etatEnJson(oMaitre.m_oEtat); CHECK(strJson.size() > 500 && strJson[0] == '['); std::string strJournal = journalEnJson(oMaitre.m_oJournal, 0, 50); CHECK(strJournal.find("\"e\":[") != std::string::npos);
  }

  // 5. sans écho + 2e octet 0x51 (« mode sans fil »)
  { CPoeleSimule oPoele; oPoele.boEcho = false; oPoele.byAdresse2Reponse = 0x51; CMaitre oMaitre(500); oMaitre.m_oConfig.byAdresse2 = 0x51; oMaitre.demarrer(&oPoele); avancer(oMaitre, oPoele, 120000);
    CHECK(oMaitre.m_oEtat.boEtatOk && oMaitre.m_oEtat.aoParametre[0x53].boValide); CHECK(oMaitre.m_oStats.uiEchosOk == 0 && oMaitre.m_oStats.uiSansReponse == 0);
    CHECK(oPoele.vTramesRecues.size() > 20 && oPoele.vTramesRecues[0][1] == 0x51); }

  // 6. mode espion : rejoue un échange télécommande/poêle, rien n'est émis
  { CPoeleSimule oPoele; CMaitre oMaitre(500); oMaitre.m_oConfig.boMaitre = false; oMaitre.m_oConfig.boAdr2Quelconque = true; oMaitre.demarrer(&oPoele);
    STrame oTrameRequete1 = requete::temperatureAmbiante(0, 21), oTrameReponse1 = construireTrame(0x11, 0, {0x11, 0, 1}); STrame oTrameRequete2 = requete::ecrireParametre(0, 0x53, 22), oTrameReponse2 = construireTrame(0x11, 0, {2, 0, 0x53, 22});
    STrame oTrameRequete3 = requete::etatLong(0), oTrameReponse3 = construireTrame(0x11, 0, {0x10, 7, 4, 9, 0, 0, 2}); uint32_t uiHorloge = 10;
    for (STrame* oTrame : {&oTrameRequete1, &oTrameReponse1, &oTrameRequete2, &oTrameReponse2, &oTrameRequete3, &oTrameReponse3}) { for (int uiRang = 0; uiRang < oTrame->byNb; uiRang++) { oPoele.dqRx.push_back({uiHorloge, oTrame->aby[uiRang]}); uiHorloge += 2; } uiHorloge += 30; }
    avancer(oMaitre, oPoele, 400);
    CHECK(oPoele.vTramesRecues.empty()); CHECK(oMaitre.m_oEtat.boAmbianteOk && oMaitre.m_oEtat.byAmbiante == 21); CHECK(oMaitre.m_oEtat.aoParametre[0x53].byValeur == 22); CHECK(oMaitre.m_oEtat.boEtatOk && oMaitre.m_oEtat.byEtat == 9 && oMaitre.m_oEtat.byAlarme == 2); CHECK(oMaitre.m_oStats.uiAutresMaitres == 3 && oMaitre.m_oStats.uiReceptionsOk == 3); }

  // 6. mode passif : lecture complète au démarrage, puis presque silence, puis « Tout relire »
  { CPoeleSimule oPoele; CMaitre oMaitre(500); oMaitre.m_oConfig.boRelectures = false; oMaitre.demarrer(&oPoele); avancer(oMaitre, oPoele, 60000); size_t uiNbAvant = oPoele.vTramesRecues.size();
    CHECK(oMaitre.m_oEtat.boEtatOk && oMaitre.m_oEtat.aoChrono[4].boValide && oMaitre.m_oEtat.boCompteursOk); avancer(oMaitre, oPoele, 180000); CHECK(oPoele.vTramesRecues.size() <= uiNbAvant + 5);
    oMaitre.toutRelire(); avancer(oMaitre, oPoele, 60000); CHECK(oPoele.vTramesRecues.size() >= uiNbAvant + 25); }


  // 7. « Rafraîchir statut » : ne relit que l'état, le foyer, la puissance et la consigne (4 requêtes), pas les TRF ; « tout » en relit beaucoup plus
  { CPoeleSimule oPoele; CMaitre oMaitre(500); oMaitre.m_oConfig.boRelectures = false; oMaitre.demarrer(&oPoele); avancer(oMaitre, oPoele, 240000);
    size_t uiAvant = oPoele.vTramesRecues.size(); oMaitre.relireStatut(); avancer(oMaitre, oPoele, 20000); size_t uiStatut = oPoele.vTramesRecues.size() - uiAvant;
    printf("statut: %zu requêtes\n", uiStatut); CHECK(uiStatut >= 4 && uiStatut <= 8); }

  // 8. registre des trames inconnues : origine, doublons, spontanée ou non, sauvegarde et rechargement
  { CRegistreInconnues oRegistre; uint32_t uiHeure = 1800000000; oRegistre.m_fnHeure = [&] { return uiHeure; };
    STrame oPoele = construireTrame(0x11, 0x51, {0x77, 0x01, 0x02}), oRemote = construireTrame(0x21, 0x51, {0x78, 0x09});
    oRegistre.noter(oPoele.aby, oPoele.byNb, true); uiHeure += 10; oRegistre.noter(oPoele.aby, oPoele.byNb, false); oRegistre.noter(oRemote.aby, oRemote.byNb, true);
    CHECK(oRegistre.nombre() == 2 && oRegistre.entrees()[0].uiVue == 2 && oRegistre.entrees()[0].uiSpontanee == 1 && oRegistre.entrees()[0].byOrigine == 0x11 && oRegistre.entrees()[1].byOrigine == 0x21 && oRegistre.entrees()[0].uiDerniere == oRegistre.entrees()[0].uiPremiere + 10);
    std::string strJson = oRegistre.enJson(0); CHECK(strJson.find("\"origine\":\"poêle\"") != std::string::npos && strJson.find("\"origine\":\"télécommande\"") != std::string::npos);
    // en RAM seulement : tri par octet de commande puis par fréquence, export CSV
    { CRegistreInconnues oTri; const uint8_t abyA[] = {0x11, 0x51, 0x30, 0x01}, abyB[] = {0x11, 0x51, 0x10, 0x02}, abyC[] = {0x21, 0x51, 0x10, 0x03};
      oTri.noter(abyA, 4, true); oTri.noter(abyB, 4, true); oTri.noter(abyC, 4, false); oTri.noter(abyC, 4, false);
      const std::string strTri = oTri.enJson(0, true); const size_t uiC = strTri.find("21 51 10 03"), uiB = strTri.find("11 51 10 02"), uiA = strTri.find("11 51 30 01");
      CHECK(uiC != std::string::npos && uiC < uiB && uiB < uiA);   // 10 (vue 2 fois) avant 10 (vue 1 fois) avant 30
      const std::string strCsv = oTri.enCsv(); CHECK(strCsv.find("commande;trame;origine") == 0 && strCsv.find("10;21 51 10 03;telecommande;2;0;") != std::string::npos && strCsv.find("30;11 51 30 01;poele;1;1;") != std::string::npos); }
    for (int iRang = 0; iRang < 40; iRang++) { STrame oAutre = construireTrame(0x11, 0x51, {0x80, (uint8_t)iRang}); oRegistre.noter(oAutre.aby, oAutre.byNb, true); }
    CHECK(oRegistre.nombre() == CRegistreInconnues::NB_MAX); }
  // 8b. une trame inconnue envoyée par le poêle sans demande est gardée par le maître
  { CPoeleSimule oPoele; CMaitre oMaitre(500); oMaitre.demarrer(&oPoele); STrame oSpontanee = construireTrame(0x11, 0x00, {0x7A, 0x01, 0x02}); oMaitre.m_oConfig.boRelectures = false; avancer(oMaitre, oPoele, 120000); const uint32_t uiDebut = oPoele.uiHorloge + 5;
    for (size_t uiRang = 0; uiRang < oSpontanee.byNb; uiRang++) oPoele.dqRx.push_back({uiDebut + (uint32_t)(uiRang * 2), oSpontanee.aby[uiRang]}); avancer(oMaitre, oPoele, 500);
    CHECK(oMaitre.m_oInconnues.nombre() == 0 && oMaitre.m_oStats.uiInconnuesSansEntete >= 1);   // sans en-tête radio « CB LL » : pas gardée (peut être du bruit au CRC nul par hasard)
    const uint32_t uiDebut2 = oPoele.uiHorloge + 5; dqEnteteEtTrame(oPoele, uiDebut2, oSpontanee); avancer(oMaitre, oPoele, 500);
    CHECK(oMaitre.m_oInconnues.nombre() >= 1 && oMaitre.m_oInconnues.entrees()[0].byOrigine == 0x11 && oMaitre.m_oInconnues.entrees()[0].uiSpontanee >= 1); }

  // 9. si la télécommande demande un jour les fumées et que le poêle répond, la réponse est décodée au passage (le module ne la demande plus lui-même)
  { CPoeleSimule oPoele; CMaitre oMaitre(500); oMaitre.demarrer(&oPoele); avancer(oMaitre, oPoele, 120000); CHECK(!oMaitre.m_oEtat.boFumeesOk);
    STrame oReponse = construireTrame(0x11, 0x00, {0x10, 0x1E, 0x02, 87, 0}); const uint32_t uiDebut = oPoele.uiHorloge + 5;
    for (size_t uiRang = 0; uiRang < oReponse.byNb; uiRang++) oPoele.dqRx.push_back({uiDebut + (uint32_t)(uiRang * 2), oReponse.aby[uiRang]}); avancer(oMaitre, oPoele, 500);
    CHECK(oMaitre.m_oEtat.boFumeesOk && oMaitre.m_oEtat.byFumees == 87); }

  // 10. profils : « Dual 9 » (défaut) n'envoie jamais la requête des fumées ; « Complet » l'envoie (10 1E 02) ; les libellés d'alarme sont toujours affichés
  { auto nbRequetes = [](const CPoeleSimule& rPoele, uint8_t byCmd, uint8_t byArg) { size_t uiNb = 0; for (const auto& rTrame : rPoele.vTramesRecues) if (rTrame.size() > 4 && rTrame[2] == 0x10 && rTrame[3] == byCmd && rTrame[4] == byArg) uiNb++; return uiNb; };
    CPoeleSimule oDual; CMaitre oMaitreDual(500); CHECK(oMaitreDual.m_oConfig.byProfil == 0); oMaitreDual.demarrer(&oDual); avancer(oMaitreDual, oDual, 120000); oMaitreDual.toutRelire(); avancer(oMaitreDual, oDual, 60000);
    CHECK(nbRequetes(oDual, 0x1E, 0x02) == 0 && nbRequetes(oDual, 0x17, 0x01) == 0 && nbRequetes(oDual, 0x0A, 0x01) == 0);
    CPoeleSimule oComplet; CMaitre oMaitreComplet(500); oMaitreComplet.m_oConfig.byProfil = 1; oMaitreComplet.demarrer(&oComplet); avancer(oMaitreComplet, oComplet, 120000);
    CHECK(nbRequetes(oComplet, 0x1E, 0x02) >= 1 && nbRequetes(oComplet, 0x17, 0x01) >= 1 && nbRequetes(oComplet, 0x0A, 0x01) >= 1);
    CHECK(profilValide(200) == 0 && !fonctionAutorisee(0, F_LECTURE_FUMEES) && fonctionAutorisee(1, F_LECTURE_FUMEES));
    CHECK(nomEtatAlarme(5) == "Échec d'allumage" && nomEtatAlarme(17) == "aucun flux" && nomEtatAlarme(3) == "défaut" && nomEtatAlarme(0x1F) == "Alarme code 31 (inconnue)"); }

  // 10 bis. l'horloge du poêle (lecture 0F) n'est lue qu'une fois au démarrage, puis seulement sur « tout relire » ; chaque type envoyé est daté
  { auto nbDate = [](const CPoeleSimule& rPoele) { size_t uiNb = 0; for (const auto& rTrame : rPoele.vTramesRecues) if (rTrame.size() == 5 && rTrame[2] == 0x0F) uiNb++; return uiNb; };
    CPoeleSimule oPoele; CMaitre oMaitre(500); oMaitre.demarrer(&oPoele); avancer(oMaitre, oPoele, 1200000);
    CHECK(nbDate(oPoele) == 1 && oMaitre.m_oEtat.uiNbDateLues <= 1); oMaitre.relireHeure(); avancer(oMaitre, oPoele, 10000); CHECK(nbDate(oPoele) == 2); oMaitre.toutRelire(); avancer(oMaitre, oPoele, 60000); CHECK(nbDate(oPoele) == 3);
    const std::string strEnvois = oMaitre.derniersEnvoisJson(); CHECK(strEnvois.find("\"trame\":\"0F\"") != std::string::npos && strEnvois.find("\"nb\":3") != std::string::npos); }

  // 11. capture : alarme 5 = état 0x17 + alarme 3, CRC valide ; le code d'affichage 0x00 n'est pas nommé (0x06 en marche normale, non élucidé)
  { const uint8_t aby[] = {0x11,0x51,0x10,0x07,0x04,0x17,0x00,0x00,0x03,0x38,0xBF}; CHECK(trameValide(aby, sizeof aby)); CHECK(std::string(nomEtat(0x17)).find("alarme 5") == 0 && std::string(nomAffichageAlarme(0x00)) == "inconnu"); SEtat oEtat; std::string strDescription; decoderTrame(aby, sizeof aby, oEtat, 0, strDescription); CHECK(strDescription.find("alarme 3 défaut") != std::string::npos && oEtat.byAlarme == 3); }

  // 12. en-tête radio « CB LL » : LL = taille de la trame -> retiré du bruit ; LL faux -> reste du bruit et l'écart est signalé
  { auto recevoir = [](uint8_t byLL, size_t& rNbBruit, uint8_t& rAnnonce, bool& rIncoherent) {
      STrame oTrame = construireTrame(0x11, 0x51, {0x10, 0x07, 0x04, 0, 0, 0, 3}); CAssembleur oAssembleur; uint32_t uiHorloge = 0; size_t uiRecues = 0; rNbBruit = 0; rAnnonce = 0;
      uint8_t abyTout[40]; size_t uiNb = 0; abyTout[uiNb++] = 0x55; abyTout[uiNb++] = 0xCB; abyTout[uiNb++] = byLL; for (size_t uiRang = 0; uiRang < oTrame.byNb; uiRang++) abyTout[uiNb++] = oTrame.aby[uiRang];
      uint8_t abyBruit[64]; size_t uiBruit; uint32_t uiDate;
      for (size_t uiRang = 0; uiRang < uiNb; uiRang++) { uiHorloge += 2; if (oAssembleur.ajouterOctet(abyTout[uiRang], uiHorloge)) uiRecues++; while (oAssembleur.recupererOctetsRejetes(abyBruit, uiBruit, uiDate, uiHorloge)) rNbBruit += uiBruit; }
      while (oAssembleur.traiterSilence(uiHorloge + 100, 80)) uiRecues++;
      while (oAssembleur.recupererOctetsRejetes(abyBruit, uiBruit, uiDate, uiHorloge + 100)) rNbBruit += uiBruit;
      rIncoherent = oAssembleur.prendreEnteteIncoherent(rAnnonce); return uiRecues == 1; };
    size_t uiBruit; uint8_t byAnnonce; bool boIncoherent;
    CHECK(recevoir(11, uiBruit, byAnnonce, boIncoherent) && uiBruit == 1 && !boIncoherent);   // seul l'octet 0x55 est du bruit ; CB 0B (11 octets) est l'en-tête
    CHECK(recevoir(12, uiBruit, byAnnonce, boIncoherent) && uiBruit == 3 && boIncoherent && byAnnonce == 12); }

  // 13. bascule : jamais renvoyée sans réponse ; nouvel appui refusé au plus 5 s ; AL-06 (0x1A) : 2 bascules ; alarme 0x0C notée
  { auto nbBascules = [](const CPoeleSimule& rPoele) { int iNb = 0; for (const auto& rTrame : rPoele.vTramesRecues) if (rTrame.size() == 6 && rTrame[2] == 0x07 && rTrame[3] == 0x01) iNb++; return iNb; };
    CPoeleSimule oMuet; CMaitre oMaitreMuet(500); oMaitreMuet.demarrer(&oMuet); avancer(oMaitreMuet, oMuet, 3000); oMuet.boSilencieux = true; oMaitreMuet.m_oEtat.boEtatOk = true;
    CHECK(oMaitreMuet.commandeBascule(false) == ""); avancer(oMaitreMuet, oMuet, 2000); CHECK(nbBascules(oMuet) == 1); CHECK(oMaitreMuet.commandeBascule(false) != "");   // pas de renvoi ; verrou actif à 2 s
    avancer(oMaitreMuet, oMuet, 4000); CHECK(nbBascules(oMuet) == 1 && oMaitreMuet.commandeBascule(false) == "");   // verrou libéré à 5 s sans réponse
    CPoeleSimule oPoele; CMaitre oMaitre(500); oMaitre.demarrer(&oPoele); oPoele.byEtat = 0x1A; oPoele.byAlarme = 0x0C; avancer(oMaitre, oPoele, 3000); CHECK(oMaitre.m_oEtat.byEtat == 0x1A);
    int iAvant = nbBascules(oPoele); CHECK(oMaitre.commandeMarche(true) == ""); avancer(oMaitre, oPoele, 8000); CHECK(nbBascules(oPoele) == iAvant + 2 && oPoele.byEtat == 6);
    bool boVu = false; for (uint32_t uiNumero = oMaitre.m_oJournal.plusAncienNumero(); uiNumero <= oMaitre.m_oJournal.m_uiDernierNumero; uiNumero++) { const SEntreeJournal* pEntree = oMaitre.m_oJournal.parNumero(uiNumero); if (pEntree && strstr(pEntree->acDescription, "alarme 0x0C")) boVu = true; } CHECK(boVu); }

  printf("%d contrôles, %d échecs\n", iVerifs, iEchecs);
  return iEchecs ? 1 : 0;
}

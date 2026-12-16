// Simulateur de poêle + bus half-duplex avec écho, pour tester la bibliothèque sans matériel.
#pragma once
#include "../firmware/ravelli-dual9/ravelli_json.h"
#include <deque>
#include <map>

struct CPoeleSimule : rv::IBus {
  uint32_t uiHorloge = 0; bool boEcho = true; bool boSilencieux = false; int iReponsesPerdues = 0; uint8_t byAdresse2Reponse = 0x00;
  std::deque<std::pair<uint32_t, uint8_t>> dqRx; std::vector<std::vector<uint8_t>> vTramesRecues;  // trames reçues par le poêle
  // état simulé
  uint8_t byEtat = 0, byAlarme = 0, byAmbiante = 0, byConsigne = 21, byPuissance = 3, byVentil = 6;
  uint8_t abyDate[6] = {30, 12, 7, 29, 11, 26};
  uint8_t aabyChrono[4][8] = {{32, 51, 0x1F, 3, 20, 20, 20, 6}, {60, 80, 0x60, 2, 19, 20, 20, 3}, {0, 6, 1, 1, 18, 20, 20, 1}, {100, 120, 0x7F, 5, 22, 20, 20, 6}};   // indexés comme sur le bus : 0 à 3 = chronos 1 à 4
  std::map<uint8_t, std::vector<uint8_t>> mapParam;
  int iNbBascules = 0;

  CPoeleSimule() {
    mapParam[0x52] = {5, 1, 5, 3}; mapParam[0x53] = {0x1f, 7, 0x29, 21}; mapParam[0x58] = {0x22, 0, 6, 6}; mapParam[0x61] = {0, 0, 1, 0}; mapParam[0x5e] = {0, 0, 1, 0};
    mapParam[0x5f] = {1, 0, 9, 9}; mapParam[0x60] = {8, 1, 0x14, 20}; mapParam[0x1f] = {0x12, 0x5a, 0xfa, 0xe6}; mapParam[0x5c] = {0x0e, 0, 0x0a, 1}; mapParam[0x5d] = {0x0e, 0, 0x0a, 5};
    mapParam[0x00] = {0x0a, 0x19, 0xff, 0x96}; mapParam[0x07] = {6, 1, 0x3b, 0x0a}; mapParam[0x0d] = {1, 3, 0xf0, 0x3c}; mapParam[0x15] = {0x27, 0x3c, 0x8c, 0x3c}; mapParam[0x17] = {0, 0, 1, 0};
    mapParam[0x1d] = {0x0f, 0, 1, 0}; mapParam[0x23] = {0x27, 0x0a, 0x64, 0x28}; mapParam[0x26] = {0, 0, 1, 0}; mapParam[0x63] = {0, 0, 1, 0}; mapParam[0x43] = {0x20, 0, 3, 3};
  }
  void ecrire(const uint8_t* pbyDonnees, size_t uiNb) override {
    std::vector<uint8_t> vbyTrame(pbyDonnees, pbyDonnees + uiNb); vTramesRecues.push_back(vbyTrame);
    uint32_t uiDate = uiHorloge;
    if (boEcho) for (size_t uiRang = 0; uiRang < uiNb; uiRang++) dqRx.push_back({uiDate + (uint32_t)(uiRang * 2), pbyDonnees[uiRang]});
    uiDate += (uint32_t)(uiNb * 2) + 15;
    if (boSilencieux) return;
    if (iReponsesPerdues > 0) { iReponsesPerdues--; return; }
    std::vector<uint8_t> vbyReponse = reply(vbyTrame);
    if (vbyReponse.empty()) return;
    for (size_t uiRang = 0; uiRang < vbyReponse.size(); uiRang++) dqRx.push_back({uiDate + (uint32_t)(uiRang * 2), vbyReponse[uiRang]});
  }
  int lire() override { if (!dqRx.empty() && dqRx.front().first <= uiHorloge) { uint8_t byOctet = dqRx.front().second; dqRx.pop_front(); return byOctet; } return -1; }
  uint32_t maintenant() override { return uiHorloge; }

  std::vector<uint8_t> trame(std::initializer_list<uint8_t> lstCorps) { rv::STrame vbyTrame = rv::construireTrame(0x11, byAdresse2Reponse, lstCorps); return std::vector<uint8_t>(vbyTrame.aby, vbyTrame.aby + vbyTrame.byNb); }
  std::vector<uint8_t> trameTableau(const std::vector<uint8_t>& lstCorps) { rv::STrame vbyTrame = rv::construireTrameTableau(0x11, byAdresse2Reponse, lstCorps.data(), lstCorps.size()); return std::vector<uint8_t>(vbyTrame.aby, vbyTrame.aby + vbyTrame.byNb); }
  std::vector<uint8_t> reply(const std::vector<uint8_t>& vbyTrame) {
    if (vbyTrame.size() < 5 || vbyTrame[0] != 0x21 || rv::calculerCrc16(vbyTrame.data(), vbyTrame.size()) != 0) return {};
    size_t uiCorps = vbyTrame.size() - 2; uint8_t byType = vbyTrame[2];
    auto octetCorps = [&](size_t uiRang) { return uiRang < uiCorps ? vbyTrame[uiRang] : (uint8_t)0; };
    if (byType == 0x11 && octetCorps(3) == 0 && octetCorps(4) == 1) { byAmbiante = octetCorps(5); return trame({0x11, 0, 1}); }
    if (byType == 0x01 && octetCorps(3) == 0) { auto itParam = mapParam.find(octetCorps(4)); if (itParam == mapParam.end()) return {}; std::vector<uint8_t> vbyCorps = {1, 0, octetCorps(4)}; vbyCorps.insert(vbyCorps.end(), itParam->second.begin(), itParam->second.end()); return trameTableau(vbyCorps); }
    if (byType == 0x02 && octetCorps(3) == 0) { mapParam[octetCorps(4)].resize(4); mapParam[octetCorps(4)][3] = octetCorps(5); if (octetCorps(4) == 0x53) byConsigne = octetCorps(5); if (octetCorps(4) == 0x52) byPuissance = octetCorps(5); if (octetCorps(4) == 0x58) byVentil = octetCorps(5); return trame({2, 0, octetCorps(4), octetCorps(5)}); }
    if (byType == 0x10 && octetCorps(3) == 7 && octetCorps(4) == 2) return trame({0x10, 7, 2, byEtat, 0});
    if (byType == 0x10 && octetCorps(3) == 7 && octetCorps(4) == 4) return trame({0x10, 7, 4, byEtat, 0, 0, byAlarme});
    if (byType == 0x10 && octetCorps(3) == 7 && octetCorps(4) == 1) return trame({0x10, 7, 1, 8});
    if (byType == 0x10 && octetCorps(3) == 0x0a && octetCorps(4) == 1) return trame({0x10, 0x0a, 1, 2});
    if (byType == 0x10 && octetCorps(3) == 0x13 && octetCorps(4) == 1) return trame({0x10, 0x13, 1, 0});
    if (byType == 0x10 && octetCorps(3) == 0x17 && octetCorps(4) == 1) return trame({0x10, 0x17, 1, 0});
    if (byType == 0x10 && octetCorps(3) == 0x1e && octetCorps(4) == 2) return trame({0x10, 0x1e, 2, 87, 0});
    if (byType == 0x10 && octetCorps(3) == 0x12 && octetCorps(4) == 1) return trame({0x10, 0x12, 1, 0x28});
    if (byType == 0x10 && octetCorps(3) == 0x01 && octetCorps(4) == 7) return trame({0x10, 1, 7, 0, 0, 40, 12, 52, 1, byEtat});   // ventil 40+12*100 ; foyer 52+1*100
    if (byType == 0x10 && octetCorps(3) == 0x0b && octetCorps(4) == 1) return trame({0x10, 0x0b, 1, 45});
    if (byType == 0x10 && octetCorps(3) == 0x0a && octetCorps(4) == 2) return trame({0x10, 0x0a, 2, 0, 33});
    if (byType == 0x07 && octetCorps(3) == 1) { iNbBascules++; byEtat = byEtat == 8 ? 1 : (byEtat == 0 ? 6 : 0); return trame({7, 1, 0}); }
    if (byType == 0x07 && octetCorps(3) == 8) return trame({7, 8, 0});
    if (byType == 0x07 && octetCorps(3) == 0x0c) return trame({7, 0x0c, 6});
    if (byType == 0x0f) return trame({0x0f, abyDate[0], abyDate[1], abyDate[2], abyDate[3], abyDate[4], abyDate[5]});
    if (byType == 0x08) { for (int uiRang = 0; uiRang < 6; uiRang++) abyDate[uiRang] = octetCorps(3 + uiRang); return trame({8, abyDate[0], abyDate[1], abyDate[2], abyDate[3], abyDate[4], abyDate[5]}); }
    if (byType == 0x04) { uint8_t uiNb = octetCorps(3); if (uiNb > 3) return {}; auto& abyChrono = aabyChrono[uiNb]; return trame({4, uiNb, abyChrono[0], abyChrono[1], abyChrono[2], abyChrono[3], abyChrono[4], abyChrono[5], abyChrono[6], abyChrono[7]}); }
    if (byType == 0x05) { uint8_t uiNb = octetCorps(3); if (uiNb > 3) return {}; for (int uiRang = 0; uiRang < 8; uiRang++) aabyChrono[uiNb][uiRang] = octetCorps(4 + uiRang); return trame({5, uiNb, octetCorps(4), octetCorps(5), octetCorps(6), octetCorps(7), octetCorps(8), octetCorps(9), octetCorps(10), octetCorps(11)}); }
    if (byType == 0x03) { uint8_t uiNb = octetCorps(3); return trame({3, uiNb, (uint8_t)(0x17 + uiNb % 2), (uint8_t)(10 + uiNb), 11, 26, 8, (uint8_t)(uiNb * 3)}); }
    if (byType == 0x06) return trame({6, 0x37, 0x4A, 0xA3, 0x05, 0x0C, 0x1A});     // total 18999 h, depuis entretien 1443 h, 6668 allumages (valeurs de l'afficheur)
    if (byType == 0x12) { std::vector<uint8_t> vbyCorps = {0x12}; const char* pcTexte = "KTR_AIR_MB01.02     "; vbyCorps.insert(vbyCorps.end(), pcTexte, pcTexte + 20); return trameTableau(vbyCorps); }
    if (byType == 0x0a) { std::vector<uint8_t> vbyCorps = {0x0a}; const char* pcTexte = "DUAL 9          "; vbyCorps.insert(vbyCorps.end(), pcTexte, pcTexte + 16); return trameTableau(vbyCorps); }
    return {};
  }
};

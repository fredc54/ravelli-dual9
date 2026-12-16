# Conventions de nommage et de code

Langue : commentaires en français, pertinents (le « pourquoi » plus que le « quoi »). Vocabulaire du poêle en français : « vis sans fin » (jamais « screw »), « foyer », « fumées », « arrêt en cours »… Le mot « thread » est accepté pour le programme.

## Préfixes (minuscules) puis nom en MixteCasse

| Préfixe | Type | Exemple |
|---|---|---|
| `bo` | booléen | `boMaitre` |
| `by` | octet (`uint8_t`) | `byAdresse2` |
| `us` | `uint16_t` | `usVisReste` |
| `ui` | entier non signé (`uint32_t`, `unsigned`) | `uiDelaiReponse` |
| `i` | entier signé | `iIndice` |
| `f` | `float` | `fDecalageAmbiante` |
| `d` | `double` | `dValeur` |
| `ch` | caractère | `chCourant` |
| `str` | `std::string` | `strDescription` |
| `pc` | `const char*` | `pcTopic` |
| `aby`, `ac`, `ao` | tableau d'octets, de caractères, d'objets | `aoParametre` |
| `vby`, `vo` | `std::vector` d'octets, d'objets | `voSondages` |
| `dq` | `std::deque` | `dqCommandes` |
| `p` | pointeur | `pbyTrame`, `pBus` |
| `fn` | `std::function` | `fnValeur` |
| `h` | handle système | `hMutex` |
| `o` | objet (struct / classe) | `oEtat`, `oConfig` |
| `e` | valeur d'énumération | `eType` |

- Membre de classe : `m_` + préfixe (`m_uiDernierSurBus`). Variable globale : `g_` (une seule, voir plus bas).
- Types : `S` struct (`SEtat`), `C` classe (`CMaitre`), `I` interface (`IBus`), `E` énumération (`ETypeTrame`). Constantes d'énumération : `E_..._...`.
- Constantes et macros : `MAJUSCULES` (`#define` autorisés).
- Fonctions : verbe en minuscule puis MixteCasse (`calculerCrc16`, `commandeConsigne`).
- Aucune variable d'une lettre. Boucles : `uiRang`, `iIndice`, `uiOctet`…

## Variables globales

Aucune, sauf **une** : `g_oApplication` dans `ravelli-dual9.ino`. Justification : Arduino impose `setup()` et `loop()` comme fonctions libres sans paramètre, il faut donc un objet que les deux atteignent. Tout le reste (état, configuration, serveur web, MQTT) vit dans cet objet.

## Règle de travail

Ne pas modifier le code ni les commentaires sans nécessité ou sans demande explicite.

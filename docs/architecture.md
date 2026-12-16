# Architecture du firmware

Le module joue le rôle de la télécommande « Touch » du poêle et publie tout dans Home Assistant (MQTT, découverte automatique, base `ravelli/dual9`). Il fournit aussi une page web de debug et une page de configuration.

![Architecture](architecture.svg)

**Version :** voir `PROJET_VERSION` (beta v0.66 à ce jour ; passera en **v1.0** quand tout fonctionnera à 100 %). Elle se change à un seul endroit : `firmware/ravelli-dual9/config_projet.h`. Elle s'affiche sur les deux pages web, dans la console série et dans Home Assistant (entité « Version du module ESP32 »).

## Arborescence

| Dossier / fichier | Rôle |
|---|---|
| `firmware/ravelli-dual9/` | Le croquis Arduino (à ouvrir dans l'IDE) |
| `firmware/ravelli-dual9/ravelli-dual9.ino` | Seulement `setup()` / `loop()` + l'unique variable globale (voir `NOMMAGE.md`) |
| `.../config_projet.h` | Nom, version, broches et temporisations par défaut |
| `.../ravelli_protocole.h` | Protocole du poêle : CRC, trames, décodage, assemblage |
| `.../ravelli_maitre.h` | Maître du bus : file de commandes, relectures, journal, statistiques |
| `.../ravelli_json.h` | Sérialisation pour la page de debug et l'export CSV |
| `.../reseau_config.h` | Configuration Wi-Fi / MQTT / broches, enregistrée dans la mémoire du module |
| `.../profils_poele.h` | Profils de poêle (« Dual 9 », « Complet ») : fonctions lues/envoyées et entités HA propres au modèle |
| `.../alarmes_poele.h` | **Table unique des alarmes** (libellé, cause, solution), d'après la notice Ravelli Dual 9 rév. 04/03/2021 |
| `.../registre_inconnues.h` | Registre en RAM des trames inconnues valides (page « Inconnues », export CSV) |
| `.../identifiants.h` | Wi-Fi / MQTT par défaut (à remplir une fois) |
| `.../liaison_poele.h` | Liaison série directe sur le module radio (3 broches) |
| `.../pages_web.h` | Pages HTML de configuration et de debug |
| `.../application.h` | Application : entités Home Assistant, MQTT, serveur web, point d'accès |
| `tests/` | Tests sur PC (poêle simulé), `./tests/lancer_tests.sh` (g++ suffit) |
| `NOMMAGE.md` | Conventions de nommage et de code |


## Tests

`./tests/lancer_tests.sh` : 146 contrôles du protocole et du maître (poêle simulé, dont l'allumage en état 8 qui doit envoyer `onoff` et passer à l'état 1) puis la vérification de l'application complète (83 entités Home Assistant en profil « Dual 9 », JSON de découverte, configuration réseau, pages).


## Principes de code

Conventions de nommage et de code : [../NOMMAGE.md](../NOMMAGE.md). Aucune variable globale hors cas justifié, constantes en `#define` majuscules, commentaires en français, aucun fichier du protocole ne dépend d'Arduino (tout se teste sur PC).

# Ravelli Dual 9 — module ESP32 pour Home Assistant

**Pilote ton poêle à granulés Ravelli Dual 9 depuis Home Assistant, avec un ESP32 et un petit module radio à quelques euros.**

Le module écoute et commande le poêle par la même radio 868 MHz que la télécommande « Touch », puis publie tout dans Home Assistant par MQTT : état, températures, consigne, puissance, programmation, compteurs, et alarmes avec leur cause et leur solution.

![Comment ça marche](docs/architecture.svg)

> **Statut : beta (v0.66).** Validé sur un seul poêle : un Ravelli Dual 9 non canalisable. Projet personnel, sans lien avec Ravelli. Il envoie de vraies commandes à un appareil de chauffage : à utiliser à tes risques, sans garantie (voir la [licence](LICENSE)). **Lis [docs/securite.md](docs/securite.md) avant de le brancher.**

## Pourquoi ce projet ?

La télécommande du Dual 9 est le seul moyen de dialoguer avec le poêle : pas de Wi-Fi, pas d'application, pas d'intégration. Ce module s'insère à côté d'elle, sans rien modifier au poêle, et le rend visible et pilotable partout : automatisations, tableau de bord, notifications en cas d'alarme.

## Ce que fait le module

- **Joue le rôle de la télécommande** : lit l'état, allume et éteint, règle consigne et puissance, lit et écrit la programmation (4 chronos) et l'heure du poêle.
- **S'intègre tout seul à Home Assistant** : environ 84 entités et un thermostat par découverte MQTT, sans YAML à écrire.
- **Explique les alarmes** : libellé, cause et solution tirés de la notice du Dual 9, plus l'historique des 10 dernières.
- **Reste discret** : par défaut il écoute seulement et la télécommande reste le thermostat ; il peut aussi envoyer lui-même la température ambiante.
- **Se règle sans recompiler** : page web de configuration (Wi-Fi, MQTT, broches, profil du poêle), mise à jour du programme par Wi-Fi, point d'accès de secours.
- **Se diagnostique seul** : page de debug avec journal des trames, statistiques de fiabilité, trames inconnues exportables en CSV.
- **Se teste sans poêle** : une suite de tests sur PC avec un poêle simulé.

## Démarrage rapide

1. Câbler l'ESP32 au module radio ([schéma](docs/cablage.md)) : 7 fils, tout en 3,3 V.
2. Ouvrir `firmware/ravelli-dual9/ravelli-dual9.ino` dans l'Arduino IDE (carte esp32 3.x + bibliothèque PubSubClient) et téléverser.
3. Se connecter au Wi-Fi `Ravelli-Dual9-XXXX` créé par le module et renseigner son Wi-Fi, son MQTT et **un mot de passe web**.
4. Les entités apparaissent sous l'appareil « Poêle Ravelli Dual 9 » dans Home Assistant.

Le détail pas à pas, avec le dépannage : **[docs/tutoriel.md](docs/tutoriel.md)**.

## Matériel

| Pièce | Remarque |
|---|---|
| ESP32 (DevKit « VROOM ») | alimenté en micro USB |
| Module radio AUR.EL RTX-868-869-FSK | le même que celui de la télécommande ; 3,3 V ; [fiche technique](docs/fiches/AUREL_RTX-868-869-FSK_fiche-technique.pdf) |
| 7 fils Dupont | 3 × 3,3 V, 3 signaux, 1 masse |
| Boîtier imprimé en 3D (optionnel) | source OpenSCAD et STL dans [`boitier/`](boitier/) ; premier jet à améliorer |
| Home Assistant + courtier MQTT | par exemple Mosquitto |

![Schéma de câblage](docs/cablage.svg)

## Documentation

| Document | Contenu |
|---|---|
| [Tutoriel](docs/tutoriel.md) | du matériel au thermostat, pas à pas, avec dépannage |
| [Home Assistant](docs/home-assistant.md) | intégration HACS, vue de tableau de bord complète, automatisations |
| [Câblage](docs/cablage.md) | broches, niveaux, séquence d'émission radio ; [brochage du module](docs/module-radio-brochage.svg) |
| [Sécurité](docs/securite.md) | points faibles connus et bonnes pratiques |
| [Utilisation](docs/utilisation.md) | configuration, mise à jour par Wi-Fi, température ambiante |
| [Protocole](docs/protocole.md) | trames, CRC, requêtes, états, alarmes |
| [Modèles et profils](docs/modeles-et-profils.md) | Dual 9, autres modèles, comment adapter |
| [Architecture](docs/architecture.md) | organisation du code, tests |
| [Boîtier](docs/boitier.md) | boîtier 3D, premier jet |
| [Historique des versions](docs/historique-versions.md) | journal détaillé du développement |
| [Conventions de code](NOMMAGE.md) | nommage et style |

## Autres modèles de poêle

Le module est écrit et testé pour le Dual 9. Le choix « Profil du poêle » décide de ce qui est envoyé au poêle et des entités créées (profils « Dual 9 » et « Complet »). Pour essayer un autre modèle en toute sécurité (écoute d'abord, jamais de trames au hasard) : [docs/modeles-et-profils.md](docs/modeles-et-profils.md).

## Feuille de route

- [ ] Protéger la mise à jour par l'IDE (ArduinoOTA) et activer la protection de la page web dès le premier démarrage ([sécurité](docs/securite.md)).
- [x] **Intégration Home Assistant** (composant personnalisé, installable avec HACS) : détection du module, configuration guidée, alerte « module hors ligne », et vue de tableau de bord complète ([guide](docs/home-assistant.md)). Beta : pas encore essayée dans une vraie installation Home Assistant.
- [ ] Boîtier plus propre, avec fils maintenus.
- [ ] Validation sur d'autres modèles Ravelli, grâce aux profils.
- [ ] Version 1.0 quand tout aura été validé à 100 %.

## Contribuer

Les retours sont bienvenus, surtout : des constats sur d'autres modèles de poêle (trames, réponses, comportements), des améliorations du boîtier, des corrections de la documentation. Avant de proposer du code, lance `./tests/lancer_tests.sh` et lis [NOMMAGE.md](NOMMAGE.md). Ne joins jamais tes identifiants dans un ticket.

## Tests

`./tests/lancer_tests.sh` : 146 contrôles du protocole et du maître du bus, puis la vérification de l'application complète (entités Home Assistant, configuration, pages web). Il suffit de `g++`, sans ESP32 ni Arduino.

## Licence

[GNU GPL v3](LICENSE) : tu peux utiliser, modifier et redistribuer ce code, à condition de publier tes modifications sous la même licence. La fiche technique du module radio reste la propriété de son fabricant, AUR.EL SpA.

## Remerciements et sources

La connaissance du protocole vient de l'observation du poêle et de la télécommande, ainsi que des projets Python2Ravelli et MQTT2Ravelli et du fil « Ravelli Gateway » du forum Arduino. Les libellés d'alarme viennent de la notice Ravelli Dual 9 (révision du 04/03/2021).

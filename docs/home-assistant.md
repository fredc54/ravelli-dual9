# Dans Home Assistant

Le module publie tout seul ses entités par **découverte MQTT** : il n'y a rien à écrire dans `configuration.yaml`. Cette page explique ce que tu obtiens, comment ajouter l'intégration (facultative mais plus agréable) et comment afficher une vue complète.

## 1. Prérequis

- Home Assistant avec l'intégration **MQTT** configurée sur un courtier (par exemple le module complémentaire *Mosquitto broker*).
- Le module ESP32 allumé, relié au même courtier (voir le [tutoriel](tutoriel.md), étape MQTT).

Dès que le module se connecte, l'appareil **Poêle Ravelli Dual 9** apparaît dans *Paramètres → Appareils et services → MQTT*, avec environ 84 entités et un thermostat.

## 2. Ajouter l'intégration (HACS)

L'intégration `ravelli_dual9` ne remplace pas la découverte MQTT : elle la complète.

| Elle apporte | Détail |
|---|---|
| Détection automatique | Le module est proposé dans *Paramètres → Appareils et services* dès qu'il est en ligne : un clic sur « Configurer ». |
| Configuration guidée | Vérifie que le module répond sur le sujet MQTT choisi (par défaut `ravelli/dual9`). |
| Alerte | Un avertissement apparaît dans *Paramètres → Réparations* quand le module est hors ligne. Il disparaît seul au retour. |

**Installation avec HACS :**
1. Dans HACS : menu ⋮ → *Dépôts personnalisés* → colle `https://github.com/fredc54/ravelli-dual9`, type **Intégration** → *Ajouter*.
2. Cherche « Ravelli Dual 9 » dans HACS → *Télécharger* → redémarre Home Assistant.
3. *Paramètres → Appareils et services → Ajouter une intégration → Ravelli Dual 9* (ou « Configurer » sur la carte détectée).

**Installation à la main (sans HACS) :** copie le dossier `custom_components/ravelli_dual9` du dépôt dans le dossier `config/custom_components/` de Home Assistant, puis redémarre.

> **Statut :** l'intégration est en beta. Elle n'a pas encore été essayée dans une vraie installation de Home Assistant. Si quelque chose ne fonctionne pas, ouvre une *issue* en indiquant ta version de Home Assistant et le journal (*Paramètres → Système → Journaux*). Le module fonctionne très bien sans elle.

Pour changer le sujet MQTT de base, il faut aussi le changer dans la page du module (onglet MQTT), puis supprimer et rajouter l'intégration.

## 3. Afficher une vue complète

Le fichier [`dashboard/vue-poele.yaml`](../dashboard/vue-poele.yaml) contient une vue qui regroupe **toutes** les entités du module, par thème :

| Carte | Contenu |
|---|---|
| Thermostat | consigne et mode, comme sur la télécommande |
| État | marche, état du poêle, alarme, dernière alarme, températures, ventilateur |
| Commandes | marche/arrêt, consigne, puissance, chronothermostat, mode confort, rafraîchir |
| Compteurs et vis sans fin | heures depuis l'entretien, heures totales, allumages, horloge |
| Chrono 1 à 4 | début, fin, jours, puissance, consigne de chaque plage |
| Alarmes de la notice | chaque code avec sa cause et sa solution |
| Module ESP32 | versions, Wi-Fi, temps de fonctionnement, mode d'émission |
| Liaison radio | réussite des requêtes, reprises, délais, trames inconnues |
| Paramètres avancés | paramètres lus dans la carte du poêle |

**Pour l'utiliser :**
1. Ouvre un tableau de bord → ⋮ → *Modifier le tableau de bord* → ⋮ → *Éditeur de configuration brut*.
2. Colle le contenu du fichier à la suite de la liste `views:` (même alignement que les autres vues).
3. Enregistre.

Les identifiants du fichier (`sensor.poele_ravelli_dual_9_…`) sont ceux que Home Assistant fabrique à partir des noms. Si tu as renommé l'appareil ou une entité, remplace l'identifiant concerné (*Paramètres → Entités* te donne le bon).

Avec le profil **Complet** du module ([modèles et profils](modeles-et-profils.md)), 6 entités s'ajoutent (fumées, ventilation…) : ajoute-les à la main dans la vue si tu les utilises.

## 4. Automatisations utiles

- **Notification en cas d'alarme :** déclencheur sur l'entité binaire *Alarme* qui passe à « marche » ; le message peut reprendre *Dernière alarme*.
- **Module hors ligne :** le module envoie un message « offline » à sa déconnexion, utilisable comme déclencheur.
- **Allumage programmé :** utilise l'interrupteur *Marche* et le thermostat, ou les chronos du poêle.

Rappel : la commande marche/arrêt du poêle est une **bascule** (la même commande allume et éteint). Le module ne la renvoie jamais seul, pour ne pas éteindre un poêle qui vient de s'allumer.

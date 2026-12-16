# Utilisation

## Configuration

Onglets : **Wi-Fi** (recherche des réseaux) · **MQTT** · **Appareil** (nom du module, protection de la page web) · **Matériel** (liaison avec le poêle, broches) · **Infos** · **Maintenance**.
Les champs de mot de passe ont un bouton **Afficher / Masquer** à côté. Un mot de passe déjà enregistré n'est jamais renvoyé au navigateur : champ vide = on le garde.

- Le point d'accès de secours revient tout seul si le Wi-Fi est perdu plus de 2 min, et s'éteint 3 min après le retour du réseau.
- Bouton **BOOT** maintenu 5 s : point d'accès ; 15 s : réinitialisation complète.


## Mise à jour du programme par le Wi-Fi (sans câble)

La mise à jour par la page web **existe** : onglet **Maintenance** de `http://nom.local/config`.

1. Dans l'IDE : **Croquis → Exporter le binaire compilé**. Le fichier `ravelli-dual9.ino.bin` (celui qui n'est **pas** `bootloader` ni `partitions`) est créé dans le dossier du croquis.
2. Ouvrir `http://nom.local/config` → Maintenance → choisir le `.bin` → **Mettre à jour le programme**. Le module redémarre seul.
3. Si un identifiant web est défini, il est demandé (le transfert est refusé sans lui).

La mise à jour par l'IDE (Wi-Fi, ArduinoOTA) reste aussi disponible : le module apparaît dans Outils → Port avec son nom.


## Température ambiante

Le poêle n'a pas de sonde d'ambiance : elle est dans la télécommande. Par défaut le module **écoute seulement** (la télécommande reste le thermostat). Pour qu'il envoie la température lui-même : activer les relectures périodiques (page de debug → Réglages) et fournir la valeur par un topic MQTT externe (ex. `zigbee2mqtt/salon` + clé `temperature`), par `ravelli/dual9/room_temp/set` ou par l'entité « Température ambiante envoyée ». Au-delà de 15 min sans valeur, l'envoi s'arrête.


## Non vérifié sur le matériel

Le module tourne sur le Dual 9 (liaison directe, lecture et commandes). Reste à valider : la règle d'horloge (heure d'été/hiver, contrôle à 10 h), le test de liaison, l'interprétation de `10 0A 02`, et les lectures du profil « Complet » sur un poêle canalisable. Les constats sur le Dual 9 sont dans la section « Constats sur le Dual 9 ».


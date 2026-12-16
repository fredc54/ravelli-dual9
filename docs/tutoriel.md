# Tutoriel : du matériel au thermostat dans Home Assistant

Durée : une à deux heures. Niveau : à l'aise avec l'Arduino IDE et un fer ou des fils Dupont.

## 0. Ce qu'il te faut

- Un poêle **Ravelli Dual 9** avec sa télécommande « Touch » (le module la remplace ou l'écoute).
- Un **ESP32** (DevKit « VROOM ») et un **module radio AUR.EL RTX-868-869-FSK** (le même que dans la télécommande).
- 7 fils Dupont.
- **Home Assistant** avec l'intégration **MQTT** et un courtier (par exemple Mosquitto).
- L'**Arduino IDE** 2.x.

## 1. Câbler

Hors tension, suis le schéma de [cablage.md](cablage.md) : 3 fils vers le 3V3 (broches 5, 6 et 11 du module), 3 signaux (GPIO 16, 17, 4) et la masse. Tout est en 3,3 V : ne branche **jamais** le module en 5 V.

## 2. Préparer l'IDE

1. *Gestionnaire de cartes* : installe **esp32 by Espressif Systems**, version 3.x.
2. *Gestionnaire de bibliothèques* : installe **PubSubClient** (Nick O'Leary).

## 3. Préparer les identifiants (facultatif)

Dans `firmware/ravelli-dual9/`, copie `identifiants.exemple.h` en `identifiants.h` et remplis le Wi-Fi et le MQTT. Ce fichier est ignoré par git : ne le publie jamais. Tu peux aussi tout laisser vide et saisir ces valeurs à l'étape 5.

## 4. Téléverser

1. Ouvre `firmware/ravelli-dual9/ravelli-dual9.ino`.
2. Carte : **ESP32 Dev Module**. Schéma de partition : **Default 4MB with spiffs** (nécessaire aux mises à jour par Wi-Fi).
3. Téléverse par USB. C'est la seule fois où il faut un câble.

## 5. Première configuration

1. Si le module ne connaît pas encore ton Wi-Fi, il crée le réseau **Ravelli-Dual9-XXXX** (sans mot de passe). Connecte-toi dessus : la page de configuration s'ouvre seule (sinon `http://192.168.4.1`).
2. Onglet **Wi-Fi** : choisis ton réseau et saisis son mot de passe.
3. Onglet **MQTT** : adresse du courtier, port, identifiant et mot de passe.
4. Onglet **Appareil** : **définis un identifiant et un mot de passe web** (voir [securite.md](securite.md)).
5. Onglet **Matériel** : laisse les broches par défaut si tu as suivi le schéma.
6. Enregistre : le module redémarre et rejoint ton réseau. Ensuite : `http://ravelli-dual9.local/` (debug) et `/config`.

Conseil : dans ton routeur, réserve une adresse IP au module par son adresse MAC (visible dans l'onglet Infos).

## 6. Vérifier la liaison avec le poêle

1. Poêle sous tension, ouvre la page de debug : le **journal** doit se remplir de trames dès que tu appuies sur la télécommande.
2. Appuie sur **Rafraîchir** : le module interroge le poêle (état, foyer, consigne…). Les réponses arrivent en 100 à 150 ms.
3. Regarde le **taux de réussite** des requêtes : avec le Dual 9, il est d'environ 99 % grâce aux reprises. Quelques « sans réponse » sont normaux (la radio perd des trames).
4. Si rien ne répond : bouton **Tester la liaison** (Configuration → Matériel). Il essaie les modes d'émission et garde le meilleur. Les réglages qui marchent sur le Dual 9 sont déjà les valeurs par défaut.

## 7. Home Assistant

1. Les entités apparaissent d'elles-mêmes sous l'appareil **Poêle Ravelli Dual 9** (environ 84 entités) : état, température, consigne, puissance, chronos, compteurs, alarmes, diagnostic bus.
2. Un **thermostat** permet d'allumer, d'éteindre et de régler la consigne.
3. Le capteur **Table des alarmes** contient la liste complète (libellé, cause, solution) pour construire une page d'aide.

## 8. La température ambiante (facultatif)

Le poêle n'a pas de sonde d'ambiance : elle est dans la télécommande. Par défaut, le module **écoute seulement** et la télécommande reste le thermostat. Pour que le module envoie lui-même la température : active les relectures périodiques (page de debug → Réglages) et fournis la valeur par un topic MQTT externe (par exemple `zigbee2mqtt/salon` avec la clé `temperature`), par `ravelli/dual9/room_temp/set`, ou par une entité Home Assistant. Au-delà de 15 minutes sans valeur, l'envoi s'arrête.

## 9. Mises à jour sans câble

Arduino IDE → *Croquis → Exporter le binaire compilé*, puis `/config` → **Maintenance** → choisir le `.bin` (celui qui n'est ni `bootloader` ni `partitions`).

## Dépannage

| Symptôme | Piste |
|---|---|
| Le journal reste vide | vérifier le 3,3 V, ENABLE (broche 11) et la masse ; l'analyse du signal (Configuration → Matériel) dit si le module capte quelque chose : environ 30 % d'impulsions calées = bruit, plus de 80 % = vrai signal |
| On voit la télécommande mais le poêle ne répond pas à nos requêtes | vérifier la broche de direction (GPIO 4 → broche 12) ; lancer « Tester la liaison » |
| Des entités « indisponibles » | normal si le module est éteint ; les valeurs de réglage gardent leur dernière valeur |
| Le poêle bipe à heure fixe | c'est la lecture ou l'écriture de son horloge ; le firmware la limite déjà (voir [protocole.md](protocole.md)) |
| Température des fumées « inconnue » | normal sur un Dual 9 non canalisable : entité masquée par le profil (voir [modeles-et-profils.md](modeles-et-profils.md)) |
| Le module ne rejoint plus le Wi-Fi | au bout de 2 min, il recrée son point d'accès ; ou bouton BOOT maintenu 5 s |
| Tout remettre à zéro | bouton BOOT maintenu 15 s |

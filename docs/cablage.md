# Câblage

![Schéma de câblage](cablage.svg)

## Module radio AUR.EL RTX-868-869-FSK

Émetteur-récepteur FSK à 868 MHz, alimenté en **2,1 à 3,6 V** : il se branche **directement** sur l'ESP32 (3,3 V), sans adaptateur de niveau. Ne jamais l'alimenter en 5 V.

| Module (n° de broche, fiche AUR.EL) | Fonction | ESP32 (défaut, modifiable dans `/config`) |
|---|---|---|
| 5 | alimentation Vcc | 3V3 |
| 11 | ENABLE (haut = actif, bas = veille) | 3V3 |
| 6 | CN/SEL, choix du canal radio | 3V3 |
| 9 | données à émettre (entrée du module) | GPIO 16 (TX de l'ESP32) |
| 10 | données reçues (sortie du module) | GPIO 17 (RX de l'ESP32) |
| 12 | TX/RX : bas = réception, haut = émission | GPIO 4 |
| 8 (ou 13) | masse | GND |

- **Masse** : les broches 1 à 4, 8 et 13 sont toutes des masses ; le montage de l'auteur utilise 8 (ou 13) et laisse 1 à 4 et 7 non connectées.
- **Broche de direction (12)** : obligatoire. Au repos elle reste basse (réception) ; le firmware la monte pendant l'émission.
- **Broche 6 (canal)** : reliée au 3V3 sur le montage de l'auteur, ce qui sélectionne 869,85 MHz d'après la fiche ; non connectée = 868,3 MHz.
- **Repérage physique** : voir le [brochage du module](module-radio-brochage.svg). La fiche du fabricant ne numérote pas toujours les broches de la même façon selon les tableaux ; vérifie l'alimentation avant de brancher.
- **Fiche du fabricant** : AUR.EL RTX-868-869-FSK, « Preliminary Specification », rév. A du 19.02.2014, document du fabricant joint pour commodité : [fiches/AUREL_RTX-868-869-FSK_fiche-technique.pdf](fiches/AUREL_RTX-868-869-FSK_fiche-technique.pdf). Elle reste la propriété d'AUR.EL SpA. Sa page 3 numérote certaines broches différemment de sa page 2 (tableau des caractéristiques) : c'est la page 2 et le dessin de la page 1 qui font foi, comme dans ce dépôt.
- **Variante avec un Arduino Nano 5 V** (ancien montage) : la broche 9 du module (données à émettre) recevait D11 à travers une diode, avec une résistance de rappel vers 3,3 V ; broche 12 sur D9, broche 10 sur D10. Avec un ESP32 en 3,3 V, rien de tout cela n'est nécessaire.
- Les numéros de broches de l'ESP32 se changent dans `/config` → Matériel (défauts dans `config_projet.h`).

## Liaison série

- UART 8N1, **4800 bauds**, **niveaux inversés** (valeurs fixes dans le firmware).
- Liaison semi-duplex : le module radio émet ou reçoit, jamais les deux.

## Séquence d'émission

Pour envoyer une trame :

1. direction au repos (réception), attente 3 300 µs ;
2. direction en émission, attente 200 µs, puis 400 µs, puis 40 ms ;
3. préambule `UU` (`0x55 0x55`) ;
4. silence de 3,3 ms (le poêle ne répond que s'il est respecté) ;
5. en-tête `BC` + longueur, puis la trame ;
6. attente de fin d'émission, 600 µs, retour en réception.

Le choix du « mode d'émission » (0, 1 ou 2) est réglable dans la page de debug ; le mode 1 est le défaut qui fonctionne. Les temporisations sont dans `firmware/ravelli-dual9/config_projet.h`.

## Alimentation et boîtier

L'ESP32 est alimenté par son connecteur micro USB ; il alimente le module radio par sa broche 3V3. Pour le boîtier : [boitier.md](boitier.md).

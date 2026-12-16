# Protocole radio du poêle (Ravelli Dual 9)

Ce qui suit décrit ce que le firmware émet et décode. Les sources de vérité sont `firmware/ravelli-dual9/ravelli_protocole.h` (trames, décodage) et `alarmes_poele.h` (alarmes). Le protocole a été établi en observant la télécommande « Touch » et le poêle, et recoupé avec les projets Python2Ravelli et MQTT2Ravelli.

## Couche radio

- Module AUR.EL RTX-868-869-FSK, UART 4800 bauds 8N1, niveaux inversés, semi-duplex (voir [cablage.md](cablage.md)).
- Chaque message radio : préambule `UU` (`55 55`), silence de 3,3 ms, **en-tête** `BC LL` (émis par la télécommande) ou `CB LL` (émis par le poêle), puis la trame de `LL` octets.
  Exemple : `BC 07 21 51 10 07 04 xx xx`.
- Le poêle ne répond que si le silence de 3,3 ms après `UU` est respecté.
- Un récepteur radio sans porteuse sort du bruit en continu : seule une trame au CRC valide compte comme activité du bus.

## Trame

```
[origine] [adresse 2] [corps ...] [CRC haut] [CRC bas]
```

| Champ | Valeur |
|---|---|
| origine | `21` = télécommande → poêle ; `11` = poêle → télécommande |
| adresse 2 | `51` en sans fil avec ce poêle (valeur par défaut) ; `00` en filaire ; `CC` citée par le forum « Ravelli Gateway » mais sans effet avec ce poêle ; réglable dans la page de debug |
| corps | commande et paramètres (voir plus bas) |
| CRC | **CRC16/XMODEM** (valeur initiale 0, polynôme `0x1021`), octet de poids fort en premier |

Propriété pratique : le CRC calculé sur une trame complète, CRC compris, vaut toujours **0**. Longueur maximale plausible : 32 octets (la plus longue vue : 25).

Le poêle répond à toute trame qu'il reconnaît, avec la même clé de commande (`10 07 04` → réponse `11 51 10 07 04 …`). Temps de réponse mesuré : 112 à 155 ms. Environ la moitié des tentatives radio échouent : le firmware reprend jusqu'à 5 fois les lectures, mais **ne renvoie jamais** une commande de bascule (voir plus bas).

## Requêtes (télécommande → poêle)

Corps après l'adresse 2 :

| Corps | Rôle |
|---|---|
| `11 00 01 TT` | température ambiante `TT` (°C), envoyée toutes les 30 s par la télécommande |
| `01 00 NN` | lire le paramètre `NN` |
| `02 00 NN VV` | écrire la valeur `VV` dans le paramètre `NN` |
| `10 07 02` | état court |
| `10 07 04` | **état long + alarme** |
| `10 07 01` | affichage alarme |
| `10 0A 01` | affichage alarme (suite) |
| `10 0A 02` | durée restante de la vis sans fin |
| `10 0B 01` | durée de chargement de la vis sans fin |
| `10 01 07` | foyer : vitesse du ventilateur, température du foyer, état |
| `10 12 01` | température de la carte électronique |
| `10 13 01` | suite ventilation |
| `10 17 01` | écran de synthèse 2 |
| `13` | écran de synthèse 1 |
| `10 1E 02` | température des fumées (le Dual 9 ne répond pas) |
| `07 01` | **marche / arrêt** (bascule : la même trame allume et éteint) |
| `07 08` | charger la vis sans fin |
| `0F` / `08 mm hh js jj MM aa` | lire / écrire la date et l'heure du poêle |
| `04 n` / `05 n …` | lire / écrire le chrono `n` (4 chronos) |
| `03 n` | entrée `n` de l'historique des alarmes (10 entrées) |
| `06` | compteurs |
| `12` / `0A` | version de la carte / du modèle |

### Paramètres utiles (`01 00 NN`)

| NN | Rôle |
|---|---|
| `52` | puissance de chauffe |
| `53` | consigne de température |
| `58` | ventilation (0 à 6, 6 = auto) : sans effet sur un poêle non canalisable |
| `5C` / `5D` | réglage granulés / air |
| `5E` à `61` | confort climat, retard d'extinction, écart de redémarrage, chronothermostat |
| `00`, `07`, `0D`, `15`, `17`, `1D`, `23`, `26` | paramètres de la carte (TRF1, 9, 15, 23, 25, 31, 36, 39) |

### Marche / arrêt

La trame `07 01` bascule l'état. Pour éviter un double envoi (qui rallumerait puis éteindrait), le firmware : envoie une seule fois, relit l'état, refuse un nouvel appui tant que l'état n'a pas changé (5 s au plus), et n'envoie rien si l'état voulu est déjà atteint.

## Réponses (poêle → télécommande), octets décodés

Indices comptés depuis le premier octet de la trame (origine = 0).

| Réponse à | Contenu décodé |
|---|---|
| `10 07 04` | `[5]` code d'état ; `[8]` état simple ou code d'alarme |
| `06` | trois mots de 16 bits, **octet bas puis octet haut** : `[3][4]` heures totales, `[5][6]` heures partielles (depuis l'entretien), `[7][8]` nombre d'allumages |
| `10 12 01` | `[5]` température de la carte en **demi-degrés** (`[5] / 2` °C) |
| `10 01 07` | vitesse du ventilateur et température du foyer, chacune en « unité + 100 × centaine » |
| `01 00 NN` | `[8]` valeur du paramètre |

Exemple vérifié sur l'afficheur de la télécommande : `A3 05` = 1 443 h, `37 4A` = 18 999 h, `0C 1A` = 6 668 allumages.

### Codes d'état (octet `[5]` de l'état long)

| Code | État |
|---|---|
| `00` | arrêté |
| `01` | nettoyage du foyer |
| `02` | attente arrivée des granulés |
| `03` | allumage, arrivée des granulés |
| `05` | foyer ventilé, flamme présente |
| `06` | travail (ventilation frontale) |
| `07` | sablier, nettoyage du brasier |
| `08` | arrêt en cours, nettoyage final |
| `09` | mode éco |
| `0B` | défaut alarme |
| `11` | modulation (consigne atteinte) |

D'autres codes (`0A`, `12`, `13`, `17`, `1A`…) sont repris d'autres projets et non vérifiés sur le Dual 9 ; un code absent s'affiche « inconnu ».

### Alarmes (octet `[8]` de l'état long)

Les valeurs 0 à 4 et 6 à 8 gardent leur nom d'état (arrêt, pause, marche…) tant que rien ne prouve que cet octet porte le numéro d'alarme de la notice. Les autres valeurs sont cherchées dans `alarmes_poele.h`, qui contient pour chaque code un libellé, une cause et une solution tirés de la notice du Dual 9 : codes 1 à 8, 12, 14, 15, 19, 25. Les codes 9, 10, 16 (hydro) et 17 (aucun flux) sont connus du firmware mais absents de la notice du Dual 9 : libellé seul. Un code inconnu s'affiche « Alarme code N (inconnue) », sans rien inventer.

## Trames inconnues

Toute trame qui n'est pas reconnue est conservée **en RAM** (jamais en flash, pour ne pas user la mémoire) si son CRC est correct et si son en-tête radio `CB LL` / `BC LL` est cohérent ; sinon c'est du bruit et elle est seulement comptée. La page « Inconnues » les trie et les exporte en CSV : c'est l'outil pour compléter ce dictionnaire sur un autre modèle.

## Bips du poêle

Lire ou écrire l'horloge du poêle (`0F`, `08`) le fait bipper. Le firmware ne la lit donc qu'au démarrage du module, 30 minutes après un changement d'heure et une fois par jour à 10 h, et ne la corrige que si l'écart dépasse 5 minutes (démarrage) ou 1 minute (changement d'heure, 10 h).

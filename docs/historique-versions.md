# Historique des versions

Journal chronologique du développement (alpha v0.02 à beta v0.66). Il garde les raisons de chaque choix et les essais faits sur le poêle. Certaines valeurs ont changé depuis : en cas de différence, ce sont les autres documents et le code qui font foi.

## Ne plus retaper le Wi-Fi (alpha v0.02)

Remplir **une fois** `firmware/ravelli-dual9/identifiants.h` (SSID, mot de passe, MQTT, IP fixe éventuelle) : ces valeurs servent chaque fois que la mémoire du module est vide (téléversement avec effacement, réinitialisation). Ce qui est enregistré depuis `/config` reste prioritaire.

Wi-Fi : économie d'énergie coupée (`WiFi.setSleep(false)`), reconnexion automatique avec reprise complète toutes les 15 s si le lien tombe, nom d'hôte appliqué avant le mode station, IP fixe en option (onglet Wi-Fi ou `identifiants.h`).

## Disponibilité dans Home Assistant (alpha v0.04)

Le module publie `ravelli/dual9/poele` (`online` / `offline`, retenu) selon que le poêle répond (une trame valide reçue dans les 30 s, 150 s sans relectures périodiques). Toutes les entités du poêle deviennent **indisponibles** dans HA tant qu'il ne répond pas, au lieu d'afficher de fausses valeurs. Restent disponibles : « Poêle répond », Wi-Fi, version du module, temps de fonctionnement, statistiques du bus, température ambiante envoyée et ses réglages.

## Bruit radio et émission (alpha v0.05)

Un récepteur radio sans porteuse sort du bruit en continu. Jusqu'à la v0.04, chaque octet reçu (bruit compris) relançait le délai de silence de 80 ms exigé avant d'émettre : en liaison directe, le module n'émettait donc jamais. Seule une trame valide compte désormais comme activité du bus ; le bruit reste compté (« octets hors trame »).

Réglages validés pour le module AUR.EL RTX-868-869-FSK branché directement : niveaux **non** inversés, RX = GPIO 16 (broche 10 du module), TX = GPIO 17 (broche 9), direction = GPIO 4 (broche 12), ENABLE (broche 11) et VDD (broche 5) au 3V3, canal (broche 6) comme sur la carte d'origine.

## Diagnostic de la liaison (alpha v0.06)

Configuration → Matériel → « Tester toutes les combinaisons » : le module essaie les 8 combinaisons (niveaux inversés × RX/TX permutés × niveau de direction), envoie une lecture sur chacune et enregistre la première où le poêle répond. Le tableau affiche, par essai, les octets reçus, les trames du poêle, l'écho de la trame émise et les autres trames.

## Analyse du signal radio (alpha v0.07)

Configuration → Matériel → « Analyser le signal reçu » : pendant 8 s, mesure des largeurs d'impulsion sur la broche RX, indépendamment de la polarité. Part d'impulsions calées sur 4800 bauds : environ 20-30 % pour du bruit, plus de 80 % pour un vrai signal (appuyer sur la télécommande pendant l'analyse). Indique si le module reçoit réellement quelque chose.

## Correctif de l'émission directe (alpha v0.09)

Sur la radio, chaque trame est précédée de `0xBC` (télécommande) et de sa longueur (ex. `BC 07 21 CC 10 07 01 94 A6`   ; le poêle répond par `CB` + longueur + trame, cf. forum Arduino « Ravelli Gateway », message 1). En liaison directe, ces deux octets manquaient : le poêle ne pouvait pas répondre. Corrigé dans `liaison_poele.h`.

## Analyse par fenêtres de 50 ms (alpha v0.10)
Une trame de la télécommande dure quelques dizaines de millisecondes : mesurée sur 2 secondes entières (v0.07 à v0.09), elle se noyait dans le bruit et restait invisible. L'analyse découpe maintenant en fenêtres de 50 ms ; chaque tranche de 2 s affiche sa meilleure fenêtre (au moins 20 fronts). Lecture : bruit seul ≈ 30 % (parfois jusqu'à 45 %), vrai signal radio > 80 %. Pas de changement de l'écran ni de la configuration.

## Réglages simplifiés, 2e octet et test de liaison (alpha v0.11)
Le 2e octet **0xCC** (requête `21 CC 10 07 01`) fait répondre le poêle d'après le forum « Ravelli Gateway », alors que le firmware émettait 0x51. Le défaut passe à 0xCC, la page de debug propose 0xCC, et le test de liaison utilise cette requête ; s'il trouve un réglage qui marche, il enregistre aussi 0xCC.

Réglages supprimés en v0.10 : le choix du mode de liaison, la case « niveaux inversés » et le niveau de la broche de direction n'existent plus (valeurs fixes : liaison directe, niveaux inversés, direction HAUT pendant l'émission). Restent les trois numéros de broches (défauts : RX 17, TX 16, direction 4). Le bouton de test envoie une seule requête avec ces réglages fixes au lieu d'essayer 8 combinaisons.

Le test de liaison essaie maintenant les trois 2e octets connus (0xCC, 0x51, 0x00) avec la requête `21 CC 10 07 01`, et enregistre celui qui fait répondre le poêle. L'assembleur de trames accepte aussi 0xCC.

## Émission d'un seul bloc, 0x51 par défaut (alpha v0.12)
Un journal de capture montre le poêle qui répond « 11 51 … » à « 21 51 … » dans 95 % des cas : le 2e octet qui marche est **0x51** (le défaut repasse à 0x51 ; 0xCC reste possible dans la page de debug). Les trames reçues de ce journal, rejouées dans l'assembleur, sont toutes retrouvées : la réception n'est pas en cause.
Côté émission, le port série de l'ESP32 rend la main avant la fin de l'envoi ; « UU », 0xBC, la longueur et la trame sont maintenant posés **en un seul bloc**, donc sans trou, même si le Wi-Fi interrompt la tâche (v0.11 : trois écritures séparées). Variante « silence de 3,3 ms après UU » disponible, réglage `txm` (0 = flux continu).
Le bouton « Tester la liaison » essaie 0x51, 0xCC, 0x00 avec les deux façons d'émettre, avec la requête « état long » (21 xx 10 07 04), s'arrête à la première qui fait répondre le poêle et l'enregistre (2e octet + façon d'émettre).

## Réglages par défaut qui marchent (alpha v0.13)
Test sur le poêle (v0.12) : il ne répond qu'avec le 2e octet 0x51 ET le silence de 3,3 ms après « UU » (le flux continu ne marche jamais). Ces valeurs deviennent les défauts (`txm` = 1, `a2` = 0x51), comme les broches RX 17, TX 16, direction 4. Les relectures périodiques sont activées par défaut.

## Bouton Rafraîchir, émission plus prudente (alpha v0.14)
Le bouton « Rafraîchir (relire l'état du poêle) » sort de la catégorie Diagnostic : il apparaît dans les commandes de l'appareil Home Assistant (une fenêtre thermostat ne peut pas contenir de bouton). Il relit tout : foyer, fumées, état, paramètres. Défauts de fiabilité mesurés sur le poêle : silence avant émission 300 ms et 5 reprises (99 % de requêtes abouties contre 84 % avec 80 ms et 2 reprises).

## Deux boutons de rafraîchissement, statistiques et trames inconnues (alpha v0.15)
- **Rafraîchir statut, consigne et puissance** : relit seulement l'état long, le foyer, les fumées, la puissance (0x52) et la consigne (0x53), soit 5 requêtes. **Rafraîchir tout** : relit aussi TRF, paramètres, chronos, compteurs, alarmes (une minute). Une demande de confirmation sur un bouton n'existe pas côté MQTT : elle se règle dans la carte du tableau de bord (`tap_action: confirmation`).
- Correction : en mode sans relectures, « tout relire » n'avançait pas l'état long (lu au plus une fois par minute) ; les relectures forcées sont maintenant dues immédiatement.
- Capteurs MQTT ajoutés (catégorie Diagnostic) : requêtes émises, réponses reçues, reprises, requêtes abandonnées (erreurs), taux de réussite, trames spontanées du poêle, trames de la télécommande vues. Les valeurs sont retenues par MQTT et l'historique est tenu par Home Assistant.
- Trames inconnues : chaque trame différente non reconnue est gardée une fois (32 maximum, la plus ancienne cède sa place) avec origine (1er octet : 0x11 = poêle, 0x21 = télécommande), nombre de vues, nombre de vues spontanées (sans demande du module), dates de première et dernière vue (heure NTP). Sauvegardées dans la mémoire du module (au plus une fois par minute) : elles survivent aux redémarrages. Capteur « Trames inconnues mémorisées » (valeur = nombre, attribut `trames` = les 10 dernières) et liste complète sur `http://ravelli-dual9.local/api/unknown`.

## Horodatage, bruit, mesure de fiabilité (alpha v0.16)
- Journal : une ligne « sans réponse » affiche l'heure de l'échéance (fin de l'attente) et, dans la colonne ms, la durée attendue ; avant, elle reprenait l'heure de la requête. Les réponses du poêle arrivent en 112 à 155 ms (mesuré sur 21 réponses) : l'attente de 500 ms est large. Les « sans réponse » sont des pertes réelles, pas une attente trop courte.
- Trames « bizarres » (ex. `21 60 0D F5 4A …`, 34 octets) : ce sont des suites de bruit radio dont le CRC tombe à zéro par hasard et que le réglage « accepter tout 2e octet » laissait passer. La longueur maximale d'une trame est limitée à 32 octets (la plus longue réelle : 25) et le mode « tout 2e octet » ne s'applique plus qu'en espion. Elles ne polluent donc plus le registre des trames inconnues.
- Test de liaison : mesure maintenant 12 requêtes pour chacun des 3 modes d'émission (bloc unique, silence de 3,3 ms, « UU » posé dans la file puis trame après 3,3 ms = mode 2) et enregistre le meilleur. Durée environ 30 s.

## Plus d'« indisponible » intempestif (alpha v0.17)
Les entités du poêle (et le thermostat) ne dépendaient plus de « le poêle répond » : quand une relecture tardait, tout passait « indisponible » puis revenait à la même valeur, ce qui créait de faux changements dans l'historique de Home Assistant. Elles gardent maintenant leur dernière valeur ; l'état du poêle reste lisible dans « Poêle répond ». Seule la disparition du module lui-même (topic `status`, testament MQTT) les rend indisponibles.

## Beta v0.50 : plus de demande des fumées
Le poêle ne répond jamais à « 21 xx 10 1E 02 » (température des fumées) : 0 réponse sur 456 envois dans le journal, et 0 sur le module. Le module ne la demande donc plus (retirée des relectures périodiques et du bouton « Rafraîchir statut »). L'entité « Température fumées » reste, vide : si la télécommande envoie un jour cette demande et que le poêle répond, la réponse est décodée au passage (le module écoute en permanence) et, si le décodage est faux, la trame se retrouve dans les trames inconnues pour examen. Aucun essai à l'aveugle sur le poêle.

## Beta v0.51 : libellés d'alarme et profils de poêle
- Libellés d'alarme ajoutés (octet [8] de `10 07 04`) : 5 échec allumage, 9 débitmètre (hydro), 10 eau chaude (hydro), 12 anomalie tours extracteurs, 14 phase tarière, 15 triac tarière, 16 pression (hydro), 17 aucun flux. Les anciens sont gardés ; un code inconnu s'affiche en brut (« inconnu 0x1F »). Hypothèse non prouvée : l'historique `03 NN` (octet [4]) utilise la même numérotation.
- `firmware/ravelli-dual9/profils_poele.h` : source unique de ce qui est permis d'**envoyer** selon le modèle (OUI / A_VOIR / NON ; seul OUI est envoyé). Ce qui est reçu est toujours décodé et affiché, quel que soit le profil. Ajouter un modèle = ajouter une entrée dans `PROFILS`.
- « Dual 9 » (défaut) : comportement identique à avant (pas de requête des fumées). « Complet » : envoie aussi les relectures fumées (`10 1E 02`), synthèse 1 (`13`), synthèse 2 (`10 17 01`) et suite alarme (`10 0A 01`).
- Choix dans la page de debug → Réglages → « Profil du poêle », enregistré dans la mémoire du module (clé `prof`).
- Tests : 130 contrôles.

## Beta v0.52 : reprises du VB.NET
État 0x17 nommé « alarme 5 » (capture `11 51 10 07 04 17 00 00 03 38 BF`, CRC valide) et code d'affichage d'alarme 0x00 nommé « aucune alarme » (le seul observé sur la passerelle). Rien d'autre n'est repris du VB : tout le reste y est déjà décodé dans le firmware, et ses trames `10 0B 01`, `10 0A 02`, `10 07 01`, `10 0A 01` et sa date sont boguées. Ouvert : durée restante de la vis (`10 0A 02`, [5] seul ou [5][6]) et compteurs (100 × haut + bas ou unité + 100 × centaine) : les échantillons de la passerelle ne permettent pas de trancher.

## Beta v0.53 : bascule sans renvoi, redémarrage après AL-06, en-tête radio
- Capteur « Alarme » : vrai aussi pour l'alarme 0x0C (AL-06) ; quand 0x0C apparaît, le journal note les octets [5] et [8] de l'état long. Considéré comme acquis, plus d'observation prévue.
- Bascule marche/arrêt : plus de filtre de 15 s, jamais renvoyée sans réponse. Après l'envoi, l'état est relu ; un nouvel appui est refusé tant que l'état n'a pas changé, au plus 5 s (6 essais × (500 ms + 300 ms) = durée maximale d'une relecture), même sans réponse du poêle. Les boutons « forcée » passent outre.
- « Marche » alors que l'état est 0x1A : 1re bascule, relecture de l'état, 2e bascule si l'état devient 0x00 (dans les 5 s ; sinon abandon noté au journal).
- Radio : l'en-tête `CB LL` / `BC LL` n'est plus compté dans « octets hors trame » quand LL = taille de la trame reçue ; sinon il reste compté et un événement « en-tête radio incohérent » est noté au journal. Reste de la réception inchangé.
- Tests : 140 contrôles.

## Beta v0.54 : trames inconnues sans bruit
- Une trame inconnue n'est gardée que si son CRC est bon **et** si elle est précédée d'un en-tête radio `CB LL` / `BC LL` dont LL = sa taille. Sinon c'est du bruit dont le CRC tombe à zéro par hasard (2 des 3 trames mémorisées sur le module en v0.50 étaient dans ce cas). Le module radio émet cet en-tête, mais il n'a pas encore été observé sur le module direct : si aucune trame inconnue n'apparaît du tout, c'est le premier point à regarder (le journal note « en-tête radio incohérent » quand LL est faux).
- Le registre sauvegardé change de clé NVS (`unk2`) : la liste actuelle, polluée, est donc abandonnée au premier démarrage.
- Libellé « aucune alarme » (code d'affichage 0x00) retiré : poêle en marche sans alarme, l'affichage vaut 0x06, 0x00 reste « inconnu ».
- Tests : 141 contrôles.

## Beta v0.55 : un paramètre ne devient plus « indisponible »
Au redémarrage du module (testament MQTT `status`), toutes les entités passaient « indisponible » puis revenaient à la même valeur, ce qui créait de faux changements dans l'historique de Home Assistant. Maintenant :
- **Mesures vivantes** (en marche, alarme, marche, état, code d'état, état alarme, températures fumées/carte/foyer/télécommande, vitesse ventilateur, durée restante de la vis) et **boutons** : indisponibles quand le module disparaît.
- **Entités du module** (Wi-Fi, version, statistiques, réglages locaux) : inchangé.
- **Tout le reste** (consigne, puissance, ventilation, confort, chronos, TRF/paramètres, compteurs, heures, versions, historique des alarmes, heure du poêle) : plus de disponibilité, la dernière valeur retenue reste affichée.
La liste est dans `application.h` (`entiteVivante`). Le thermostat (climate) garde la disponibilité du module. Tests : 141 contrôles + vérification de la disponibilité par entité.

## Beta v0.56 : l'horloge du poêle n'est plus relue toutes les 5 minutes
Le poêle bippait à chaque lecture périodique de son horloge (`0F`, 19:19:42 et 19:39:42 constatés). Hypothèse forte, à confirmer.
- **Horloge** : lue une seule fois au démarrage, puis seulement sur « Tout relire » ou « Mettre le poêle à l'heure » (qui relit après écriture). La synchro NTP compare une seule fois, juste après la lecture du démarrage.
- **Capteur « Bus : derniers envois par type de trame »** (`last_sent`) : attribut `envois` = pour chaque type (commande + 2 octets au plus) l'heure locale, l'ancienneté en secondes et le nombre d'envois. À consulter juste après un bip.
Tests : 144 contrôles (horloge lue 1 fois, puis 2 après « Tout relire », envois datés).

## Beta v0.57 : compteurs corrigés (mot de 16 bits)
Les trois compteurs de la trame `06` sont des mots de 16 bits (octet bas puis octet haut), pas « unité + 100 × centaine ». Confirmé par l'afficheur de la télécommande : heures partielles 1443, total 18999, allumages 6668 (le module affichait 663, 7455, 2612 avec l'ancien calcul). Ventilateur et température du foyer ne sont pas touchés. Tests : 144 contrôles avec ces valeurs.

## Constats sur le Dual 9 (non canalisé) : pour qui part d'un autre modèle, notamment canalisable
Ce qui est établi sur un Dual 9 non canalisé, et ce qui reste ouvert. À refaire tel quel sur un poêle canalisable.
- **Compteurs (trame `06`)** : mots de 16 bits, octet bas puis octet haut. Vérifié sur l'afficheur de la télécommande : partiel 1443 h (`A3 05`), total 18999 h (`37 4A`), allumages 6668 (`0C 1A`). Le calcul « unité + 100 × centaine » est faux pour ces trois valeurs.
- **Ventilation, paramètre 0x58** (0 à 6, 6 = auto) : sans effet sur le Dual 9 non canalisé, constaté à l'arrêt (éco) puis en régulation (la vitesse du ventilateur ne bouge pas). Hypothèse retenue : il ne concerne que les poêles canalisables. À tester sur un canalisable : changer le réglage et regarder la vitesse réelle du ventilateur (autre valeur, ex. 580 tr/min).
- **Température des fumées** : les trames brutes `21 51 10 1E 01 D2 54`, `21 51 10 1D 02 B7 64`, `21 51 10 1F 02 D1 06` n'ont reçu aucune réponse (6 essais chacune, poêle en éco) : le poêle ne les reconnaît pas (un poêle répond à toute trame reconnue). La lecture `10 1E 02` reste non vérifiée sur le Dual 9 (profil « Dual 9 » : non envoyée). `10 1C 02` est reconnue (réponse `00 00`).
- **Horloge du poêle (lecture `0F`)** : relue toutes les 5 min, elle coïncidait avec des bips du poêle (19:19:42 et 19:39:42). Confirmé à l'arrêt : plus aucun bip depuis la suppression de la lecture périodique (v0.56), à reprendre si les bips reviennent.
- **Réponse `10 0A 02`** : `02 00` ; octet [5] seul (2 s) plus plausible que le mot [5][6] (512 s), non tranché.
- **Code d'affichage 0x06** : vu en marche normale, libellé « inconnu » conservé ; considéré comme acquis, plus d'observation prévue.

## Beta v0.58 : capteur « derniers envois » à 100 types
La limite passe de 48 à 100 types de trames : à 48, le capteur était plein en 15 min (lectures de paramètres `01 00 xx` et historique `03 xx`) et ignorait les nouveaux types. Aucun autre changement.

## Beta v0.59 : trames inconnues en RAM, page dédiée, export, compteur d'en-têtes rejetés
- **Mémoire** : les trames inconnues (CRC correct + en-tête radio `CB`/`BC` + longueur cohérente) ne sont plus écrites en flash ; elles sont gardées en RAM et vidées au redémarrage. Les anciennes sauvegardes (`unk`, `unk2`) sont effacées au démarrage. Le reste est jeté et seulement compté.
- **Contenu** : doublons regroupés avec compteur de vues (dont spontanées), première et dernière heure et origine (poêle ou télécommande).
- **Page web** : onglet « Inconnues », trié par octet de commande puis par fréquence décroissante, bouton « Export CSV » (`/api/unknown.csv`, `/api/unknown?tri=cmd` en JSON). Clic sur une ligne : copie la trame dans « Commander ».
- **Capteurs HA** : « Trames inconnues mémorisées » (nombre de types, existant) et nouveau « Bus : trames inconnues rejetées (en-tête radio) » : trames inconnues au CRC correct jetées faute d'en-tête valide, pour savoir si l'on en rate.
Tests : 145 contrôles (tri, CSV, compteur de rejets).

## Beta v0.60 : horloge du poêle, moins de bips
La lecture comme l'écriture de l'horloge font bipper le poêle. L'heure n'est donc plus relue qu'à trois occasions :
- **Démarrage du module** : une lecture ; corrigée seulement si l'écart est de 5 minutes ou plus.
- **Changement d'heure (été/hiver)** : détecté par le module, 30 minutes plus tard (même la nuit) : lecture, corrigée si l'écart dépasse 1 minute.
- **Une fois par jour à 10 h** : lecture, corrigée si l'écart dépasse 1 minute (pas de vérification si le module a démarré après 10 h ce jour-là).
Le bouton « Mettre le poêle à l'heure » reste disponible. La lecture périodique toutes les 5 minutes avait disparu en v0.56. Si le module était éteint pendant le changement d'heure, la vérification de 10 h rattrape. Le module se met à l'heure par NTP (`pool.ntp.org`, `time.google.com`, fuseau France).
Tests : 146 contrôles (nouvelle relecture seule de l'horloge).

## Beta v0.61 : mode d'émission radio visible et réglable
Le mode d'émission (0 : « UU » + trame d'un bloc ; 1 : « UU », pause de 3,3 ms, trame, défaut ; 2 : « UU » posé dans la file, trame après 3,3 ms) n'était visible nulle part et « Tester la liaison » le changeait sans trace. Maintenant :
- **Réglages (page du module)** : sélecteur « Mode d'émission radio », enregistré dans la mémoire du module (clé `txm`, inchangée).
- **Capteur HA « Mode d'émission radio »** (diagnostic) : valeur 0, 1 ou 2 ; son historique HA garde les changements. Attribut `dernier_test` : résultat complet du dernier « Tester la liaison » (essais, réponses), vide tant qu'il n'a pas été lancé.
- **Journal** : événement quand le mode est choisi à la main, ou quand « Tester la liaison » enregistre un mode et un 2e octet (« mode avant : X »), ou quand il ne trouve aucune réponse.
Tests : 146 contrôles + présence de `txm` dans les réglages.

## Beta v0.62 / v0.63 : fumées et ventilation masquées dans Home Assistant, selon le profil
Le Dual 9 n'est pas canalisable : la température des fumées reste « inconnue » et la ventilation (0x58) n'a aucun effet. Avec le profil « Dual 9 » (défaut), ne sont donc plus créés dans HA : le capteur « Température fumées », le réglage « Ventilation (6 = auto) », les 4 réglages « ventilation » des chronos et les modes de ventilation du thermostat. Avec le profil « Complet », ils sont créés.
Source unique : colonne « entités fumées/ventilation HA » de `profils_poele.h` (fonction `F_ENTITES_FUMEES_VENTIL`), utilisée par `entiteMasquee` et `chargeClimat` dans `application.h`. À la connexion MQTT, les anciennes découvertes retenues des entités masquées sont effacées (elles disparaissent de HA d'elles-mêmes). Le profil se lit au démarrage : un changement de profil demande un redémarrage du module. Le module continue de décoder ces valeurs (page du module, journal) ; « Vitesse ventilateur » reste.
Tests : 146 contrôles, 83 entités en profil « Dual 9 » (89 en « Complet »).

## Beta v0.64 : plus de Nano
Le Nano n'est plus câblé : tout ce qui le concernait est retiré. Code : réglage `boViaNano` et son chemin d'émission, champ `nano` de l'état JSON et de la configuration, ligne « via le Nano » de la page de debug, commentaires. Fichiers : dossier `outils/` (scripts Python du Nano USB). Libellés des pages sans référence à la passerelle USB. Tests : 146 contrôles, 83 entités.

## Beta v0.65 : table des alarmes (libellé, cause, solution)
- **Source unique** : `firmware/ravelli-dual9/alarmes_poele.h` (notice Ravelli Dual 9, rév. 04/03/2021). Codes 1 à 8, 12, 14, 15, 19, 25 avec libellé, cause et solution ; avertissements « Demande d'entretien » et « Nettoyage automatique actif » (pas des alarmes, sans code). Le libellé « alarme 5 (capture du VB.NET) » est retiré.
- **Code absent de la table** : « Alarme code N (inconnue) », cause et solution vides (avant : « inconnu 0x1F »).
- **Codes hors notice, gardés tels quels** (déjà connus du firmware, absents de la notice du Dual 9, sans cause ni solution) : 9 « débitmètre (hydro) », 10 « eau chaude (hydro) », 16 « pression (hydro) », 17 « aucun flux ». Dans la table publiée ils portent `"notice":false`.
- **Octet [8] de `10 07 04`** : les valeurs 0 à 4 et 6 à 8 gardent leurs noms d'état (arrêt, pause, marche, défaut, télécommande, entrée éco, nettoyage, trappe pellets ouverte). La notice numérote aussi 1 à 4 et 6 à 8 comme des alarmes, mais rien ne prouve que cet octet porte le code de la notice : l'état « marche » (2) ne doit pas s'afficher « Sonde K en défaut ». Les autres valeurs (5, 12, 14, 15, 19, 25…) prennent le libellé de la table.
- **Home Assistant** :
  - « État alarme » : état = libellé ; attributs `code`, `libelle`, `cause`, `solution`.
  - « Dernière alarme » : état = « libellé (code N) – date » ; attributs `code`, `libelle`, `cause`, `solution` de la plus récente, et `historique` (10 dernières avec libellé). Hypothèse non prouvée : l'historique utilise la numérotation de la notice.
  - **Nouveau capteur « Table des alarmes »** (diagnostic) : état = nombre de codes (17), attributs `alarmes` (`code`, `libelle`, `cause`, `solution`, `notice`), `avertissements` (`libelle`, `cause`) et `source`. Pour la page « Alarmes du poêle » de HA. Message retenu sur `ravelli/dual9/alarm_table/attr` (3 Ko) : tampon MQTT passé de 3 à 6 Ko.
- Pour changer un libellé, une cause ou une solution : modifier la seule table de `alarmes_poele.h`.
Tests : 146 contrôles (protocole) et application OK : 84 entités en profil « Dual 9 », table de 3 064 octets, JSON équilibré, 17 codes, aucune mention « VB ».

## Beta v0.66 : table des alarmes publiée pour Home Assistant
- **Message retenu** `ravelli/dual9/alarmes_table`, publié au démarrage et à chaque reconnexion MQTT : tableau JSON des 13 codes de la notice (1 à 8, 12, 14, 15, 19, 25), même texte que `alarmes_poele.h` : `[{"code":1,"libelle":"...","cause":"...","solution":"..."}, ...]`. Environ 2,3 Ko ; le tampon MQTT (6 Ko) suffit. Les codes hors notice (9, 10, 16, 17) n'y figurent pas.
- **Capteur « Table des alarmes »** (`sensor.poele_ravelli_dual_9_table_des_alarmes`, diagnostic) : état = nombre d'alarmes connues (13) ; attribut `alarmes` = le tableau. Home Assistant n'accepte comme attributs qu'un objet JSON : la découverte utilise donc `json_attributes_template` (`{{ {'alarmes': value_json} | tojson }}`) sur le topic `alarmes_table`. Vérifié dans Home Assistant avec un capteur de test (supprimé ensuite) : l'attribut contient bien les 13 entrées.
- Remplace le capteur de la v0.65 (qui portait la table dans un objet avec les 4 codes hors notice et les avertissements, sur le sujet `alarm_table/attr`) : l'ancien sujet retenu est effacé à la connexion.
- Inchangés : « Dernière alarme » (état et attribut `historique`) et « État alarme ».
Tests : 146 contrôles, application OK, 84 entités ; nouveaux contrôles : tableau JSON équilibré, 13 codes dans l'ordre, découverte (topic, gabarit, diagnostic), publication retenue à chaque reconnexion simulée.

# Sécurité

Le module pilote un appareil de chauffage. Lis cette page avant de le brancher sur ton réseau.

## Principe

Le module est fait pour un **réseau local de confiance**. Il ne doit **jamais** être exposé sur Internet : pas de redirection de port, pas de VPN ouvert à tous, pas d'accès direct depuis l'extérieur. Pour y accéder de l'extérieur, passe par Home Assistant (avec son propre accès sécurisé).

## Points faibles connus de la version actuelle (beta v0.66)

| Point | Effet | Que faire |
|---|---|---|
| **Page web sans mot de passe par défaut** | sur le réseau local, n'importe qui peut lire l'état, envoyer des commandes au poêle et changer les réglages | définir un identifiant et un mot de passe dans `/config` → Appareil |
| **Mise à jour par l'IDE Arduino (ArduinoOTA) sans mot de passe** | sur le réseau local, n'importe qui peut remplacer le programme du module, même si la page web est protégée | ne jamais exposer le réseau local ; voir la piste de correction plus bas |
| **Authentification web en HTTP simple** | l'identifiant et le mot de passe circulent en clair sur le réseau local | utiliser un mot de passe propre à ce module (jamais réutilisé ailleurs) |
| **MQTT sans chiffrement** | les messages (dont les commandes) circulent en clair | créer un compte MQTT dédié, aux droits limités à `ravelli/dual9/#` |
| **Point d'accès de secours ouvert** | pendant qu'il est actif (Wi-Fi perdu plus de 2 min, ou bouton BOOT maintenu 5 s), toute personne à portée radio peut ouvrir la page de configuration, sauf si un mot de passe web est défini | définir le mot de passe web ; le point d'accès s'éteint seul 3 min après le retour du réseau |
| **Identifiants Wi-Fi et MQTT en clair dans la mémoire du module** | quelqu'un qui a le module en main peut les relire | module dans une pièce non accessible au public ; mot de passe Wi-Fi propre au réseau des objets connectés |

## Recommandations

- Mets le module sur un **réseau séparé** (Wi-Fi invité ou VLAN « objets connectés ») si ton routeur le permet.
- Réserve-lui une adresse IP par son adresse MAC dans ton routeur plutôt qu'une IP fixe codée dans le firmware.
- Crée un **compte MQTT dédié** au module.
- Ne publie jamais ton `identifiants.h` (il est dans `.gitignore`) ni une capture de la page de configuration montrant tes réglages.
- Si tu partages un journal ou un export CSV pour demander de l'aide, relis-le avant : il contient des trames radio et des heures, mais pas tes mots de passe.

## Piste de correction (à faire)

Protéger ArduinoOTA (mot de passe, ou désactivation quand un mot de passe web est défini) et activer par défaut la protection de la page web dès le premier démarrage. Ces changements ne sont pas encore faits.

## Signaler une faille

Ouvre un ticket **sans détails exploitables** (ou utilise « Security → Report a vulnerability » du dépôt si c'est activé), en décrivant le problème en termes généraux.

## Ce que ce dépôt ne contient pas

Aucun mot de passe, identifiant, nom de réseau Wi-Fi, adresse IP ou adresse MAC réels : les valeurs des exemples et des tests sont génériques.

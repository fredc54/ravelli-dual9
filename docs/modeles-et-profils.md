# Dual 9, autres modèles et profils

## Ce qui est validé

Le firmware tourne sur **un Ravelli Dual 9 non canalisable** : lecture, commandes, programmation, alarmes. Rien n'est validé sur un autre modèle. Le protocole est celui de la télécommande « Touch » ; d'autres poêles Ravelli pourraient parler de même, mais ce n'est pas vérifié.

## Qu'est-ce qu'un profil ?

Un **profil** décrit ce qu'un modèle de poêle accepte. Il vit dans un seul fichier, `firmware/ravelli-dual9/profils_poele.h` (le « .h des profils »). On le choisit dans la page `/config` → « Profil du poêle » ; le choix est enregistré dans la mémoire du module et lu au démarrage (un changement demande un redémarrage).

Règle de base : **ce qui est reçu est toujours décodé et affiché, quel que soit le profil. Un profil ne filtre que ce que le module envoie** et les entités créées dans Home Assistant.

Pour chaque fonction, un profil donne une validité :

| Validité | Sens |
|---|---|
| `OUI` | envoyé |
| `A_VOIR` | pas encore éprouvé sur ce modèle : non envoyé |
| `NON` | sans effet sur ce modèle : non envoyé |

Fonctions concernées :

| Fonction | Ce que c'est | Dual 9 | Complet |
|---|---|---|---|
| Lecture des fumées (`10 1E 02`) | température des fumées | NON | OUI |
| Synthèse 1 (`13`) | écran de synthèse 1 | A_VOIR | OUI |
| Synthèse 2 (`10 17 01`) | écran de synthèse 2 | A_VOIR | OUI |
| Suite alarme (`10 0A 01`) | suite de l'affichage alarme | A_VOIR | OUI |
| Entités fumées et ventilation (HA) | capteur fumées, réglages et modes de ventilation | NON (masquées) | OUI |

- **« Dual 9 »** (défaut) : comportement d'origine, celui qui est éprouvé.
- **« Complet »** : tout débloqué, y compris ce qui n'est pas vérifié sur le Dual 9. Pratique pour explorer un autre modèle.

## Ce qui est propre au Dual 9 (non canalisable)

- **Température des fumées** : le poêle ne répond jamais (0 réponse sur 456 envois). L'entité est donc masquée.
- **Ventilation (paramètre `58`)** : changer la valeur ne modifie pas la vitesse du ventilateur. Hypothèse : ne concerne que les poêles canalisables. La puissance de chauffe règle la ventilation frontale.
- **Compteurs** : mots de 16 bits (octet bas puis haut), vérifiés sur l'afficheur de la télécommande.
- **Horloge** : la lire ou l'écrire fait bipper le poêle ; elle est donc rarement relue (voir [protocole.md](protocole.md)).
- **Température ambiante** : le poêle n'a pas de sonde, elle est dans la télécommande. Le module peut l'envoyer lui-même si on active les relectures périodiques et qu'on lui fournit une valeur.
- **Alarmes** : libellés, causes et solutions de la notice du Dual 9. Les codes hydro (9, 10, 16) n'existent pas sur ce modèle.

## Adapter un autre modèle

1. Câbler le module comme pour le Dual 9 ([cablage.md](cablage.md)) et le laisser en **écoute seule** : la télécommande reste en service.
2. Choisir le profil **« Complet »** et regarder le journal de la page de debug : quelles trames passent, lesquelles sont reconnues.
3. Ouvrir l'onglet **« Inconnues »** : chaque trame inconnue valide y est listée, avec son origine (poêle ou télécommande) et sa fréquence. Les exporter en CSV et comparer avec l'afficheur de la télécommande pour deviner le sens des octets.
4. **Ne jamais envoyer de trames au hasard** à un poêle : observer d'abord, n'émettre que des trames déjà vues passer.
5. Pour une fonction qui ne répond pas sur ce modèle : ajouter une ligne dans `PROFILS` (même ordre de colonnes que `EFonction`) avec `V_NON` ou `V_A_VOIR`, puis la choisir dans `/config`.
6. Remplacer la table des alarmes (`alarmes_poele.h`) par celle de la notice du modèle.
7. Lancer `./tests/lancer_tests.sh` pour vérifier que rien n'est cassé.

Si tu adaptes un modèle, une pull request ou un ticket avec tes constats (trames, réponses, comportements) est bienvenu.

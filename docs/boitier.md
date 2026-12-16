# Boîtier

Le boîtier imprimé en 3D est un **premier jet, à améliorer** : il est mal ajusté et il n'a servi qu'à éviter les courts-circuits entre l'ESP32 et le module radio. Les **connecteurs Dupont sont laissés en vrac** dans la boîte. Une conception plus propre (fils maintenus, passages dédiés, carte mieux calée) serait la bienvenue : une pull request est la bienvenue.

Fichiers dans [`boitier/`](../boitier/) :

| Fichier | Contenu |
|---|---|
| `Boitier_ESP32_Ravelli.scad` | source OpenSCAD, entièrement paramétrable |
| `Boitier_ESP32_Ravelli.stl` | boîtier et couvercle à plat, tels qu'imprimés (66 × 152 × 40 mm) |

Dans le `.scad`, `piece = "boitier"`, `"couvercle"` ou `"tout"` choisit la pièce à exporter.

## Ce qu'il fait

- Deux compartiments séparés par une cloison : l'ESP32 d'un côté, le module radio de l'autre, pour que les cartes ne se touchent jamais.
- Une encoche de 10 mm dans la cloison pour le passage des fils Dupont. Elle est ouverte vers le haut et fermée par le couvercle, pour ne pas devoir débrancher les fils au montage. Elle est étroite volontairement : aucune broche d'une carte ne doit pouvoir toucher l'autre.
- L'ESP32 est posé sur deux plots hauts (20 mm), broches vers le bas, avec les Dupont branchés dessous.
- Une ouverture micro USB sur un petit côté, arrondie en « stade » (deux demi-cercles reliés) pour s'imprimer sans supports.
- Le couvercle se visse dans deux bossages intérieurs, aux extrémités de la cloison (vis à tôle Ø3, trous pilotes de 2,6 mm) : pas d'oreilles extérieures.

## Dimensions retenues

| Carte | Dimensions | Hauteur avec les Dupont repliés |
|---|---|---|
| ESP32 | 56 × 29 mm | environ 25 mm |
| Module radio | 37 × 24 mm | environ 28 mm |

Hauteur intérieure du boîtier : 38 mm ; parois et cloison : 2 mm.

## Pistes d'amélioration

- Plus de jeu partout (cartes, fils, hauteur) : la première impression était trop juste.
- Ouverture micro USB à la hauteur exacte du connecteur : sur la première version elle était trop basse.
- Un cheminement propre pour les 7 fils (pas de Dupont en vrac), ou un petit circuit de liaison à la place.

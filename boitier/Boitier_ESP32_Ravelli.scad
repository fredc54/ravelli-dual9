// Boîtier classique compartimenté : ESP32 DevKit (VROOM) + module radio Ravelli (AUR.EL RTX-868-869-FSK)
// - Deux compartiments séparés par une cloison ; les fils dupont passent par une encoche de la cloison
//   (ouverte vers le haut, refermée par le couvercle : on ne débranche rien).
// - ESP32 : broches vers le bas, posé sur 2 plots hauts ; ouverture micro USB sur un petit côté.
// - Couvercle vissé par 2 vis à tôle Ø3 dans 2 bossages intérieurs (aux extrémités de la cloison) : aucune oreille extérieure.
// Unités : mm. Tout est paramétrable.

piece = "tout";        // "boitier", "couvercle" ou "tout" (vue à plat des deux pièces)

// ---------- Cartes (mesures larges : le jeu est ajouté en plus) ----------
esp_L = 56;            // ESP32 : longueur (USB compris)
esp_l = 29;            // ESP32 : largeur
mod_L = 37;            // module radio : longueur
mod_l = 24;            // module radio : largeur

// ---------- Boîtier ----------
paroi = 2;             // épaisseur des parois
cloison = 2;           // épaisseur de la cloison
jeu_L = 3;             // jeu en longueur (aux deux bouts de chaque carte)
jeu_ext = 2;           // jeu entre une carte et la paroi extérieure
jeu_cloison = 4;       // jeu entre une carte et la cloison (place pour les bossages de vis)
support_h = 20;        // ESP32 : hauteur sous la carte (broches + dupont pliés dessous : ~25 mm mesurés au total, avec marge)
support_radio_h = 2;   // module radio : posé presque à plat
hauteur_int = 38;      // hauteur intérieure : module radio + dupont pliés ≈ 28 mm mesurés, avec marge
fente_L = 10;          // largeur de l'encoche pour les fils dans la cloison (fine : aucune patte ne doit passer d'une carte à l'autre)
fente_bas = 4;         // hauteur de cloison conservée sous l'encoche
usb_L = 14;            // ouverture micro USB : largeur (fiche usuelle ≈ 10,8 mm de large, plus la marge)
usb_h = 10;            // ouverture micro USB : hauteur (fiche usuelle ≈ 6,4 mm de haut, plus la marge)
carte_ep = 1.6;        // épaisseur des cartes (circuit imprimé)

// ---------- Fixation du couvercle ----------
boss = 8;              // bossage carré de vis (aux deux extrémités de la cloison)
vis_pilote = 2.6;      // trou dans le bossage (vis à tôle Ø3)
vis_prof = 18;         // profondeur du trou dans le bossage
vis_passage = 3.4;     // trou dans le couvercle
couv_ep = 2.5;         // épaisseur du couvercle
levre = 1.2;           // épaisseur de la lèvre du couvercle
levre_h = 2.5;         // hauteur de la lèvre

// ---------- Cotes calculées ----------
Li = max(esp_L, mod_L) + 2*jeu_L;                  // longueur intérieure
lE = esp_l + jeu_ext + jeu_cloison;                // compartiment ESP32 (largeur)
lR = mod_l + jeu_ext + jeu_cloison;                // compartiment module radio (largeur)
Wi = lE + cloison + lR;                            // largeur intérieure
Lo = Li + 2*paroi;
Wo = Wi + 2*paroi;
Ho = paroi + hauteur_int;
yc = paroi + lE + cloison/2;                       // axe de la cloison
$fn = 40;

// Plots sous une carte (au centre de chaque extrémité : les broches occupent les grands bords) + un guide au bout
module supports(x0, y0, L, l, h, guide = true) {
    for (x = [x0 + 0.5, x0 + L - 4.5])
        translate([x, y0 + l/2 - 6, paroi]) cube([4, 12, h]);
    if (guide)
        translate([x0 + L + jeu_L - 1.5, y0 + l/2 - 5, paroi]) cube([1.5, 10, h + carte_ep + 2]);
}

module bossages() {
    for (x = [paroi, Lo - paroi - boss])
        translate([x, yc - boss/2, paroi])
            difference() {
                cube([boss, boss, hauteur_int]);
                translate([boss/2, boss/2, hauteur_int - vis_prof]) cylinder(d = vis_pilote, h = vis_prof + 0.1);
            }
}

// Ouverture micro USB en « stade » : extrémités totalement arrondies (rayon = usb_h/2),
// donc aucun angle droit en surplomb : imprimable sans support.
module ouverture_usb(y_centre, z_bas) {
    translate([-1, y_centre, z_bas + usb_h/2])
        hull()
            for (dy = [-(usb_L/2 - usb_h/2), usb_L/2 - usb_h/2])
                translate([0, dy, 0]) rotate([0, 90, 0]) cylinder(d = usb_h, h = paroi + 2);
}

module boitier() {
    esp_x0 = paroi + jeu_L;
    esp_y0 = paroi + jeu_ext;
    mod_x0 = paroi + (Li - mod_L)/2;
    mod_y0 = paroi + lE + cloison + jeu_cloison;
    difference() {
        union() {
            // coque
            difference() {
                cube([Lo, Wo, Ho]);
                translate([paroi, paroi, paroi]) cube([Li, Wi, hauteur_int + 1]);
            }
            // cloison (monte jusqu'au couvercle) avec encoche pour les fils
            translate([paroi, paroi + lE, paroi])
                difference() {
                    cube([Li, cloison, hauteur_int]);
                    translate([(Li - fente_L)/2, -1, fente_bas]) cube([fente_L, cloison + 2, hauteur_int]);
                }
            bossages();
            supports(esp_x0, esp_y0, esp_L, esp_l, support_h);
            supports(mod_x0, mod_y0, mod_L, mod_l, support_radio_h);
        }
        // ouverture micro USB (petit côté x = 0, centrée sur la carte ESP32, part sous le niveau du connecteur)
        ouverture_usb(esp_y0 + esp_l/2, paroi + support_h + carte_ep - 3);
    }
}

module couvercle() {
    difference() {
        union() {
            cube([Lo, Wo, couv_ep]);
            // lèvre d'emboîtement, interrompue au droit de la cloison et des bossages
            translate([paroi + 0.3, paroi + 0.3, couv_ep])
                difference() {
                    cube([Li - 0.6, Wi - 0.6, levre_h]);
                    translate([levre, levre, -0.1]) cube([Li - 0.6 - 2*levre, Wi - 0.6 - 2*levre, levre_h + 0.2]);
                    translate([-1, yc - paroi - 0.3 - boss/2 - 0.5, -0.1]) cube([Li + 2, boss + 1, levre_h + 0.2]);
                }
        }
        for (x = [paroi + boss/2, Lo - paroi - boss/2])
            translate([x, yc, -0.1]) cylinder(d = vis_passage, h = couv_ep + 0.2);
    }
}

if (piece == "boitier") boitier();
else if (piece == "couvercle") couvercle();
else {
    boitier();
    translate([0, Wo + 10, 0]) couvercle();
}

#!/usr/bin/env python3
"""Builds items.png, the icons of the gear, the chests and the potions.

  tools/build_items.py "SRC_DIR/Dungeon Crawl Stone Soup Full"

Same CC0 tile set as build_tiles.py. One row per kind (items.gd KINDS), one column
per rarity. Last row: potion, gold, chest. Cells are 34 px with an empty border.
"""
import os, sys
from PIL import Image

SRC = sys.argv[1]
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "items.png")
W, R, A = "item/weapon/", "item/weapon/ranged/", "item/weapon/artefact/"
S, T, G = "item/staff/", "item/armor/torso/", "item/ring/"
ROWS = [
    [W+"short_sword_1_new", W+"long_sword_1_new", W+"falchion_2_new", W+"claymore_2", A+"urand_flaming_death_new", A+"urand_plutonium", A+"spwpn_singing_sword"],
    [W+"hand_axe_1_new", W+"axe", W+"broad_axe_2", W+"war_axe_2", A+"urand_arga_new", A+"spwpn_wrath_of_trog_new", A+"urand_axe_of_woe"],
    [W+"spear_1", W+"spear_2_new", W+"spear_1_elven", W+"trident_2", W+"demon_trident", A+"urand_octopus_king_new", A+"urand_crystal_spear_new"],
    [W+"dagger_new", W+"knife", W+"elven_dagger", W+"dagger_7", A+"urand_spriggans_knife_new", A+"urand_arc_blade", A+"spwpn_vampires_tooth"],
    [W+"club_new", W+"mace_1_new", W+"hammer_2_new", W+"morningstar_3", A+"urand_skullcrusher_new", A+"spwpn_wucad_mu_new", A+"spwpn_mace_of_variability_new"],
    [R+"shortbow_1", R+"longbow", R+"longbow_2", R+"shortbow_3", A+"urand_piercer_new", A+"urand_storm_bow_new", A+"urand_krishna_new"],
    [R+"crossbow_1", R+"hand_crossbow_2", R+"arbalest_1", R+"arbalest_3", R+"crossbow_2", A+"urand_hellfire", A+"urand_sniper_new"],
    [S+"staff_2", S+"staff_0", S+"staff_8", S+"staff_5", A+"urand_firestarter", A+"spwpn_staff_of_olgreb_new", A+"spwpn_glaive_of_prune_new"],
    [T+"leather_armor_1", T+"ring_mail_1_new", T+"scale_mail_1_new", T+"plate_mail_2", T+"shadow_dragon_scale_mail", T+"ice_dragon_armor_new", T+"crystal_plate_mail"],
    [G+"copper", G+"silver", G+"jade", G+"ring_ruby", G+"ring_twisted", G+"artefact/urand_mage", G+"artefact/urand_octoring"],
    ["item/potion/ruby_new", "item/gold/gold_pile_5", "dungeon/chest_2_closed"],
]
def find(p):
    d, stem = os.path.split(os.path.join(SRC, p))
    stem = stem.removesuffix("_new")
    for q in (stem + "_new", stem):
        if os.path.exists(os.path.join(d, q + ".png")): return os.path.join(d, q + ".png")
    raise SystemExit("missing " + p)
sheet = Image.new("RGBA", (34 * 7, 34 * len(ROWS)))
for y, row in enumerate(ROWS):
    for x, p in enumerate(row):
        im = Image.open(find(p)).convert("RGBA").crop((0, 0, 32, 32))
        sheet.paste(im, (x * 34 + 1, y * 34 + 1))
sheet.save(OUT, optimize=True)
print(OUT, sheet.size, os.path.getsize(OUT))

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
H, B, N, C, K, U = "item/armor/headgear/", "item/armor/feet/", "item/amulet/", "item/armor/shields/", "item/armor/back/", "item/misc/runes/"
ROWS = [
    [W+"short_sword_1_new", W+"long_sword_1_new", W+"falchion_2_new", W+"claymore_2", A+"urand_flaming_death_new", A+"urand_plutonium", A+"spwpn_singing_sword"],
    [W+"hand_axe_1_new", W+"axe", W+"broad_axe_2", W+"war_axe_2", A+"urand_arga_new", A+"spwpn_wrath_of_trog_new", A+"urand_axe_of_woe"],
    [W+"spear_1", W+"spear_2_new", W+"spear_1_elven", W+"trident_2", W+"demon_trident", A+"urand_octopus_king_new", A+"urand_crystal_spear_new"],
    [W+"dagger_new", W+"knife", W+"elven_dagger", W+"dagger_7", A+"urand_spriggans_knife_new", A+"urand_arc_blade", A+"spwpn_vampires_tooth"],
    [W+"club_new", W+"mace_1_new", W+"hammer_2_new", W+"morningstar_3", A+"urand_skullcrusher_new", A+"spwpn_wucad_mu_new", A+"spwpn_mace_of_variability_new"],
    [R+"shortbow_1", R+"longbow", R+"longbow_2", R+"shortbow_3", A+"urand_piercer_new", A+"urand_storm_bow_new", A+"urand_krishna_new"],
    [R+"crossbow_1", R+"hand_crossbow_2", R+"arbalest_1", R+"arbalest_3", R+"crossbow_2", A+"urand_hellfire", A+"urand_sniper_new"],
    [S+"staff_2", S+"staff_0", S+"staff_8", S+"staff_5", A+"urand_firestarter", A+"spwpn_staff_of_olgreb_new", A+"spwpn_glaive_of_prune_new"],
    [T+"chain_mail_1", T+"ring_mail_1_new", T+"scale_mail_1_new", T+"plate_mail_2", T+"shadow_dragon_scale_mail", T+"ice_dragon_armor_new", T+"crystal_plate_mail"],
    [G+"copper", G+"silver", G+"jade", G+"ring_ruby", G+"ring_twisted", G+"artefact/urand_mage", G+"artefact/urand_octoring"],
    [T+"leather_armor_2", T+"studded_leather_armor", T+"elven_leather_armor", T+"troll_leather_armor", T+"swamp_dragon_armor", T+"green_dragon_scale_mail", T+"gold_dragon_armor"],
    [T+"robe_1", T+"robe_2", T+"robe_3", T+"robe_ego_1", T+"robe_ego_2", T+"robe_art_1", T+"robe_art_2"],
    [H+"helmet_1", H+"helmet_2", H+"helmet_3", H+"helmet_4", H+"helmet_ego_2", H+"helmet_ego_1", H+"helmet_art_1"],
    [H+"cap_1", H+"elven_leather_helm", H+"cap_2", H+"plumed_helmet", H+"green_mask", H+"helmet_ego_3", H+"helmet_art_2"],
    [H+"hat_1", H+"wizard_hat_1", H+"hat_2", H+"hat_3", H+"wizard_hat_2", H+"cornuthaum", H+"cap_jester"],
    [B+"low_boots", B+"boots_1_brown", B+"boots_2_jackboots", B+"boots_iron_2", B+"boots_4_green", B+"boots_3_stripe", B+"boots_iron_2~ffd040"],
    [N+"cylinder_gray", N+"bone_gray", N+"eye_cyan", N+"eye_green", N+"eye_magenta", N+"artefact/urand_brooch_of_shielding", N+"face_1_gold"],
    [N+"stone_1_cyan", N+"stone_1_green", N+"crystal_red", N+"celtic_blue", N+"penta_orange", N+"artefact/urand_vitality", N+"artefact/urand_four_winds"],
    [W+"greatsword_1", W+"two_handed_sword", W+"greatsword_3", W+"claymore_3", W+"triple_sword", A+"spwpn_sword_of_power", A+"urand_doom_knight"],
    [W+"scimitar_1", W+"sabre_1_silver", W+"katana_1", W+"katana_2", W+"demon_blade", A+"urand_katana", A+"urand_bloodbane"],
    ["item/wand/gem_wood", "item/wand/gem_copper", "item/wand/gem_silver", "item/wand/gem_gold", "item/wand/gem_ivory", "item/wand/gem_plastic", "item/wand/gem_glass~ffd040"],
    [W+"flail_1", W+"flail_2", W+"spiked_flail_1", W+"great_flail_1", W+"dire_flail_1", W+"holy_scourge", A+"urand_eos"],
    [R+"bow_1", R+"bow_2", R+"longbow_1", R+"longbow_3", A+"urand_krishna~ff9040", A+"urand_storm_bow~ff6080", A+"urand_piercer~ffe060"],
    [W+"club_2", W+"giant_club", W+"giant_club_2", W+"giant_spiked_club", W+"ankus", A+"urand_shillelagh", A+"spwpn_staff_of_dispater"],
    [W+"scythe_1", W+"scythe_2", W+"scythe_3", W+"bardiche_1", A+"spwpn_scythe_of_curses", A+"urand_finisher", A+"urand_guard"],
    ["item/rod/rod_0", "item/rod/rod_4", "item/rod/rod_2", "item/rod/rod_7", A+"spwpn_sceptre_of_asmodeus", A+"spwpn_sceptre_of_torment", A+"urand_brilliance"],
    [C+"buckler_1", C+"dwarven_buckler_1", C+"buckler_3", C+"shield_3_round", C+"shield_dd", C+"shield_2_kite", C+"lshield_louise"],
    [K+"cloak_1_leather", K+"cloak_2", K+"cloak_3", K+"cloak_4", K+"cloak_2~606078", K+"cloak_2~ff4050", "item/armor/artefact/urand_dragonskin"],
    ["item/book/cloth", "item/book/leather", "item/book/cyan", "item/book/purple", "item/book/book_of_the_dead", "item/book/glittering", "item/book/gold"],
    [C+"shield_1", C+"shield_2", C+"shield_donald", C+"shield_1_elven", C+"large_shield_2", C+"large_shield_3", C+"shield_of_reflection"],
    [R+"orcish_arrow", R+"elven_arrow", R+"silver_arrow", R+"silver_arrow~c070ff", R+"silver_arrow~ffa030", R+"silver_arrow~ff4070", R+"silver_arrow~ffe860"],
    ["item/misc/misc_stone", U+"generic", U+"rune_swamp", U+"rune_elven", U+"rune_tomb", U+"rune_cerebov", U+"rune_mnoleg"],
    ["item/food/bone", U+"rune_tartarus", "item/misc/misc_lantern", U+"rune_gloorx_vloq", U+"rune_abyss", "item/misc/misc_quad", "item/misc/misc_phantom_mirror"],
    ["item/misc/misc_phial_inert", "item/misc/misc_phial", "item/misc/misc_lamp_inert", "item/misc/misc_lamp", "item/misc/magic_lamp", "item/misc/misc_crystal", "item/misc/misc_orb"],
    ["item/potion/ruby_new", "item/gold/gold_pile_5", "dungeon/chest_2_closed"],
    # Essences of the six Void lords (voidrealm.gd LORDS), coloured like main.gd ESS_COL
    [U+"rune_demonic_1~c0c0d8", U+"rune_demonic_2~c060ff", U+"rune_demonic_3~ff8cc0", U+"rune_demonic_4~ffe670", U+"rune_demonic_5~f2f2ff", U+"rune_demonic_6~70ffe6"],
    # Arsenal (6.0.0), items.gd ROW 36 to 43
    [W+"battle_axe_1", W+"battle_axe_2", W+"battle_axe_4", W+"executioner_axe_2", W+"executioner_axe_5", W+"battle_axe_7", A+"urand_arga"],
    [W+"mace_large_1", W+"mace_large_2", W+"mace_large_3", W+"war_hammer", W+"giant_spiked_club_3", A+"spwpn_wucad_mu", A+"spwpn_mace_of_variability"],
    [W+"bardiche_2", W+"lucern_hammer", W+"glaive_1", W+"bardiche_4", W+"bardiche_5", W+"orcish_glaive", A+"urand_guard"],
    [W+"halberd_1", W+"halberd_2", W+"glaive_2", W+"halberd_4", W+"halberd_5", W+"trishula", A+"spwpn_glaive_of_prune"],
    [W+"mace_1", W+"mace_2", W+"mace_3", W+"mace_7", W+"morningstar_5", W+"eveningstar_6", A+"urand_brilliance"],
    ["item/armor/hands/glove_1", "item/armor/hands/glove_2", "item/armor/hands/glove_3", "item/armor/hands/gauntlet_1", "item/armor/hands/glove_4_gauntlets", "item/armor/hands/glove_5", "item/armor/hands/glove_4_gauntlets~ffd040"],
    [W+"short_sword_2", W+"orcish_short_sword", W+"elven_short_sword", W+"short_sword_5", W+"quickblade", W+"short_sword_7", W+"rapier_3"],
    [R+"steel_tomahawk", "item/weapon/knife", W+"dagger_3", W+"dagger_6", R+"silver_tomahawk", A+"urand_knife_of_accuracy", A+"urand_spriggans_knife"],
]
VOID_COL = 7 # column 8: the Ancient picture, swallowed by the Void (starlight teal and violet, glowing)
def void_of(im):
    out = Image.new("RGBA", im.size)
    px, o = im.load(), out.load()
    for y in range(32):
        for x in range(32):
            r, g, b, a = px[x, y]
            if a == 0: continue
            l = (r + g + b) / 765.0
            t = x / 31.0 # violet on the left, starlight teal on the right
            c = (int((150 * (1 - t) + 90 * t) * (0.25 + l)), int((70 * (1 - t) + 255 * t) * (0.25 + l)), int(255 * (0.35 + l)))
            o[x, y] = tuple(min(255, v) for v in c) + (a,)
    glow = Image.new("RGBA", im.size)
    gp = glow.load()
    for y in range(32):
        for x in range(32):
            if px[x, y][3] > 0: continue
            n = sum(1 for dx in (-2, -1, 0, 1, 2) for dy in (-2, -1, 0, 1, 2) if 0 <= x + dx < 32 and 0 <= y + dy < 32 and px[x + dx, y + dy][3] > 0)
            if n: gp[x, y] = (140, 255, 235, min(150, n * 14))
    glow.alpha_composite(out)
    for x, y in ((3, 4), (27, 6), (5, 26), (28, 27), (15, 2)): # little stars around it
        if glow.getpixel((x, y))[3] < 40: glow.putpixel((x, y), (255, 255, 255, 230))
    return glow
def find(p):
    d, stem = os.path.split(os.path.join(SRC, p))
    stem = stem.removesuffix("_new")
    for q in (stem + "_new", stem, stem + "_1_new", stem + "_1"):
        if os.path.exists(os.path.join(d, q + ".png")): return os.path.join(d, q + ".png")
    print("missing", p); return os.path.join(SRC, "item/potion/ruby_new.png") 
sheet = Image.new("RGBA", (34 * 8, 34 * len(ROWS)))
for y, row in enumerate(ROWS):
    for x, p in enumerate(row):
        p, _, tint = p.partition("~")
        im = Image.open(find(p)).convert("RGBA").crop((0, 0, 32, 32))
        if tint: # name~rrggbb is the same picture in another colour
            c = [int(tint[i:i + 2], 16) for i in (0, 2, 4)]
            im.putdata([tuple(min(255, (r + g + b) // 3 * k * 5 // 1020 if k < 255 else (r + g + b) // 3 * 5 // 4) for k in c) + (a,) for r, g, b, a in im.getdata()])
        sheet.paste(im, (x * 34 + 1, y * 34 + 1))
        if x == 6 and len(row) == 7: sheet.paste(void_of(im), (VOID_COL * 34 + 1, y * 34 + 1))
sheet.save(OUT, optimize=True)
print(OUT, sheet.size, os.path.getsize(OUT))

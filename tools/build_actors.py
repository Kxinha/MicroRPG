#!/usr/bin/env python3
"""Builds actors.png (heroes, enemies, props, effects) and actors.gd (where each one is).

  tools/build_actors.py "SRC_DIR/Dungeon Crawl Stone Soup Full"

Same CC0 tile set as build_tiles.py. Cells are 34 px with an empty border, 16 per row.
A hero is a paper doll: base, then clothes, head and hands, one sprite each, all drawn
from the same cell position. An entry may be several pictures glued together.
"""
import colorsys, os, sys
from PIL import Image

SRC = sys.argv[1]
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
M, P, D, F = "monster/", "player/", "dungeon/", "effect/"
S = {}
def put(name, *paths): S[name] = paths
def seq(name, base, stems):
    for i, s in enumerate(stems): put(name + str(i), base + s)

# --- enemies: letter + variant
seq("S", M + "amorphous/", ["jelly", "acid_blob", "azure_jelly"])
seq("G", M, ["goblin", "hobgoblin"])
seq("O", M, ["orc_warrior", "ogre"])
put("A0", M + "undead/skeletons/skeleton_humanoid_large", P + "hand_right/bow"); put("A1", M + "undead/skeletons/skeleton_humanoid_large", P + "hand_right/bow_blue")
seq("W", M, ["deep_elf_mage", "orc_wizard"])
seq("K", M, ["deep_elf_blademaster", "undead/unborn"])
seq("H", M, ["necromancer"])
seq("V", M + "undead/", ["vampire", "vampire_mage"])
seq("R", M + "undead/", ["wraith", "freezing_wraith", "phantom"])
seq("T", M + "nonliving/", ["stone_golem", "gargoyle"])
seq("L", M + "undead/", ["lich", "ancient_lich"])
seq("D", M + "demons/", ["red_devil", "balrug"])
seq("X", M, ["dragons/ice_dragon"])
seq("Z", M, ["demons/shadow_fiend", "demons/shadow_demon"])
seq("E", M, ["demons/imp", "nonliving/fire_elemental"])
seq("J", M, ["giant_amoeba", "amorphous/death_ooze"])
seq("N", M, ["orc_knight", "deep_elf_knight"])
put("Q0", M + "unique/ijyb"); put("mimic", D + "chest_2_open")
seq("B", M, ["undead/bone_dragon", "orc_warlord", "demons/abomination_large", "unique/menkaure", "demons/ice_fiend",
    "animals/orb_spider", "unique/iron_giant", "demons/pit_fiend", "demons/tentacled_monstrosity", "unique/gloorx_vloq"])
put("reaper", M + "demons/reaper"); put("skel", M + "undead/skeletons/skeleton_humanoid_small"); put("totem", D + "statues/orcish_idol")

# --- heroes
for n, b in {"Warrior": "human_male", "Rogue": "elf_female", "Mage": "human_female", "Paladin": "human_male", "Ranger": "elf_male", "Shaman": "orc_male", "Summoner": "deep_elf_male", "Cleric": "human_female"}.items(): put("base_" + n, P + "base/" + b)
BODY = {"armor": ["chainmail", "scalemail", "banded", "half_plate", "dragon_armor_shadow", "armor_blue_gold", "crystal_plate"],
    "leather": ["leather_armor", "leather_stud", "leather_green", "leather_metal", "dragon_armor_brown", "dragon_armor_green", "dragon_armor_gold"],
    "robe": ["robe_brown", "robe_blue", "robe_green_gold", "robe_red_gold", "robe_of_night", "robe_clouds", "robe_rainbow"],
    "start": ["ringmail", "leather_armor_2", "robe_blue_white", "plate_and_cloth", "legolas", "animal_skin", "robe_black_red", "robe_white"]}
HEAD = {"helm": ["iron_1", "iron_2", "fhelm_gray_3", "viking_gold", "black_horn", "full_gold", "art_dragonhelm"],
    "hood": ["hood_ybrown", "hood_gray", "hood_green", "ninja_black", "hood_red_2", "feather_blue", "crown_gold_1"],
    "hat": ["wizard_brown", "wizard_darkgreen", "wizard_blue", "wizard_purple", "wizard_blackred", "wizard_blackgold", "crown_gold_2"]}
HAND = {"Sword": ["short_sword", "long_sword", "falchion", "great_sword", "artefact/flaming_death", "artefact/plutonium_sword", "artefact/singing_sword"],
    "Axe": ["hand_axe", "axe", "broad_axe", "war_axe", "artefact/arga", "artefact/axe_trog", "artefact/axe_of_woe"],
    "Spear": ["spear_1", "spear_2", "spear_5", "trident", "trident_demon", "artefact/trident_octopus_king", "artefact/crystal_spear"],
    "Dagger": ["dagger", "knife", "dagger_slant", "sabre", "artefact/spriggans_knife", "artefact/arc_blade", "artefact/vampires_tooth"],
    "Hammer": ["club", "mace", "hammer", "morningstar", "artefact/undeadhunter", "artefact/wucad_mu", "artefact/mace_of_variability"],
    "Bow": ["bow", "bow_2", "bow_3", "bow_blue", "great_bow", "artefact/krishna", "artefact/krishna"],
    "Crossbow": ["crossbow", "hand_crossbow", "crossbow_2", "crossbow_3", "crossbow_4", "artefact/crossbow_fire", "artefact/sniper"],
    "Staff": ["staff_plain", "staff_large", "staff_mage", "staff_fork", "artefact/firestarter", "artefact/olgreb", "artefact/elemental_staff"],
    "Greatsword": ["heavy_sword", "broadsword", "great_sword", "double_sword", "triple_sword", "sword_seven", "artefact/doom_knight"],
    "Katana": ["scimitar", "katana", "sabre", "rapier", "sword_black", "artefact/bloodbane", "artefact/leech"],
    "Wand": ["rod_brown", "rod_thick", "rod_blue", "rod_emerald", "rod_ruby", "rod_magenta", "rod_moon"],
    "Flail": ["flail_ball", "flail_spike", "flail_ball_3", "flail_great", "eveningstar", "holy_scourge_1", "artefact/eos"],
    "Longbow": ["bow_2", "bow_3", "great_bow", "bow_blue", "artefact/sniper", "artefact/krishna", "great_bow"],
    "Club": ["stick", "giant_club", "staff_organic", "giant_club_spike", "staff_skull", "artefact/shillelagh", "staff_evil"],
    "Scythe": ["sickle", "scythe", "scythe_2", "halberd", "glaive_three", "artefact/finisher", "artefact/glaive_of_prune"],
    "Scepter": ["scepter", "mace_2", "staff_scepter", "mace_ruby", "staff_ring_blue", "artefact/asmodeus", "staff_fancy"]}
OFF = {"Buckler": ["buckler_round_2", "buckler_green", "shield_round_1", "shield_round_3", "shield_skull", "shield_middle_unicorn", "shield_of_resistance"],
    "Shield": ["shield_middle_gray", "shield_kite_1", "shield_kite_2", "shield_knight_rw", "shield_knight_blue", "lshield_gold", "shield_holy"]}
LEG = {"Warrior": "leg_armor_0", "Rogue": "pants_black", "Paladin": "leg_armor_2", "Ranger": "pants_darkgreen", "Shaman": "pants_short_brown"}
for kind, dirs in ((BODY, "body/"), (HEAD, "head/"), (HAND, "hand_right/"), (OFF, "hand_left/")):
    for k, l in kind.items(): seq(("body_" if k == "start" else "") + k + "_", P + dirs, l)
for k, v in LEG.items(): put("legs_" + k, P + "legs/" + v)
seq("boots_", P + "boots/", ["short_brown", "middle_brown", "middle_green", "middle_gray", "middle_purple", "middle_gold", "blue_gold"])
seq("Cloak_", P + "cloak/", ["brown", "gray", "green", "blue", "magenta", "red", "dragonskin"])
for n, f in {"Warrior": "head/fhelm_horn_2", "Rogue": "head/hood_black_2", "Mage": "head/wizard_blue", "Paladin": "head/iron_3", "Ranger": "head/hood_green", "Shaman": "head/bear", "Summoner": "head/hood_red", "Cleric": "head/hood_white"}.items(): put("head_" + n, P + f)
put("cape_Warrior", P + "cloak/red"); put("cape_Paladin", P + "cloak/white"); put("cape_Ranger", P + "cloak/green"); put("cape_Rogue", P + "cloak/black")
put("off_Warrior", P + "hand_left/shield_round_small"); put("off_Paladin", P + "hand_left/shield_middle_gray")

# --- the dungeon
put("merchant", M + "gnome"); put("shrine", D + "altars/altar_shining_one"); put("spring", D + "blue_fountain"); put("spikes", D + "traps/trap_spear")
put("brazier", D + "altars/altar_base"); seq("fire", D + "altars/altar_makhleb_flame_", "123"); put("trial", D + "altars/altar_yredelemnul")
put("rune", M + "statues/obelisk"); put("portal", D + "gateways/portal"); put("bless", D + "altars/gozag_0"); put("grave", D + "statues/crumbled_column_1")
seq("blood", "misc/blood/blood_red_", "0123456"); seq("goo", "misc/blood/blood_green_", "1234")
# --- effects, the eight ones turn clockwise from up
seq("arrow", F + "arrow_", "01234567"); seq("bolt", F + "crossbow_bolt_", "01234567"); seq("ice", F + "icicle_", "01234567")
seq("arc", F + "magic_dart_", "012345"); seq("flame", F + "flame_", "012"); seq("spirit", F + "sting_", "012")
seq("stone", F, ["stone_0"])
# --- spell icons of keys 1 to 3 (spells.gd), last so older cells keep their place
put("sp_shield_bash", "gui/skills/shields")
put("sp_war_cry", "gui/spells/enchantment/berserker_rage")
put("sp_leap_slam", "gui/abilities/jump")
put("sp_poison_blade", "gui/spells/poison/poison_brand")
put("sp_smoke_bomb", "gui/abilities/evoke_fog")
put("sp_fan_of_knives", "gui/spells/enchantment/sure_blade")
put("sp_frost_nova", "gui/spells/ice/ozocubus_refrigeration")
put("sp_blink", "gui/spells/translocation/blink")
put("sp_chain_lightning", "gui/spells/air/chain_lightning")
put("sp_judgment", "gui/spells/earth/maxwells_silver_hammer")
put("sp_consecrate", "gui/invocations/tso_bless_weapon")
put("sp_divine_shield", "gui/spells/ice/condensation_shield")
put("sp_snare_trap", "gui/spells/divination/detect_traps")
put("sp_piercing_shot", "gui/spells/conjuration/force_lance")
put("sp_rain_of_arrows", "gui/skills/bows")
put("sp_lightning_bolt", "gui/spells/air/lightning_bolt")
put("sp_healing_wave", "gui/spells/necromancy/regeneration")
put("sp_earthquake", "gui/invocations/qazlal_upheaval")
put("sp_bone_spear", "gui/spells/necromancy/bone_shards")
put("sp_bone_shield", "gui/spells/necromancy/animate_skeleton")
put("sp_soul_harvest", "gui/spells/necromancy/vampiric_draining")
put("sp_smite", "gui/spells/conjuration/searing_ray")
put("sp_sanctuary", "gui/invocations/elyvilon_heal_other")
put("sp_guardian_angel", "gui/spells/necromancy/deaths_door")

def find(p):
    d, stem = os.path.split(os.path.join(SRC, p))
    for q in (stem + "_new", stem, stem + "_1_new", stem + "_1"):
        if os.path.exists(os.path.join(d, q + ".png")): return os.path.join(d, q + ".png")
    bad.append(p); return None
bad, cells = [], []
for name, paths in S.items():
    cell = Image.new("RGBA", (32, 32))
    for p in paths:
        f = find(p)
        if f is None: continue
        im = Image.open(f).convert("RGBA")
        if im.size != (32, 32): print("size", p, im.size); im = im.crop((0, 0, 32, 32))
        cell.alpha_composite(im)
    cells.append((name, cell))
if bad: raise SystemExit("missing " + " ".join(bad))
cols = 16
sheet = Image.new("RGBA", (34 * cols, 34 * -(-len(cells) // cols)))
for i, (name, cell) in enumerate(cells): sheet.paste(cell, (i % cols * 34 + 1, i // cols * 34 + 1))
sheet.save(os.path.join(ROOT, "actors.png"), optimize=True)
with open(os.path.join(ROOT, "actors.gd"), "w") as f:
    f.write("# Made by tools/build_actors.py, do not edit. Where every sprite is in actors.png\nconst COLS := %d\nconst CELL := {" % cols)
    f.write(", ".join('"%s": %d' % (n, i) for i, (n, _) in enumerate(cells)) + "}\n")
print(len(cells), sheet.size, os.path.getsize(os.path.join(ROOT, "actors.png")))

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
put("sp_flame_wave", "gui/spells/fire/flame_tongue")  # was Blink until 5.24.0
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
put("sp_soul_harvest", "gui/spells/necromancy/vampiric_draining_new")
put("sp_smite", "gui/spells/conjuration/searing_ray")
put("sp_sanctuary", "gui/invocations/elyvilon_heal_other")
put("sp_guardian_angel", "gui/spells/necromancy/deaths_door")
# spells of keys 4 and 5, the new Summoner spell and the minions (4.7.0)
for n, f in {"bladestorm": "spells/enchantment/tukimas_dance", "avatar": "spells/fire/ring_of_flames", "shadow_dance": "invocations/dithmenos_shadow_step",
        "death_mark": "spells/necromancy/death_channel", "meteor": "spells/fire/fire_storm", "blizzard": "spells/ice/ice_storm",
        "lay_on_hands": "spells/necromancy/borgnjors_revivification", "last_stand": "spells/ice/ozocubus_armor", "explosive_arrow": "spells/fire/fireball",
        "call_wild": "spells/summoning/call_canine_familiar", "chain_heal": "spells/summoning/summon_lightning_spire", "storm_totem": "spells/air/conjure_ball_lightning",
        "raise_archer": "spells/necromancy/animate_dead", "bone_golem": "spells/summoning/summon_guardian_golem", "summon_demon": "spells/summoning/summon_demon",
        "holy_nova": "spells/necromancy/dispel_undead", "divine_hymn": "spells/enchantment/song_of_slaying"}.items(): put("sp_" + n, "gui/" + f)
for i in range(1, 5): put("d_mold%d" % i, "misc/mold_glowing_%d" % i); put("d_moss%d" % i, D + "mold_large_%d" % i)
put("d_bone", "item/food/bone")
# Hell (4.7.0)
put("F0", M + "animals/hell_hound"); put("U0", M + "demons/tormentor"); put("Y0", M + "demons/executioner"); put("Y1", M + "demons/hell_sentinel")
# The deep (4.9.0): kinds of deep.gd and the elder bosses, kept after everything older
DEEP = {"a": ["eyes/great_orb_of_eyes", "eyes/eye_of_devastation"], "c": ["undead/rotting_hulk", "undead/bog_body"], "d": ["undead/flayed_ghost", "undead/silent_spectre"],
    "e": ["nonliving/air_elemental", "nonliving/electric_golem"], "f": ["deep_elf_high_priest", "orc_high_priest"], "g": ["yaktaur_captain", "centaur_warrior"],
    "h": ["demons/rakshasa"], "i": ["dragons/hydra_5", "unique/lernaean_hydra"], "j": ["juggernaut", "nonliving/iron_golem"],
    "l": ["dragons/shadow_dragon", "dragons/dragon", "golden_dragon"], "m": ["death_knight", "undead/revenant"], "n": ["holy/ophan", "angel"],
    "o": ["demons/cigotuvis_monster", "aberration/unseen_horror"], "p": ["sphinx"], "q": ["demons/chaos_spawn_5", "demons/neqoxec"], "r": ["unique/mnoleg", "unique/lom_lobon"]}
def deep():
    for k, l in DEEP.items(): seq(k, M, l)
    for i, f in enumerate(["unique/jormungandr", "eyes/shining_eye", "titan", "demons/sun_demon"]): put("B%d" % (12 + i), M + f)
put("B10", M + "unique/cerebov"); put("B11", M + "demons/fiend")
# The Void (5.3.0): Warden of Nothing and Nhal'Zeth the Unmaker
put("B16", M + "demons/shadow_fiend_new"); put("B17", M + "unique/gloorx_vloq")
put("m_wolf", M + "animals/wolf"); put("m_golem", M + "nonliving/guardian_golem"); put("m_demon", M + "demons/hellion")
deep()
# The Void, round 2: things of the Void, the lords' servants and the other four lords
VOIDK = {"b": ["abyss/wretched_star"], "k": ["abyss/starcursed_mass"], "s": ["abyss/lurking_horror"], "t": ["abyss/apocalypse_crab"],
    "u": ["abyss/ancient_zyme"], "v": ["gen:eyemass"], "w": ["undead/macabre_mass"], "x": ["undead/unborn", "abyss/tentacled_starspawn"],
    "y": ["undead/shadow_wraith"], "z": ["undead/eidolon"], "C": ["undead/profane_servitor"], "I": ["abyss/silver_star"],
    "M": ["nonliving/spellforged_servitor"], "P": ["nonliving/spatial_vortex_1"]}
for k, l in VOIDK.items(): seq(k, M, l)
for i, f in enumerate(["abyss/worldbinder", "demons/tentacled_monstrosity", "undead/ancient_lich", "nonliving/fulminant_prism_1"]): put("B%d" % (18 + i), M + f)
# Icons of the class skills (E), ultimates (F), buffs and the bar (5.0.0)
for n, f in {"e_Warrior": "invocations/ru_draw_out_power", "e_Rogue": "invocations/ru_power_leap", "e_Mage": "spells/conjuration/iskenderuns_mystic_blast", "e_Paladin": "invocations/zin_donate",
        "e_Ranger": "spells/conjuration/dazzling_spray", "e_Shaman": "spells/summoning/summon_elemental", "e_Summoner": "spells/necromancy/control_undead", "e_Cleric": "invocations/elyvilon_heal_other",
        "f_Warrior": "invocations/qazlal_disaster_area", "f_Rogue": "spells/enchantment/tukimas_vorpal_blade", "f_Mage": "spells/fire/delayed_fireball", "f_Paladin": "spells/enchantment/corona",
        "f_Ranger": "spells/conjuration/fulminant_prism", "f_Shaman": "invocations/qazlal_elemental_force", "f_Summoner": "spells/summoning/demonic_horde", "f_Cleric": "spells/necromancy/regeneration",
        "dash": "spells/enchantment/haste", "b_haste": "spells/air/swiftness", "b_rage": "spells/enchantment/berserker_rage", "b_renew": "spells/poison/cure_poison", "b_ward": "spells/earth/stoneskin"}.items(): put("sp_" + n, "gui/" + f)
for n, f in {"bag": "dungeon/chest_2_closed", "map": "gui/commands/display_map", "book": "item/book/gold", "potion": "item/potion/ruby", "gold": "item/gold/gold_pile_10", "anvil": "item/weapon/war_hammer"}.items(): put("sp_i_" + n, f)
# Pets, gems and achievements (5.2.0), after everything older so the cells keep their place
put("pet_bat", M + "animals/bat"); put("pet_fire", M + "animals/fire_bat"); put("pet_hound", M + "animals/jackal_new")
for i, f in enumerate(["rune_demonic_4", "rune_demonic_2", "rune_lom_lobon_new", "rune_demonic_3", "rune_cocytus_new",
        "rune_demonic_1", "rune_gehenna_new", "rune_vaults", "rune_slime", "rune_demonic_6"]): put("gem_%d" % i, "item/misc/runes/" + f)
put("ev_rain", "item/gold/gold_pile_25"); put("ev_moon", "gui/spells/necromancy/vampiric_draining_new"); put("ev_horde", "gui/spells/summoning/summon_horrible_things")
put("trophy", "item/misc/misc_crystal_new")
# Arsenal (6.0.0): the eight new weapon kinds in the hand, after everything older so the cells keep their place
HAND2 = {"Battleaxe": ["battleaxe", "battleaxe_2", "axe_double", "great_axe", "axe_executioner_new", "axe_blood", "artefact/axe_of_woe"],
    "Maul": ["great_mace", "great_mace_2", "large_mace", "hammer_3", "rod_hammer", "artefact/mace_of_variability", "artefact/wucad_mu"],
    "Poleaxe": ["pole_forked", "glaive", "glaive_2", "d_glaive", "glaive_3", "artefact/glaive_of_the_guard", "artefact/dire_lajatang"],
    "Halberd": ["pike", "halberd", "lance", "lance_2", "glaive_three_2", "artefact/glaive_of_prune", "trident_elec"],
    "Mace": ["mace", "mace_2", "mace_3", "morningstar_2", "eveningstar", "artefact/mace_of_brilliance", "mace_ruby"],
    "Knuckles": ["../gloves/glove_brown", "../gloves/glove_short_gray", "../gloves/glove_gray", "../gloves/gauntlet_blue", "../gloves/glove_red", "../gloves/claws", "../gloves/glove_gold"],
    "Shortsword": ["short_sword", "short_sword_2", "sword_thief", "sword_breaker", "sword_jag", "artefact/cutlass", "artefact/knife_of_accuracy"],
    "Throwing": ["dart", "knife", "dagger_slant", "dagger_slant_2", "enchantress_dagger", "artefact/spriggans_knife", "artefact/arc_blade"]}
for k, l in HAND2.items(): seq(k + "_", P + "hand_right/", l)

def find(p):
    d, stem = os.path.split(os.path.join(SRC, p))
    for q in (stem + "_new", stem, stem + "_1_new", stem + "_1"):
        if os.path.exists(os.path.join(d, q + ".png")): return os.path.join(d, q + ".png")
    bad.append(p); return None
# --- HD: every 32 px picture becomes 64 px. Scale2x twice keeps the pixel art edges smooth
# instead of blocky, then a soft downscale. Creatures and props also get a dark outline,
# light from above and a warm rim, so they stand out from the floor. Paper doll layers stay
# without an outline (the game draws one around the whole hero) and effects stay as they are.
import numpy as np
PX = 64
DOLL = ("base_", "armor_", "leather_", "robe_", "body_", "helm_", "hood_", "hat_", "legs_", "boots_", "Cloak_", "head_", "cape_", "off_") + tuple(k + "_" for k in list(HAND) + list(OFF) + ["Battleaxe", "Maul", "Poleaxe", "Halberd", "Mace", "Knuckles", "Shortsword", "Throwing"])
FLAT = ("blood", "goo", "arrow", "bolt", "ice", "arc", "flame", "spirit", "stone", "sp_", "spikes", "fire", "d_")
def scale2x(a):
    h, w = a.shape[:2]
    p = np.pad(a, ((1, 1), (1, 1), (0, 0)), mode="edge")
    E = p[1:-1, 1:-1]; B = p[:-2, 1:-1]; H = p[2:, 1:-1]; D = p[1:-1, :-2]; F = p[1:-1, 2:]
    eq = lambda x, y: np.all(x == y, axis=2)
    c = (~eq(B, H)) & (~eq(D, F))
    o = np.zeros((h * 2, w * 2, 4), a.dtype)
    o[0::2, 0::2] = np.where((c & eq(D, B))[..., None], D, E)
    o[0::2, 1::2] = np.where((c & eq(B, F))[..., None], F, E)
    o[1::2, 0::2] = np.where((c & eq(D, H))[..., None], D, E)
    o[1::2, 1::2] = np.where((c & eq(H, F))[..., None], F, E)
    return o
def dilate(m, r):
    o = m.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            if dx * dx + dy * dy <= r * r + 1: o |= np.roll(np.roll(m, dy, 0), dx, 1)
    return o
def hd(cell, name):
    a = scale2x(scale2x(np.array(cell)))
    im = Image.fromarray(a, "RGBA").convert("RGBa").resize((PX, PX), Image.LANCZOS).convert("RGBA")
    if name.startswith(DOLL) or (name.startswith(FLAT) and not name.startswith("fire")):
        return im
    # room for the outline, or big creatures end in a hard square edge
    small = im.resize((PX - 6, PX - 6), Image.LANCZOS); im = Image.new("RGBA", (PX, PX)); im.paste(small, (3, 4))
    a = np.array(im).astype(np.float32)
    m = a[..., 3] > 110
    # light from above: the top is a little brighter, the feet darker
    g = np.linspace(1.12, 0.80, PX)[:, None, None]
    a[..., :3] *= g
    # a warm rim where the light from the top left touches the edge
    rim = m & ~np.roll(np.roll(m, 2, 0), 2, 1)
    a[rim, :3] = a[rim, :3] * 0.6 + np.array([255, 235, 200]) * 0.4
    a[..., :3] = np.clip((a[..., :3] - 128) * 1.08 + 128, 0, 255)
    out = np.zeros_like(a)
    soft = dilate(m, 3) & ~m; hard = dilate(m, 2) & ~m
    out[soft] = [10, 6, 14, 90]; out[hard] = [14, 8, 18, 235]
    keep = a[..., 3] > 0
    w = (a[..., 3:4] / 255.0)
    out[..., :3] = np.where(keep[..., None], a[..., :3] * w + out[..., :3] * (1 - w), out[..., :3])
    out[..., 3] = np.maximum(out[..., 3], a[..., 3])
    return Image.fromarray(out.clip(0, 255).astype(np.uint8), "RGBA")

import random
def eyemass():
    """The Watching Mass: a lump of grey-pink flesh grown all over with eyes of every size."""
    base = Image.open(find("monster/amorphous/death_ooze")).convert("RGBA").crop((0, 0, 32, 32))
    px = base.load()
    for y in range(32):
        for x in range(32):
            r, g, b, a = px[x, y]
            if a: l = (r + g + b) / 765.0; px[x, y] = (int(90 + 150 * l), int(60 + 95 * l), int(70 + 100 * l), a)
    big = Image.open(find("monster/eyes/giant_eyeball")).convert("RGBA").crop((0, 0, 32, 32)).resize((15, 15), Image.LANCZOS)
    base.alpha_composite(big, (9, 10))
    rnd = random.Random(7)
    spots = []
    for _ in range(200):
        if len(spots) >= 11: break
        x, y, r = rnd.randint(3, 28), rnd.randint(4, 29), rnd.choice((1, 1, 2, 2, 3))
        if px[x, y][3] < 200 or (8 <= x <= 24 and 9 <= y <= 25) or any(abs(x - a) + abs(y - b) < r + c + 2 for a, b, c in spots): continue
        spots.append((x, y, r))
    for x, y, r in spots:
        for dy in range(-r, r + 1):
            for dx in range(-r - 1, r + 2):
                if (dx / (r + 1.2)) ** 2 + (dy / (r + 0.3)) ** 2 <= 1.0 and 0 <= x + dx < 32 and 0 <= y + dy < 32:
                    px[x + dx, y + dy] = (240, 232, 215, 255)
        ix, iy = x + rnd.choice((-1, 0, 0, 1)) * (r > 1), y + rnd.choice((0, 0, 1)) * (r > 1)
        for dy in range(-(r > 2), (r > 2) + 1):
            for dx in range(-(r > 1), (r > 1) + 1):
                px[ix + dx, iy + dy] = (rnd.choice((150, 60, 200)), 20, rnd.choice((30, 160, 40)), 255)
        px[ix, iy] = (5, 0, 5, 255)
        for dx in range(-r - 1, r + 2): # a red rim under each eye
            if 0 <= y + r + 1 < 32 and 0 <= x + dx < 32 and px[x + dx, y + r + 1][3] > 0: px[x + dx, y + r + 1] = (150, 40, 55, 255)
    return base

bad, cells = [], []
for name, paths in S.items():
    cell = Image.new("RGBA", (32, 32))
    for p in paths:
        if p.endswith("gen:eyemass"): cell.alpha_composite(eyemass()); continue
        f = find(p)
        if f is None: continue
        im = Image.open(f).convert("RGBA")
        if im.size != (32, 32): print("size", p, im.size); im = im.crop((0, 0, 32, 32))
        cell.alpha_composite(im)
    cells.append((name, hd(cell, name)))
if bad: raise SystemExit("missing " + " ".join(bad))
cols = 16; st = PX + 2
sheet = Image.new("RGBA", (st * cols, st * -(-len(cells) // cols)))
for i, (name, cell) in enumerate(cells): sheet.paste(cell, (i % cols * st + 1, i // cols * st + 1))
sheet.save(os.path.join(ROOT, "actors.png"), optimize=True)
with open(os.path.join(ROOT, "actors.gd"), "w") as f:
    f.write("# Made by tools/build_actors.py, do not edit. Where every sprite is in actors.png\nconst COLS := %d\nconst PX := %d\nconst CELL := {" % (cols, PX))
    f.write(", ".join('"%s": %d' % (n, i) for i, (n, _) in enumerate(cells)) + "}\n")
print(len(cells), sheet.size, os.path.getsize(os.path.join(ROOT, "actors.png")))

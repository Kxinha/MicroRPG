#!/usr/bin/env python3
"""Builds update/audio-<N>.zip, the music and sounds every copy downloads once.

  tools/build_audio.py SRC_DIR N

SRC_DIR holds the original downloads, unpacked as listed in AUDIO_CREDITS.md:
SRC_DIR/dl and dl2 (music files) and SRC_DIR/x (unpacked sound packs). Nothing here is
synthesized: files are only trimmed, levelled and encoded to Ogg Vorbis.
Afterwards set PACK_N and PACK_SHA in game_audio.gd.
"""
import hashlib, os, re, subprocess, sys, tempfile, zipfile
from concurrent.futures import ThreadPoolExecutor

SRC, N = sys.argv[1], sys.argv[2]
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TMP = tempfile.mkdtemp(prefix="mrpg-audio.")
DL, X = os.path.join(SRC, "dl/"), os.path.join(SRC, "x/")

# name: (file, seamless loop). The others crossfade into the next track.
D2 = os.path.join(SRC, "dl2/")
MUSIC = {
    "menu": (X + "FantasyChoir24bit/Fantasy Choir 2.wav", False),
    "menu2": (D2 + "x/A Dream of First Flight MP3/A Dream of First Flight MP3.mp3", False),
    "crypt": (DL + "GameMusic_ForestTheme_24_0.mp3", False),
    "crypt2": (DL + "dungeon002_0.ogg", False),
    "goblin": (D2 + "elyvilon_-_drums_in_the_deepwood_-_04_peikon_luola.mp3", False),
    "goblin2": (D2 + "the_grumpy_goblin.mp3", False),
    "mire": (D2 + "the_swamps_0.mp3", False),
    "mire2": (D2 + "elyvilon_-_drums_in_the_deepwood_-_05_what_broods_under_deepening_cloudmurk.mp3", False),
    "tomb": (D2 + "x/Heated Lands MP3/Heated Lands - MP3.mp3", False),
    "tomb2": (D2 + "caravan.ogg.ogg", False),
    "frozen": (D2 + "x/Cold Sanctuary MP3/Cold Sanctuary MP3.mp3", False),
    "frozen2": (DL + "019_seven_and_eight_7-8_combined_0.mp3", False),
    "crystal": (DL + "song18_0.mp3", False),
    "crystal2": (DL + "song21_0.mp3", False),
    "obsidian": (DL + "The_Dark_Amulet_0.mp3", False),
    "obsidian2": (D2 + "Of Far Different Nature - In Darkness (CC-BY).wav", False),
    "volcanic": (D2 + "LavaLand - One Loop_0.ogg", False),
    "volcanic2": (D2 + "Shrine to the Smoldering Volcano_0.mp3", False),
    "flesh": (D2 + "retro_spooky_soundscape_the_whispering_shadows_dungeon_clement_panchout_2016_1.wav", False),
    "abyss": (DL + "Dark_Descent_0.mp3", False),
    "sanctuary": (DL + "The_Old_Tower_Inn.mp3", False),
    "sanctuary2": (DL + "TownTheme.mp3", False),
    "boss": (DL + "Juhani_Junkala_-_Epic_Boss_Battle_[Seamlessly_Looping].wav", True),
    "boss2": (DL + "CleytonRX_-_Battle_RPG_Theme_Var_0.ogg", True),
    "boss3": (X + "boss_battle_2_metal_pack/boss_battle_#2_metal_loop.wav", True),
    "reaper": (DL + "determined_pursuit_loop.wav", True),
    "victory": (X + "Lively_Meadow_Collection_0/Lively Meadow Collection/Lively Meadow Victory Fanfare.wav", False),
}
K, R, C, H = X + "RPGsounds_Kenney/OGG/", X + "80-CC0-RPG-SFX_0/", X + "80-CC0-creature-SFX_0/", X + "100-CC0-SFX_0/"
P, W, S = X + "rpg_sound_pack/RPG Sound Pack/", X + "100-CC0-wood-metal-SFX/", X + "swishes/swishes/"
V, M, L = X + "inventory_sound_effects/inventory_sound_effects/", X + "monster-sounds-volume-2/Monster-Sounds-Volume-2/", X + "lvl/Level Up!/"
def r(base, pat, idx, ext): return [base + pat % i + ext for i in idx]
SFX = {
    "swing": r(S, "swish-%d", [1, 3, 5, 6, 8], ".wav"),
    "swing_big": r(X + "battle_sound_effects_0/battle_sound_effects/", "swish_%d", [2, 3, 4], ".wav"),
    "slice": r(K, "knifeSlice%s", ["", "2"], ".ogg"),
    "bow": [X + "battle_sound_effects_0/battle_sound_effects/Bow.wav"],
    "cast": r(R, "spell_fire_%02d", [1, 2, 6], ".ogg"),
    "bolt": r(R, "spell_%02d", [1, 2], ".ogg"),
    "magic": [P + "battle/magic1.wav"],
    "holy": [P + "battle/spell.wav"],
    "fire": r(R, "spell_fire_%02d", [3, 4, 5], ".ogg"),
    "hit": r(H, "hit_%02d", [3, 4], ".ogg") + [K + "chop.ogg", H + "slam_03.ogg"],
    "blade": r(R, "blade_%02d", [1, 2, 3], ".ogg"),
    "block": [V + "metal-clash.wav"] + r(W, "metal_hit_%02d", [1, 2, 3], ".ogg"),
    "hurt": r(H, "hit_%02d", [1, 2], ".ogg") + [K + "dropLeather.ogg"],
    "thud": r(H, "slam_%02d", [2, 3, 7], ".ogg"),
    "boom": [H + "explosion.ogg"],
    "gong": [H + "gong_02.ogg"],
    "bell": [H + "bell_03.ogg"],
    "glass": r(H, "glass_%02d", [4, 5], ".ogg"),
    "fall": [W + "wood_falling_01.ogg", H + "slam_02.ogg"],
    "step": r(K, "footstep%02d", range(10), ".ogg"),
    "step_snow": [X + "_5Bkdd_5DDifferentSteps_0/gravel.ogg", X + "_5Bkdd_5DDifferentSteps_0/mud02.ogg"],
    "dash": r(K, "cloth%d", [1, 2, 4], ".ogg"),
    "door_open": r(K, "doorOpen_%d", [1, 2], ".ogg"),
    "door_close": r(K, "doorClose_%d", [1, 2, 3, 4], ".ogg"),
    "rocks": r(R, "stones_%02d", [1, 3, 4], ".ogg"),
    "chest": [H + "wooded_box_open.ogg", R + "lock_02.ogg"],
    "coin": r(R, "item_coins_%02d", [1, 2, 3], ".ogg"),
    "coins": r(K, "handleCoins%s", ["", "2"], ".ogg"),
    "bottle": [P + "inventory/bottle.wav"],
    "drink": [P + "inventory/bubble.wav", P + "inventory/bubble2.wav"],
    "loot": r(K, "handleSmallLeather%s", ["", "2"], ".ogg"),
    "armor": [P + "inventory/chainmail1.wav", P + "inventory/chainmail2.wav"],
    "draw": r(K, "drawKnife%d", [1, 2, 3], ".ogg"),
    "ring": [V + "ring_inventory.wav"],
    "rare": [L + "glassbell.wav"],
    "levelup": [L + "orchestra.wav"],
    "shrine": [L + "piano.wav"],
    "page": r(K, "bookFlip%d", [2, 3], ".ogg"),
    "book": [K + "bookOpen.ogg"],
    "book_close": [K + "bookClose.ogg"],
    "click": [K + "metalLatch.ogg"],
    "tick": [P + "inventory/wood-small.wav"],
    "slime": r(P + "NPC/slime/", "slime%d", [2, 4, 5, 6, 7, 8], ".wav"),
    "goblin": r(M, "Monster-%d", [1, 3, 4, 6], ".wav"),
    "orc": r(P + "NPC/ogre/", "ogre%d", [1, 2, 3, 4, 5], ".wav"),
    "bones": r(R, "item_wood_%02d", [1, 2, 3], ".ogg") + [W + "wood_falling_02.ogg"],
    "shade": r(P + "NPC/shade/", "shade%d", [1, 2, 3, 4, 5, 14], ".wav"),
    "giant": r(P + "NPC/giant/", "giant%d", [1, 3, 4], ".wav"),
    "beast": r(P + "NPC/gutteral beast/", "mnstr%d", [1, 2, 3, 7, 9, 12], ".wav"),
    "imp": r(M, "monster-%d", [10, 12, 16], ".wav"),
    "roar": r(R, "creature_roar_%02d", [2, 3], ".ogg") + [R + "creature_monster_03.ogg"],
    "bite": [P + "NPC/beetle/bite-small.wav", P + "NPC/beetle/bite-small3.wav"],
    "chain": r(R, "chain_%02d", [1, 2], ".ogg"),
}
MONO_LOUD = -20.0  # mean level every effect is brought to, peak capped at -3 dB

def ff(*a): return subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-y", *a], capture_output=True, text=True, check=True)
TRIM = "silenceremove=start_periods=1:start_threshold=%s,areverse,silenceremove=start_periods=1:start_threshold=%s,areverse"

def music(item):
    name, (src, loop) = item
    quiet = float(re.findall(r"I:\s+(-?[\d.]+) LUFS", ff("-i", src, "-af", "ebur128", "-f", "null", "-").stderr)[-1])
    edge = "%ddB" % min(-45, quiet - 27)  # soft pieces keep their soft start
    pre = "" if loop else TRIM % (edge, edge) + ","
    log = ff("-i", src, "-af", pre + "ebur128=peak=true", "-f", "null", "-").stderr
    lufs = float(re.findall(r"I:\s+(-?[\d.]+) LUFS", log)[-1])
    out = "%s/music/%s.ogg" % (TMP, name)
    ff("-i", src, "-vn", "-map_metadata", "-1", "-af", pre + "volume=%.2fdB,alimiter=limit=0.89:level=0" % (-18.0 - lufs),
       "-ar", "44100", "-ac", "2", "-c:a", "libvorbis", "-q:a", "2", out)

def sfx(item):
    out, src = item
    trim = TRIM % ("-50dB", "-55dB") + ",aresample=44100"
    log = ff("-i", src, "-af", "pan=mono|c0=.5*c0+.5*c%d," % (channels(src) - 1) + trim + ",volumedetect", "-f", "null", "-").stderr
    mean = float(re.search(r"mean_volume: (-?[\d.]+)", log)[1]); peak = float(re.search(r"max_volume: (-?[\d.]+)", log)[1])
    gain = min(MONO_LOUD - mean, -3.0 - peak)
    ff("-i", src, "-map_metadata", "-1", "-af", "pan=mono|c0=.5*c0+.5*c%d," % (channels(src) - 1) + trim +
       ",volume=%.2fdB,afade=t=in:d=0.002,areverse,afade=t=in:d=0.02,areverse" % gain, "-c:a", "libvorbis", "-q:a", "3", out)

def channels(src):
    return int(subprocess.run(["ffprobe", "-v", "error", "-select_streams", "a:0", "-show_entries", "stream=channels", "-of", "csv=p=0", src],
        capture_output=True, text=True).stdout.strip().strip(",")) if src else 1

os.makedirs(TMP + "/music"); os.makedirs(TMP + "/sfx")
jobs = [("%s/sfx/%s.%d.ogg" % (TMP, n, i), s) for n, l in SFX.items() for i, s in enumerate(l)]
with ThreadPoolExecutor(8) as ex:
    list(ex.map(music, MUSIC.items())); list(ex.map(sfx, jobs))
out = os.path.join(ROOT, "update", "audio-%s.zip" % N)
with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as z:
    for d in ("music", "sfx"):
        for f in sorted(os.listdir(os.path.join(TMP, d))):
            zi = zipfile.ZipInfo(d + "/" + f, (2026, 1, 1, 0, 0, 0))
            z.writestr(zi, open(os.path.join(TMP, d, f), "rb").read())
    z.writestr(zipfile.ZipInfo("CREDITS.md", (2026, 1, 1, 0, 0, 0)), open(os.path.join(ROOT, "AUDIO_CREDITS.md"), "rb").read())
print(out, os.path.getsize(out), hashlib.sha256(open(out, "rb").read()).hexdigest())

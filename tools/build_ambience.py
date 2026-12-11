#!/usr/bin/env python3
"""Builds update/ambience-<N>.zip: the sounds of the dungeon itself, downloaded once next to the audio pack.

  tools/build_ambience.py SRC_DIR N

SRC_DIR is the same folder as for tools/build_audio.py, with the ambience downloads in
SRC_DIR/dl3, dl4 and unpacked in SRC_DIR/x3, x4 (see AUDIO_CREDITS.md). Recordings are only trimmed,
levelled, mixed and encoded, nothing is synthesized.
Afterwards set AMB_N and AMB_SHA in game_audio.gd.
"""
import hashlib, os, subprocess, sys, tempfile, zipfile
from concurrent.futures import ThreadPoolExecutor

SRC, N = sys.argv[1], sys.argv[2]
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TMP = tempfile.mkdtemp(prefix="mrpg-amb.")
D, X = os.path.join(SRC, "dl3/"), os.path.join(SRC, "x3/")
HR, FA = X + "Horror Sound Library/Horror Sound Library/Wav/", X + "Fantasy Sound Library/Fantasy Sound Library/Wav/"
D4, X4 = os.path.join(SRC, "dl4/"), os.path.join(SRC, "x4/")
EE, SW = X + "moody/atmosmoody/atmoseerie0", X + "swamp_sounds/"

# Beds: long sounds that never stop. name: ([sources mixed together], seconds kept)
BEDS = {
    "crypt": ([D + "dungeon_ambient_1_0.ogg"], 94),
    "cave": ([FA + "Ambience_Cave_00.wav"], 55),
    "swamp": ([D + "swamp.ogg"], 120),
    "tomb": ([EE + "1.mp3.flac"], 20),
    "frozen": ([EE + "2.mp3.flac", D + "wind woosh loop.ogg"], 20),
    "drips": ([D + "atmosbasement.mp3_.flac"], 20),
    "obsidian": ([EE + "3.mp3.flac"], 20),
    "lava": ([X + "lavaloop/LavaLoop.wav"], 19),
    "belly": ([HR + "Ambience_MonstersBelly_00.wav"], 60),
    "abyss": ([HR + "Ambience_Hell_02.wav"], 60),
    "hell": ([HR + "Ambience_Hell_01.wav", X + "lavaloop/LavaLoop.wav"], 60),
    "dark": ([D4 + "dark_cavern_ambient_002.ogg"], 120),
}
# One shots heard somewhere in the dark
def r(base, pat, idx): return [base + pat % i for i in idx]
SHOTS = {
    "x_drip": r(HR + "Bloop Drip/Blood_Drip_", "%02d.wav", [0, 1, 4, 6, 9]),
    "x_bone": r(HR, "Bonecrack_%02d.wav", range(4)),
    "x_growl": r(HR, "Monster_%02d.wav", range(7)),
    "x_moan": r(HR, "Zombie_%02d.wav", range(5)),
    "x_ghost": [D + "ghost.wav"] + r(X + "dark_ambiences/dark_ambiences/", "ambience-%d.wav", [1, 2, 5]),
    "x_laugh": r(HR, "Laugh_Evil_%02d.wav", range(3)),
    "x_gate": [HR + "Gate_Open_00.wav"],
    "x_bubble": [SW + "bubbling_1.ogg", SW + "bubbling_3.ogg"],
    "x_goblin": r(FA, "Goblin_%02d.wav", range(5)),
    "x_dragon": r(FA, "Dragon_Growl_%02d.wav", range(2)),
    "x_breath": r(HR + "Breath Scared/Breath_Scared_", "%02d.wav", [0, 2, 5, 8, 13]),
    "x_fire": [D + "fire-1_0.ogg"],
    "x_scream": r(HR, "Scream_Male_%02d.wav", range(5)) + [X4 + "female_screams/2.ogg", X4 + "female_screams/3.ogg"],
    "x_spirit": r(X4 + "qubodup-GhostMoans/qubodup-GhostMoans/wav/", "qubodup-GhostMoan%02d.wav", range(1, 6)) + [D4 + "ghostbreath.flac"],
    "x_horror": r(X4 + "horror_sfx/", "horror_effect%d.wav", [1, 2]),
    "x_crow": [HR + "Ambience_MurderofCrows_00.wav"],
}
# Dark music for the biomes and the lord of Hell. Quiet, it sits under the ambience
Z = "Zander Noriega - Dragged Through Hellfire"
MUSIC = {
    "d_tombs": D4 + "Forgoten_tombs_1.mp3", "d_waste": D4 + "Juhani Junkala - Post Apocalyptic Wastelands [Loop Ready].ogg",
    "d_drone": D4 + "Dark _Atmosphere13_Looped_24bit.wav", "d_apparitions": D4 + "Ancient Apparitions.ogg", "d_echoes": D4 + "echoes_of_the_past.wav",
    "d_wind": D4 + "Scary Ambient Wind.ogg", "d_temple": D4 + "main_loop.wav", "hellboss": X4 + Z + "/" + Z + ".wav",
}

def ff(*a): return subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-y", *a], capture_output=True, text=True, check=True)
def lufs(src, af):
    log = ff("-i", src, "-af", af + ("," if af else "") + "ebur128", "-f", "null", "-").stderr
    return float([l for l in log.splitlines() if l.strip().startswith("I:")][-1].split()[1])

def bed(item):
    name, (srcs, secs) = item
    mix = TMP + "/mix_%s.wav" % name
    if len(srcs) == 1:
        ff("-i", srcs[0], "-t", str(secs), "-ac", "2", "-ar", "44100", mix)
    else: # the first is the body, the others loop under it
        args = ["-i", srcs[0]]
        for s in srcs[1:]: args += ["-stream_loop", "-1", "-i", s]
        ff(*args, "-filter_complex", "amix=inputs=%d:duration=first:normalize=0" % len(srcs), "-t", str(secs), "-ac", "2", "-ar", "44100", mix)
    gain = -24.0 - lufs(mix, "")
    ff("-i", mix, "-af", "volume=%.2fdB,alimiter=limit=0.7:level=0" % gain, "-c:a", "libvorbis", "-q:a", "1", TMP + "/amb/%s.ogg" % name)

def music(item):
    name, src = item
    gain = (-17.0 if name == "hellboss" else -20.0) - lufs(src, "")
    ff("-i", src, "-vn", "-map_metadata", "-1", "-af", "volume=%.2fdB,alimiter=limit=0.89:level=0" % gain, "-ar", "44100", "-ac", "2",
       "-c:a", "libvorbis", "-q:a", "1", TMP + "/music/%s.ogg" % name)

def shot(item):
    out, src = item
    trim = "silenceremove=start_periods=1:start_threshold=-50dB,areverse,silenceremove=start_periods=1:start_threshold=-55dB,areverse"
    m = "aresample=44100,pan=mono|c0=.5*c0+.5*c1," if channels(src) > 1 else "aresample=44100,"
    log = ff("-i", src, "-af", m + trim + ",volumedetect", "-f", "null", "-").stderr
    mean = float(log.split("mean_volume: ")[1].split()[0]); peak = float(log.split("max_volume: ")[1].split()[0])
    gain = min(-20.0 - mean, -3.0 - peak)
    if "/x_scream" in out: trim += ",lowpass=f=1600" # far away, behind walls
    ff("-i", src, "-map_metadata", "-1", "-af", m + trim + ",volume=%.2fdB,afade=t=in:d=0.005,areverse,afade=t=in:d=0.05,areverse" % gain,
       "-t", "7", "-c:a", "libvorbis", "-q:a", "2", out)

def channels(src):
    return int(subprocess.run(["ffprobe", "-v", "error", "-select_streams", "a:0", "-show_entries", "stream=channels", "-of", "csv=p=0", src],
        capture_output=True, text=True).stdout.strip().strip(","))

os.makedirs(TMP + "/amb"); os.makedirs(TMP + "/sfx"); os.makedirs(TMP + "/music")
jobs = [("%s/sfx/%s.%d.ogg" % (TMP, n, i), s) for n, l in SHOTS.items() for i, s in enumerate(l)]
with ThreadPoolExecutor(8) as ex:
    list(ex.map(bed, BEDS.items())); list(ex.map(shot, jobs)); list(ex.map(music, MUSIC.items()))
out = os.path.join(ROOT, "update", "ambience-%s.zip" % N)
with zipfile.ZipFile(out, "w", zipfile.ZIP_STORED) as z:
    for d in ("amb", "sfx", "music"):
        for f in sorted(os.listdir(os.path.join(TMP, d))):
            z.writestr(zipfile.ZipInfo(d + "/" + f, (2026, 1, 1, 0, 0, 0)), open(os.path.join(TMP, d, f), "rb").read())
    z.writestr(zipfile.ZipInfo("CREDITS.md", (2026, 1, 1, 0, 0, 0)), open(os.path.join(ROOT, "AUDIO_CREDITS.md"), "rb").read())
print(out, os.path.getsize(out), hashlib.sha256(open(out, "rb").read()).hexdigest())

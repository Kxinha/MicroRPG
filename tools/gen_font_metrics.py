#!/usr/bin/env python3
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later

"""Makes src/game/font_metrics.h from the two fonts in assets/fonts (needs fontTools).

Godot shapes text with HarfBuzz: every letter moves by its exact advance plus the GPOS kerning
of the pair. raylib cuts each advance down to a whole pixel and knows no GPOS kerning for
Source Sans 3 (its pairs sit in extension lookups), so its lines came out about 2% narrower
than Godot's and wrapped at other words. This table gives ui.cpp the same numbers HarfBuzz uses.

    python3 tools/gen_font_metrics.py
"""
import os
import sys

from fontTools.ttLib import TTFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONTS = ["assets/fonts/SourceSans3-Semibold.ttf", "assets/fonts/Cinzel-Bold.ttf"]  # ui.cpp Face order
OUT = os.path.join(ROOT, "src/game/font_metrics.h")
# the letters the game draws (ui.cpp loads its atlases with this list)
CPS = list(range(32, 127)) + list(range(160, 256)) + [0x2013, 0x2014, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026,
                                                      0x2190, 0x2191, 0x2192, 0x2193, 0x25B6, 0x2605]


def kern_lookups(gpos):
    """lookup indices of the 'kern' feature, for the Latin script when the font has it (HarfBuzz's pick)"""
    recs = {sr.ScriptTag: sr.Script for sr in gpos.ScriptList.ScriptRecord}
    script = recs.get("latn") or recs.get("DFLT")
    if script is None or script.DefaultLangSys is None:
        return []
    out = set()
    for fi in script.DefaultLangSys.FeatureIndex:
        fr = gpos.FeatureList.FeatureRecord[fi]
        if fr.FeatureTag == "kern":
            out.update(fr.Feature.LookupListIndex)
    return sorted(out)


def x_adv(v):
    return int(getattr(v, "XAdvance", 0) or 0) if v is not None else 0


def pair_value(st, a, b):
    """kerning of a then b in one PairPos subtable; None when the subtable does not apply (HarfBuzz tries the next)"""
    cov = st.Coverage.glyphs
    if a not in cov:
        return None
    if st.Format == 1:
        for pvr in st.PairSet[cov.index(a)].PairValueRecord:
            if pvr.SecondGlyph == b:
                return x_adv(pvr.Value1) + x_adv(getattr(pvr, "Value2", None))
        return None
    c1 = st.ClassDef1.classDefs.get(a, 0) if st.ClassDef1 else 0
    c2 = st.ClassDef2.classDefs.get(b, 0) if st.ClassDef2 else 0
    rec = st.Class1Record[c1].Class2Record[c2]
    return x_adv(rec.Value1) + x_adv(getattr(rec, "Value2", None))


def face(path):
    f = TTFont(os.path.join(ROOT, path))
    upm = f["head"].unitsPerEm
    asc, desc = f["hhea"].ascent, -f["hhea"].descent
    cmap = f.getBestCmap()
    hmtx = f["hmtx"].metrics
    q = cmap.get(ord("?"))
    names = [cmap.get(cp, q) for cp in CPS]  # a letter the font lacks is drawn (and spaced) as '?'
    adv = [hmtx[n][0] for n in names]
    subs = []  # the PairPos subtables of each kern lookup, extension lookups unwrapped
    if "GPOS" in f:
        gpos = f["GPOS"].table
        for li in kern_lookups(gpos):
            lk = gpos.LookupList.Lookup[li]
            sts = [s.ExtSubTable if lk.LookupType == 9 else s for s in lk.SubTable]
            subs.append([s for s in sts if s.LookupType == 2])
    pairs = []
    for i, a in enumerate(names):
        for j, b in enumerate(names):
            v = 0
            for sts in subs:  # every lookup adds its value, inside one lookup the first subtable that applies wins
                for st in sts:
                    r = pair_value(st, a, b)
                    if r is not None:
                        v += r
                        break
            if v:
                pairs.append((i << 8 | j, v))
    return upm, asc, desc, adv, pairs


def main():
    faces = [face(p) for p in FONTS]
    lines = ["// Made by tools/gen_font_metrics.py from assets/fonts (fontTools). Do not edit.",
             "// Advance widths and GPOS kerning (font units) of the letters the game draws, so lines are spaced",
             "// like Godot's HarfBuzz text and not like raylib's whole pixel advances.",
             "#pragma once", "",
             "constexpr int FONT_CP_N = %d;" % len(CPS),
             "constexpr int FONT_CPS[FONT_CP_N] = {%s};" % ", ".join(str(c) for c in CPS),
             "struct FontKern { unsigned short key; short v; }; // key = first << 8 | second (indices into FONT_CPS)",
             "struct FontFace { int upm, asc, desc; short adv[FONT_CP_N]; const FontKern* kern; int kern_n; };", ""]
    for k, (upm, asc, desc, adv, pairs) in enumerate(faces):
        lines.append("constexpr FontKern FONT_KERN_%d[] = {" % k)
        row = []
        for key, v in pairs:
            row.append("{%d, %d}" % (key, v))
            if len(row) == 12:
                lines.append("    " + ", ".join(row) + ",")
                row = []
        if row:
            lines.append("    " + ", ".join(row) + ",")
        if not pairs:
            lines.append("    {0, 0},")
        lines.append("};")
    lines.append("constexpr FontFace FONT_FACES[2] = {")
    for k, (upm, asc, desc, adv, pairs) in enumerate(faces):
        lines.append("    {%d, %d, %d, {%s}, FONT_KERN_%d, %d}," % (upm, asc, desc, ", ".join(str(a) for a in adv), k, len(pairs)))
    lines.append("};")
    open(OUT, "w").write("\n".join(lines) + "\n")
    for p, fc in zip(FONTS, faces):
        print("%s: %d kerning pairs" % (p, len(fc[4])), file=sys.stderr)


if __name__ == "__main__":
    main()

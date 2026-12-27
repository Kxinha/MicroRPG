#!/usr/bin/env python3
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later

"""Writes src/core/items_data.cpp (item names and powers) from the Godot items.gd.
   tools/gen_items_data.py ~/Projects/micro-rpg/items.gd"""
import re, sys, os
src = open(sys.argv[1]).read()
names = dict(re.findall(r'^\t"(\w+)": \[((?:"[^"]*", ){7}"[^"]*")\],?$', src[src.index('const NAMES'):src.index('const FIRST_POWER')], re.M))
pw = re.findall(r'^\t"(\w+)": \["([^"]+)", "([^"]+)", \[([\d, ]+)\]\]', src[src.index('const POWERS'):src.index('const FIRST_FLOOR')], re.M)
kinds = re.findall(r'"(\w+)"', src[src.index('const KINDS'):src.index('const GROUPS')])
out = ['// Made from the Godot items.gd by tools/gen_items_data.py, do not edit by hand.', '#include "items.h"', '',
       'namespace items_data {', 'const KindNames NAMES[] = {']
for k in kinds: out.append('    {"%s", {%s}},' % (k, names[k]))
out.append('};\nconst PowerDef POWERS[] = {')
for k, n, t, v in pw:
    vals = [x.strip() for x in v.split(',')]
    out.append('    {"%s", "%s", "%s", {%s}, %d},' % (k, n, t, ', '.join(vals), len(vals)))
out.append('};\nconst int NAMES_N = (int)(sizeof(NAMES) / sizeof(NAMES[0]));\nconst int POWERS_N = (int)(sizeof(POWERS) / sizeof(POWERS[0]));\n} // namespace items_data')
dst = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src/core/items_data.cpp')
open(dst, 'w').write('\n'.join(out) + '\n')
print(f'{len(kinds)} kinds, {len(pw)} powers -> {dst}')

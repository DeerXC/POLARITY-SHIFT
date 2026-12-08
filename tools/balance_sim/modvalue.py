#!/usr/bin/env python3
# modvalue.py <sim binary> <skill> <runs per build> [boss 0|1] [extra sim options...]
#
# What one module is worth on its own: every single-module build (--draft none --mods X) against the build without modules, with the same seeds.
# The runs are PAIRED: run k of every build has the same seed, so each module is compared with the baseline seed by seed (common random numbers),
# and the confidence intervals are those of the paired differences.
#
#   progress  how far a run got, 0..9: the waves cleared (0..5), + the boss phase reached (1..3) when it got to the boss, + 1 for a clear.
#             Without picks a run rarely clears, so the clear rate alone says little; the progress separates the modules.
#   *         the 95 % interval of the difference does not contain 0
#
# The module names are read from src/rogue/ModuleDefs.h, in the order of the enum (the ids of --mods), so the list cannot fall out of step with the game.
# One module on its own leaves out the synergies and the level-2 upgrades, and the bot plays the beam and the white bullets in its own way
# (README.md: "What the bots are"): compare modules with this, do not read it as the value of a module for a person.
import math
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

if len(sys.argv) < 4:
    sys.exit(__doc__ or 'usage: modvalue.py <sim binary> <skill> <runs per build> [boss 0|1] [extra sim options...]')
BIN, SKILL, RUNS = os.path.abspath(sys.argv[1]), sys.argv[2], int(sys.argv[3])
BOSS = sys.argv[4] if len(sys.argv) > 4 else '1'
EXTRA = sys.argv[5:]
CHUNKS = 8  # the runs of a build are split into CHUNKS seeds that run in parallel; every build uses the same CHUNKS seeds


def module_names():
    here = os.path.dirname(os.path.abspath(__file__))
    text = open(os.path.join(here, '..', '..', 'src', 'rogue', 'ModuleDefs.h'), encoding='utf-8').read()
    body = re.search(r'enum class Id\s*\{(.*?)Count', text, re.S).group(1)
    return [re.match(r'\s*(\w+)', line).group(1) for line in body.split('\n') if re.match(r'\s*\w+,', line)]


def run(job):
    build, mods, seed = job
    with tempfile.TemporaryDirectory() as d:  # (the simulator writes config.ini and logs where it runs)
        cmd = [BIN, '--runs', str(RUNS // CHUNKS), '--seed', str(seed), '--skill', SKILL, '--unlock', 'all', '--draft', 'none', '--boss', BOSS]
        cmd += (['--mods', mods] if mods else []) + EXTRA
        out = subprocess.run(cmd, cwd=d, capture_output=True, text=True).stdout
    rows = []
    for line in out.split('\n'):
        r = line.split(',')
        if len(r) < 9:
            continue
        won, wave, phase, hits = int(r[2] == '1'), int(r[3]), int(r[4]), int(r[7])
        rows.append((seed, len(rows), won, (wave - 1) + (phase if wave >= 6 else 0) + won, hits))
    return build, rows


def paired(xs, base):
    diffs = [x - b for x, b in zip(xs, base)]
    n = len(diffs)
    mean = sum(diffs) / n
    sd = math.sqrt(sum((d - mean) ** 2 for d in diffs) / (n - 1)) if n > 1 else 0.0
    return mean, 1.96 * sd / math.sqrt(n)


names = module_names()
builds = [('(none)', '')] + [(name, str(i)) for i, name in enumerate(names)]
jobs = [(name, mods, seed) for name, mods in builds for seed in range(1, CHUNKS + 1)]
results = {}
with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex:
    for build, rows in ex.map(run, jobs):
        results.setdefault(build, []).extend(rows)
for build in results:
    results[build].sort()  # (seed, run): the same order in every build, so index k is the same seed everywhere

base = results['(none)']
n = len(base)
print(f'{SKILL} bot, {n} paired runs per build, boss={BOSS}')
print(f'baseline (no module): clear {sum(r[2] for r in base) / n:.1%}, progress {sum(r[3] for r in base) / n:.2f} / 9, hits {sum(r[4] for r in base) / n:.1f}')
print(f'{"module":12s} {"clear":>6s} {"d clear (95%)":>16s} {"d progress (95%)":>18s} {"hits":>6s}')
lines = []
for name, _ in builds[1:]:
    rows = results[name][:n]
    dc, cc = paired([r[2] for r in rows], [r[2] for r in base])
    dp, cp = paired([r[3] for r in rows], [r[3] for r in base])
    lines.append((dp, f'{name:12s} {sum(r[2] for r in rows) / len(rows):6.1%} {dc:+7.1%} +-{cc:5.1%} {dp:+8.2f} +-{cp:4.2f} {"*" if abs(dp) > cp else " "} {sum(r[4] for r in rows) / len(rows):6.1f}'))
for _, line in sorted(lines, reverse=True):
    print(line)

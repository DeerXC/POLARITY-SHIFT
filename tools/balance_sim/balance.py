#!/usr/bin/env python3
"""
balance.py - everything that is measured with the simulator (needs Python 3.9, make and g++; on Windows MSYS2 with its UCRT64 g++).

  python tools/balance_sim/balance.py skills                     how far the three bots come, what rank they get
  python tools/balance_sim/balance.py modules --skill expert     what every module is worth on its own, against a run without modules
  python tools/balance_sim/balance.py damage --skill average     who takes the HP of the ship, by wave and boss phase
  python tools/balance_sim/balance.py waves --skill average      what every wave costs and how long it is (do its formations cost the same?)
  python tools/balance_sim/balance.py compare --set PLAYER_MAX_HP=140 --set RANK_S=85      this version against the same one with other numbers (Balance.h)
  python tools/balance_sim/balance.py compare --ref HEAD~1       this version against an older one (from the commit that brought RunStep on)
  python tools/balance_sim/balance.py compare --module Siphon --set SIPHON_GROW_FRAMES=60  the same for runs with one module and no picks
  python tools/balance_sim/balance.py player x64/Release/run_log.csv     the runs of a person (the log of the game) next to the bots

  --runs N        runs per bot / build (the most, where a precision is asked for)
  --precision P   modules, compare: stop when the 95 % interval of the progress is narrower than +-P (0 = play all the runs)
  --jobs N        simulators at the same time (default: all threads but four)

Comparisons are PAIRED: run k is the same seed in both builds, with the same waves and cards (sim_main.cpp), and the interval is the one of the differences.
"progress" is how far a run came, 0..9: the waves cleared (0..5) + the boss phase reached (1..3) + 1 for a clear. It says more than the clear rate, which is 0 or 1.
The simulator is built from the sources on every call (make: only what changed). Nothing is written to the project except tools/build.
"""
import argparse
import csv
import hashlib
import io
import math
import os
import re
import shutil
import statistics
import subprocess
import sys
import tarfile
import tempfile
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
BUILD = ROOT / 'tools' / 'build'
CACHE = BUILD / 'cache'
BOSS_WAVE = 6
CHUNK = 50  # runs per process: short enough that the threads finish together
SKILLS = ('novice', 'average', 'expert')


# ---------------------------------------------------------------- build
def build(root, name):
    """The simulator of the project copy `root`, optimised; returns the program."""
    out = BUILD / name
    options = ['-C', 'tools', 'sim', f'-j{os.cpu_count() or 4}', f'BUILD={out.as_posix()}', 'CXXFLAGS=-std=c++20 -O2 -w']
    env = dict(os.environ)
    make = shutil.which('make')
    if os.name == 'nt':
        msys = Path(os.environ.get('MSYS2_ROOT', 'C:/msys64'))
        if not (msys / 'usr/bin/make.exe').exists():
            sys.exit(f'{msys} has no make: install MSYS2 (make and the UCRT64 g++), or set MSYS2_ROOT')
        make = str(msys / 'usr/bin/make.exe')
        env['PATH'] = os.pathsep.join([str(msys / 'ucrt64/bin'), str(msys / 'usr/bin'), env['PATH']])
        options.append('LDFLAGS=-static')
    if not make:
        sys.exit('make is not installed')
    r = subprocess.run([make] + options, cwd=root, env=env, capture_output=True, text=True, errors='replace')
    program = out / ('sim.exe' if os.name == 'nt' else 'sim')
    if r.returncode != 0 or not program.exists():
        sys.exit('the build failed:\n' + (r.stdout + r.stderr)[-3000:])
    return program


def other_version(args, folder):
    """A copy of the project with another version of src/: --ref and / or --set. An older version is played by its own simulator
    (the bot and the columns that are compared have to be the same: check git diff of sim_bot.h when the numbers surprise you)."""
    copy = Path(folder) / 'project'
    if args.ref:
        archive = subprocess.run(['git', 'archive', args.ref, 'src', 'tools'], cwd=ROOT, capture_output=True)
        if archive.returncode != 0:
            sys.exit(archive.stderr.decode(errors='replace'))
        with tarfile.open(fileobj=io.BytesIO(archive.stdout)) as tar:
            tar.extractall(copy, filter='data') if hasattr(tarfile, 'data_filter') else tar.extractall(copy)
        if not (copy / 'src/game/RunStep.cpp').exists():
            sys.exit(f'{args.ref} is older than game/RunStep: its simulator speaks another language')
    else:
        shutil.copytree(ROOT / 'src', copy / 'src')
        shutil.copytree(ROOT / 'tools', copy / 'tools', ignore=shutil.ignore_patterns('build', 'audio', 'fonts', '__pycache__'))
    header = copy / 'src/rogue/Balance.h'
    text = header.read_text(encoding='utf-8')
    for change in args.set or []:
        name, _, value = change.partition('=')
        pattern = re.compile(r'(constexpr \w+ ' + re.escape(name) + r'(?:\[\d+\])? = )([^;]+)(;)')
        if not value or len(pattern.findall(text)) != 1:
            sys.exit(f'--set {change}: Balance.h has no constant {name}')
        text = pattern.sub(lambda m: m[1] + value + m[3], text)
    header.write_text(text, encoding='utf-8')
    return copy


# ---------------------------------------------------------------- run
class Simulator:
    def __init__(self, program, jobs):
        self.program = program
        self.key = hashlib.sha256(program.read_bytes()).hexdigest()[:16]
        self.pool = ThreadPoolExecutor(jobs)

    def _chunk(self, options, first, runs):
        """One process. A run depends on the program and the options only, so a chunk that was played before is read from the cache."""
        cmd = ['--first', str(first), '--runs', str(runs)] + options
        name = hashlib.sha256('\0'.join([self.key] + cmd).encode()).hexdigest()[:32]
        cached = CACHE / name
        if not cached.exists():
            CACHE.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory() as folder:
                r = subprocess.run([str(self.program)] + cmd + ['--detail', 'detail.csv'], cwd=folder, capture_output=True, text=True)
                if r.returncode != 0:
                    raise RuntimeError(f'the simulator failed ({r.returncode}): {" ".join(cmd)}\n{r.stderr}')
                text = r.stdout + '#detail\n' + (Path(folder) / 'detail.csv').read_text()
                part = Path(folder) / 'part'
                part.write_text(text)
                partial = CACHE / f'{name}.{os.getpid()}'
                shutil.copy(part, partial)
                os.replace(partial, cached)  # (a call that is stopped never leaves half a file under the real name)
        table, detail = cached.read_text().split('#detail\n')
        rows = [{k: int(v) for k, v in row.items()} for row in csv.DictReader(io.StringIO(table))]
        if len(rows) != runs:
            raise RuntimeError(f'{len(rows)} runs came back, not {runs}')
        for row in rows:
            row['progress'] = row['wave'] - 1 + row['phase'] + (row['result'] == 1 and row['phase'] > 0)
        return rows, [line.split(',') for line in detail.splitlines()]

    def start(self, options, first, runs):
        return [self.pool.submit(self._chunk, options, at, min(CHUNK, first + runs - at)) for at in range(first, first + runs, CHUNK)]

    @staticmethod
    def collect(futures):
        rows, detail = [], []
        for f in futures:
            r, d = f.result()
            rows += r
            detail += d
        return rows, detail


# ---------------------------------------------------------------- statistics
def mean(xs):
    xs = list(xs)
    return sum(xs) / len(xs) if xs else 0.0


def paired(a, b):
    """The mean of a - b, half of its 95 % interval, and the p value (normal: the samples are hundreds of runs)."""
    d = [x - y for x, y in zip(a, b)]
    m, sd = mean(d), statistics.stdev(d) if len(d) > 1 else 0.0
    se = sd / math.sqrt(len(d))
    return m, 1.96 * se, (math.erfc(abs(m) / se / math.sqrt(2)) if se > 0 else 1.0)


def wilson(k, n):
    """The 95 % interval of a rate (right near 0 % and 100 % too, where +- is not)."""
    if n == 0:
        return 0.0, 1.0
    z = 1.96
    p, q = k / n, 1 + z * z / n
    c, w = (p + z * z / (2 * n)) / q, z * math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / q
    return max(0.0, c - w), min(1.0, c + w)


def holm(ps):
    """Which of several p values stand at 5 % for the whole table: of 20 modules that do nothing, one would get a star by luck otherwise."""
    order, ok = sorted(range(len(ps)), key=lambda i: ps[i]), [False] * len(ps)
    for rank, i in enumerate(order):
        if ps[i] > 0.05 / (len(ps) - rank):
            break
        ok[i] = True
    return ok


def limits():
    text = (ROOT / 'src/rogue/Balance.h').read_text(encoding='utf-8')
    return [(c, int(re.search(rf'RANK_{c} = (\d+)', text)[1])) for c in 'SAB']


def ranks(rows):
    count = defaultdict(int)
    for r in rows:
        count[next((c for c, low in limits_cache if r['rank_points'] >= low), 'C')] += 1
    return '/'.join(f'{100 * count[c] / max(1, len(rows)):.0f}' for c in 'SABC')


limits_cache = limits()


def summary(rows):
    n = len(rows)
    clears = [r for r in rows if r['result'] == 1]
    boss = [r for r in rows if r['boss_frames'] > 0]
    low, high = wilson(len(clears), n)
    died = [sum(r['result'] == 0 and r['wave'] == w for r in rows) for w in range(1, BOSS_WAVE + 1)]
    return (f'{n:5d}  {len(clears) / n:6.1%} ({low:4.0%}-{high:4.0%})  {mean(r["progress"] for r in rows):5.2f}  {mean(r["hits"] for r in rows):5.1f}  '
            f'{mean(r["perfect"] for r in rows):5.1f}  {mean(r["frames"] for r in rows) / 3600:4.1f}  {mean(r["boss_frames"] for r in boss) / 60:5.0f}  '
            f'{mean(r["rival_damage"] for r in rows):5.1f}  {ranks(clears):>12s}  {"/".join(map(str, died))}')


SUMMARY_HEAD = f'{"":9s} {"runs":>5s}  {"clear (95%)":>17s}  {"prog.":>5s}  {"hits":>5s}  {"perf.":>5s}  {"min":>4s}  {"boss s":>5s} {"rival":>5s}  {"S/A/B/C %":>12s}  died in wave 1..5/boss'


# ---------------------------------------------------------------- commands
def base_options(args, skill, draft='random', mods=''):
    return ['--skill', skill, '--unlock', args.unlock, '--draft', draft, '--boss', str(args.boss), '--seed', str(args.seed)] + (['--mods', mods] if mods else [])


def skills(args, sim):
    runs = args.runs or 1000
    jobs = {s: sim.start(base_options(args, s), 0, runs) for s in args.skill or SKILLS}
    print(SUMMARY_HEAD)
    for s, futures in jobs.items():
        print(f'{s:9s} {summary(sim.collect(futures)[0])}', flush=True)
    print('rival = HP lost to the mini boss; ranks: of the cleared runs')


def module_names():
    text = (ROOT / 'src/rogue/ModuleDefs.h').read_text(encoding='utf-8')
    return re.findall(r'^\s*(\w+),', re.search(r'enum class Id\s*\{(.*?)Count', text, re.S)[1], re.M)


def modules(args, sim):
    names = module_names()
    most = args.runs or 2000
    for skill in args.skill or ['average']:
        rows = {name: [] for name in ['(none)'] + names}
        active, played = set(names), 0
        while active and played < most:
            batch = min(400, most - played)
            wanted = {name: sim.start(base_options(args, skill, 'none', '' if name == '(none)' else str(names.index(name))), played, batch) for name in rows
                      if name in active or name == '(none)'}
            for name, futures in wanted.items():
                rows[name] += sim.collect(futures)[0]
            played += batch
            # (a build stops when its interval is narrow enough, never because its result looks good: that would bend the numbers)
            for name in list(active):
                if args.precision and paired([r['progress'] for r in rows[name]], [r['progress'] for r in rows['(none)']])[1] <= args.precision:
                    active.discard(name)
        base = rows['(none)']
        print(f'{skill} bot; without a module: {mean(r["progress"] for r in base):.2f} of 9, {mean(r["result"] == 1 for r in base):.1%} clear, {mean(r["hits"] for r in base):.1f} hits')
        print(f'{"module":12s} {"runs":>5s}  {"progress (95%)":>15s}    {"clear (95%)":>17s}  {"hits":>6s}')
        table = []
        for name in names:
            own, ref = rows[name], base[:len(rows[name])]
            table.append((name, len(own), paired([r['progress'] for r in own], [r['progress'] for r in ref]), paired([r['result'] == 1 for r in own], [r['result'] == 1 for r in ref]),
                          mean(r['hits'] for r in own) - mean(r['hits'] for r in ref)))
        sure = holm([t[2][2] for t in table])
        for (name, n, p, c, hits), star in sorted(zip(table, sure), key=lambda t: -t[0][2][0]):
            print(f'{name:12s} {n:5d}  {p[0]:+6.2f} +-{p[1]:5.2f}  {"*" if star else " "} {c[0]:+8.1%} +-{c[1]:6.1%}  {hits:+6.1f}')
        print('* = not 0, at 5 % for the whole table (Holm)\n')


def damage(args, sim):
    runs = args.runs or 1000
    for skill in args.skill or ['average']:
        rows, detail = sim.collect(sim.start(base_options(args, skill), 0, runs))
        hp, hits = defaultdict(int), defaultdict(int)
        for d in detail:
            if d[0] == 'hurt':
                key = (f'boss {d[3]}' if d[2] == str(BOSS_WAVE) else f'wave {d[2]}', d[4])
                hits[key] += int(d[5])
                hp[key] += int(d[6])
        total = sum(hp.values()) or 1
        print(f'{skill} bot, {len(rows)} runs: {total / len(rows):.0f} HP lost in a run')
        by_stage = defaultdict(int)
        for (stage, _), v in hp.items():
            by_stage[stage] += v
        print('  ' + ', '.join(f'{s} {v / total:.0%}' for s, v in sorted(by_stage.items(), key=lambda t: (t[0][0] == 'b', t[0]))))
        for (stage, source), v in sorted(hp.items(), key=lambda t: -t[1])[:args.top]:
            print(f'  {stage}  {source:26s} {v / len(rows):6.2f} HP a run  {v / total:5.1%}  {hits[stage, source] / len(rows):5.2f} hits')
        print()


def waves(args, sim):
    """The formations are drawn by chance, so the runs that met one are a fair sample: no pairs are needed."""
    runs = args.runs or 3000
    for skill in args.skill or ['average', 'expert']:
        rows, detail = sim.collect(sim.start(base_options(args, skill), 0, runs))
        lost = defaultdict(int)
        clears = [r['frames'] / 3600 for r in rows if r['boss_frames'] and r['result'] == 1]
        for d in detail:
            if d[0] == 'hurt':
                lost[int(d[1]), int(d[2])] += int(d[6])
        if clears:
            print(f'{skill} bot: a run that is cleared takes {mean(clears):.1f} minutes')
        print(f'{skill} bot, {len(rows)} runs\n{"wave":>4s} {"form.":>5s} {"runs":>5s}  {"HP lost (95%)":>14s}  {"died in it":>10s}  {"seconds":>7s}')
        for wave in range(1, BOSS_WAVE):
            for form in sorted({r.get(f'formation_{wave}', 1) for r in rows} - {0}):  # (waves 1 and 5 have one)
                own = [r for r in rows if r['wave'] >= wave and r.get(f'formation_{wave}', 1) == form]
                hp = [lost[r['run'], wave] for r in own]
                through = [(r[f'start_{wave + 1}'] - r.get(f'start_{wave}', 0)) / 60 for r in own if r[f'start_{wave + 1}'] > 0]
                died = sum(r['result'] == 0 and r['wave'] == wave for r in own) / len(own)
                print(f'{wave:4d} {form:5d} {len(own):5d}  {mean(hp):6.1f} +-{1.96 * statistics.stdev(hp) / math.sqrt(len(hp)):4.1f}  {died:10.1%}  {mean(through):7.1f}')
        print()


def compare(args, sim):
    if not args.ref and not args.set:
        sys.exit('compare: say with what (--ref COMMIT and / or --set NAME=VALUE)')
    most = args.runs or 2000
    with tempfile.TemporaryDirectory(prefix='balance_') as folder:
        copy = other_version(args, folder)
        # (the objects of the copy go into a folder of their own: they are newer than the sources of the project)
        shutil.rmtree(BUILD / 'other', ignore_errors=True)
        other = Simulator(build(copy, 'other'), args.jobs)
    print(f'other version ({" ".join(filter(None, [args.ref] + (args.set or [])))}) minus this one')
    print(f'{"":9s} {"runs":>5s} {"progress":>9s}  {"change (95%)":>14s}    {"clear":>6s}  {"change (95%)":>16s}  {"hits":>6s}  {"boss s":>6s}  pairing')
    for skill in args.skill or SKILLS:
        options = base_options(args, skill, 'none', str(module_names().index(args.module))) if args.module else base_options(args, skill)
        here, there, played = [], [], 0
        while played < most:
            batch = min(400, most - played)
            a, b = sim.start(options, played, batch), other.start(options, played, batch)
            here += sim.collect(a)[0]
            there += other.collect(b)[0]
            played += batch
            p = paired([r['progress'] for r in there], [r['progress'] for r in here])
            if args.precision and p[1] <= args.precision:
                break
        c = paired([r['result'] == 1 for r in there], [r['result'] == 1 for r in here])
        x, y = [r['progress'] for r in here], [r['progress'] for r in there]
        unpaired = 1.96 * math.sqrt((statistics.variance(x) + statistics.variance(y)) / len(x))
        gain = (unpaired / p[1]) ** 2 if p[1] > 0 else float('inf')
        seconds = [mean(r['boss_frames'] for r in v if r['boss_frames']) / 60 for v in (here, there)]
        print(f'{skill:9s} {len(here):5d} {mean(x):9.2f}  {p[0]:+6.2f} +-{p[1]:5.2f}  {"*" if p[2] < 0.05 else " "} {mean(r["result"] == 1 for r in here):6.1%}  {c[0]:+7.1%} +-{c[1]:6.1%}  '
              f'{mean(r["hits"] for r in there) - mean(r["hits"] for r in here):+6.1f}  {seconds[1] - seconds[0]:+6.1f}  worth x{gain:.1f} runs', flush=True)


def player(args, sim):
    runs = defaultdict(list)
    with open(args.log, encoding='utf-8', errors='replace', newline='') as f:
        for row in csv.DictReader(f):
            if row.get('run_id'):
                runs[row['run_id']].append(row)
    print(f'{"run":>11s}  {"end":>7s}  {"min":>4s}  {"hits":>4s}  {"/min":>4s}  {"perf.":>5s}  {"boss s":>6s}')
    clears = []
    for key, rows in runs.items():
        events = [r['event'] for r in rows]
        last = rows[-1]
        seconds = float(last['run_seconds'])
        if 'practice_start' in events or seconds < 60:
            continue
        at = {r['event']: float(r['run_seconds']) for r in reversed(rows)}
        boss = (at.get('boss_clear', seconds) - at['boss_start']) if 'boss_start' in at else 0
        cleared = 'boss_clear' in at
        print(f'{key:>11s}  {"clear" if cleared else "wave " + last["wave"]:>7s}  {seconds / 60:4.1f}  {last["hits"]:>4s}  {int(last["hits"]) / seconds * 60:4.1f}  {events.count("perfect"):5d}  {boss:6.0f}')
        if cleared:
            clears.append((seconds / 60, int(last['hits']), boss))
    print(f'\ncleared runs: {len(clears)} of this player, and of the bots:')
    print(f'{"":9s} {"min":>5s} {"hits":>5s} {"boss s":>6s}   (medians)')
    med = lambda xs: statistics.median(xs) if xs else float('nan')
    print(f'{"player":9s} {med([c[0] for c in clears]):5.1f} {med([c[1] for c in clears]):5.0f} {med([c[2] for c in clears]):6.0f}')
    jobs = {s: sim.start(base_options(args, s), 0, args.runs or 500) for s in SKILLS}
    for s, futures in jobs.items():
        won = [r for r in sim.collect(futures)[0] if r['result'] == 1]
        print(f'{s:9s} {med([r["frames"] / 3600 for r in won]):5.1f} {med([r["hits"] for r in won]):5.0f} {med([r["boss_frames"] / 60 for r in won]):6.0f}   {len(won)} clears')


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('command', choices=['skills', 'modules', 'damage', 'waves', 'compare', 'player'])
    p.add_argument('log', nargs='?', default=str(ROOT / 'x64/Release/run_log.csv'), help='player: the run_log.csv')
    p.add_argument('--skill', action='append', choices=SKILLS, help='may be given more than once')
    p.add_argument('--runs', type=int)
    p.add_argument('--precision', type=float, default=0.10)
    p.add_argument('--seed', type=int, default=1)
    p.add_argument('--boss', type=int, choices=(0, 1), default=1)
    p.add_argument('--unlock', choices=('all', 'start'), default='all')
    p.add_argument('--top', type=int, default=20)
    p.add_argument('--set', action='append', metavar='NAME=VALUE')
    p.add_argument('--ref', metavar='COMMIT')
    p.add_argument('--module', metavar='NAME', help='compare: every run has this module and picks no other (Siphon, Twin ...)')
    p.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 4) - 4))
    args = p.parse_args()
    if args.runs is not None and args.runs < 2:
        p.error('--runs: at least 2')
    if args.module and args.module not in module_names():
        p.error(f'--module: one of {", ".join(module_names())}')
    globals()[args.command](args, Simulator(build(ROOT, 'fast'), args.jobs))


if __name__ == '__main__':
    main()

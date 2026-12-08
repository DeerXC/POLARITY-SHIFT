# Balance report: what each module is worth (December 2026)

Measured with the headless simulator (`tools/balance_sim`), which runs the real game logic with a bot at the keys.
Reproduce with `python tools/balance_sim/modvalue.py tools/build/sim average 1000` (and `expert 500`).

## Method

- **One module, no picks.** Each run starts with exactly one module (`--draft none --mods X`); the baseline starts with none. Nothing is picked or upgraded
  during the run, so the number is the worth of that module alone, without synergies or level 2.
- **Paired seeds.** Run *k* of every build uses the same seed, so each module is compared with the baseline seed by seed.
- **Progress, not only clears.** Without picks almost no run clears, so the measure is how far a run gets, 0..9: waves cleared (0..5), + boss phase reached
  (1..3), + 1 for a clear. Intervals are 95 % intervals of the paired difference.

## Results

Baseline (no module): average bot 3.27 / 9 (dies around wave 4), expert bot 5.22 / 9 (reaches the boss).

| module | type | Δ progress, average bot (1000 runs) | Δ progress, expert bot (500 runs) |
|---|---|---|---|
| BACKUP CORE | survive | **+0.95** ± 0.06 | **+1.99** ± 0.15 |
| ECHO | absorb | **+0.83** ± 0.07 | **+2.02** ± 0.14 |
| EMBER | break | +0.53 ± 0.06 | +1.17 ± 0.18 |
| AFTERGLOW | break | +0.45 ± 0.06 | +0.99 ± 0.18 |
| DEFLECT | absorb | +0.43 ± 0.05 | +0.61 ± 0.18 |
| MOMENTUM | absorb | +0.40 ± 0.05 | +1.31 ± 0.18 |
| FOCUS | break | +0.24 ± 0.05 | +0.63 ± 0.19 |
| MEND | survive | +0.19 ± 0.06 | +1.45 ± 0.18 |
| PULSE | survive | +0.19 ± 0.05 | +0.82 ± 0.19 |
| BREACH | break | +0.14 ± 0.05 | +0.63 ± 0.18 |
| BACKWATER | survive | +0.13 ± 0.06 | +0.28 ± 0.18 |
| AEGIS | survive | +0.12 ± 0.05 | +1.50 ± 0.18 |
| SIPHON | absorb | +0.09 ± 0.05 | +0.49 ± 0.18 |
| OVERFLOW | absorb | +0.05 ± 0.06 | +0.45 ± 0.18 |
| TWIN | break | +0.05 ± 0.05 (n.s.) | +0.09 ± 0.17 (n.s.) |

## Reading

- **Too strong on their own:** ECHO and BACKUP CORE are first for both bots, about twice the next card. ECHO is a damage card that also keeps the ship alive
  (it clears enemies before they fire); BACKUP CORE is a second life.
- **Too weak:** TWIN does nothing measurable for either bot; OVERFLOW, SIPHON and BACKWATER are near the bottom for both.
- **Skill-dependent:** AEGIS and MEND are weak for the average bot and strong for the expert (a shield and a repair pay off for a ship that is rarely hit).
- **Bot limits** (see `tools/balance_sim/README.md`): the bot fires TWIN's half beam by a fixed rule and dodges white bullets very well, so TWIN and
  DEFLECT may be worth more to a person. The low places of OVERFLOW, SIPHON and BACKWATER do not depend on those rules.

## An earlier mistake this replaces

A first look used the runs with random picks and compared "clear rate when the module was owned". That table put MEND and BACKWATER near the top. It was
wrong: a long run owns more modules, so every module that tends to be picked late looks good. The controlled measurement above puts BACKWATER near the bottom.

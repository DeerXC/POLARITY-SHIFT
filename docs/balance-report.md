# Balance report: what each module is worth (December 2026)

Measured with the headless simulator (`tools/balance_sim`), which runs the real game logic with a bot at the keys.
Reproduce with `python tools/balance_sim/balance.py modules --skill average --skill expert` (the numbers of this report up to December 23 come from the tool before that one:
see the last section).

## Method

- **One module, no picks.** Each run starts with exactly one module (`--draft none --mods X`); the baseline starts with none. Nothing is picked
  during the run, so the number is the worth of that module alone, without synergies.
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

## December 11: the weak cards made stronger

The cards at the bottom of the table did too little to be worth a pick. Their numbers were raised (`src/rogue/Balance.h`), the card texts and the demos
follow them, and the table was measured again the same way (average bot, 1000 paired runs per build). ECHO and BACKUP CORE were left alone.

| module | change | Δ progress before | Δ progress after |
|---|---|---|---|
| MEND | waits 3 s instead of 5, 1 HP every second instead of every 1.5 s | +0.19 | **+0.56** |
| PULSE | ready every 4 s instead of 6, goes off by itself 1 s after that | +0.19 | **+0.39** |
| AEGIS | recharges every 25 absorbs instead of 40 | +0.12 | **+0.31** |
| BACKWATER | under half HP: absorb energy +50% (was +20%), beam needs 30 less (was 15), invincibility +50% (was +25%) | +0.13 | **+0.30** |
| FOCUS | +6% a hit, up to +60% (was +4%, +40%) | +0.24 | **+0.29** |
| OVERFLOW | +8% a stored bullet (was +4%), up to 15 stored (was 12): up to +120% | +0.05 | +0.16 |
| TWIN | the half beam hits for 130% (was 90%) | +0.05 | +0.16 |
| SIPHON | absorb range +120% (was +90%) | +0.09 | +0.11 |

OVERFLOW, TWIN and SIPHON stay low for the bot, which fires the half beam by a fixed rule and does not steer its net (`tools/balance_sim/README.md`);
they were not pushed further on the bot's word alone, so that they do not overshoot for a person.

## December 22: four cards that ask something of the player

Four cards were numbers the player did not feel. Each now has a rule that changes how it is played, and its numbers were tuned with paired seeds
(the tool of that time, `modvalue.py`, 800–1000 runs per build) until it sat among the other cards for both bots.

| module | now | average before → after | expert after |
|---|---|---|---|
| ECHO | the arc has the colour of the ship: half damage on enemies of the ship's own colour | +0.83 → **+0.61** | +1.80 |
| MEND | a hit leaves 25% of it on the HP bar for 2 s; every absorb in that window wins 1 HP of it back | +0.51 → **+0.53** | +1.85 |
| BACKWATER | under half HP the energy bar pays for half of every hit, 6 energy a point | +0.30 → **+0.50** | +1.52 (was +0.44) |
| OVERFLOW | the stored bullets circle the ship and a hit scatters them; +18% a stored bullet (was +8%) | +0.13 → **+0.38** | +1.96 |

For scale, the expert bot gives BACKUP CORE +2.01, AEGIS +2.10 and EMBER +1.11.

The first try at each was far off, which is why every rule was measured before it was kept: MEND at 60% of a hit, 3 s and 3 HP an absorb was +3.28,
BACKWATER paying for the whole hit at 2 energy a point (with its old +50% absorb energy) was +5.39. The average bot absorbs nearly all the time, so
any rule that pays per absorb is worth far more to it than its text suggests.

## December 22: the upgrades are gone, the elites pay boons

The pick screen used to offer an upgrade of an owned module in place of a new card. Measured with paired seeds, an upgrade was worth a median **36%** of
a new card: a number got bigger, nothing else changed, and the upgrade card was never the right pick. A first fix (level 2 counted twice for the resonance,
a level-2 twist for some cards) brought it to about half, but left a rule that players had to be told about (RESONANCE x2) and a level factor to tune for
every card. The upgrades were removed instead:

- **Every pick is a new module.** The upgrade slot, the levels, the level factors and the level-2 texts are gone.
- **A module's rule is no longer a drawback.** With the levels gone, nothing removes a cost any more, so ECHO's half damage on the ship's own colour and
  OVERFLOW's scattered store are shown as a plain rule line on the card (no red minus). AEGIS lost its MAX HP −10% and recharges after 32 absorbs instead
  of 25: +0.44 progress for the average bot and +2.08 for the expert (it was +0.31 / +2.10 with the cost; +0.56 / +2.39 without it at 25).
- **An elite that is shot down pays a boon:** a pick of three of five run-wide boosts that add up (`Mod::Boon`, `Balance::BOON_*`): HULL (max HP +8),
  CELLS (absorb energy +5%), LANCE (beam damage +8%), REPAIR (20% of the max HP), SPARE PARTS (+1 reroll). A boon is small next to a module on
  purpose: it is the reward for a risk the player took, not the build. (The first values were twice these; in the first play test they felt too strong.)
- **The wave-3 rewards** are NEW MODULE (one module), RESUPPLY (50% of the max HP repaired and a boon) and WAGER (30% of the max HP for two modules).
  `tools/balance_sim/boon_test.cpp` checks every boon, `run_report_test.cpp` every sequence of picks.

## December 22: TWIN and SIPHON play with the two colours

Both cards were near zero (TWIN +0.05 / +0.16, SIPHON +0.09 / +0.11): numbers with nothing to play. Both now ask something about the colour switch, the core of the game.

- **SIPHON, the steady net.** The absorb box grows from 1 to 2.2 times in 2 s while the ship keeps its colour, and a grown net gives up to +80% energy per
  absorb; a colour switch drops it (`SIPHON_GROW_FRAMES`, `SIPHON_ENERGY_BONUS`). A net that grew with switches would be farmed by switching all the time; this one
  grows by not switching, while the other colour still hurts. Range alone was worth almost nothing (a wider net only catches bullets that never hurt), so the
  pay-off is the energy: +0.10 with range only, +0.39 with the energy.
- **TWIN, the two-colour bar.** The bar is a red and a blue half; each colour (an absorb, a mote of a killed enemy) fills its own half, and what a full half
  cannot take spills into the other at 75% (`TWIN_SPILL`; at 0 a bot that kept one colour lost a third of its energy and TWIN was −0.20). A full half fires a
  half beam; both full fire a two-colour beam, +25%, and for 3 s the ship absorbs both colours (`TWIN_BOTH_FRAMES`). Beam damage alone could not carry the card
  (even +100% on the full beam was only +0.37): the survival of the both-colour window is what makes it worth a pick. The bot waits for the two-colour beam
  when the other half is at least half full.

| module | average bot | expert bot |
|---|---|---|
| SIPHON | +0.39 ± 0.06 | +0.87 ± 0.14 |
| TWIN | +0.50 ± 0.07 | +0.90 ± 0.13 |

Both are now in the band of the other cards for the average bot (OVERFLOW +0.43, ECHO +0.65) and below the strong ones for the expert, which neither steers
its net nor dives into the other colour during the window - a person can do both.

## December 23: the perfect switch

The switch of colour is the core of the game, and it did not matter when it was pressed. Now a switch that takes the colour of a bullet that would hit the core of the ship
within 0.2 s is **perfect** (`Balance::PERFECT_*`): the energy of two bullets, 300 points times the streak multiplier, and 16 frames of slow motion.

Measured with 1600 paired runs per bot, no modules. The "masher" is the same bot with the switch key pressed every 20 steps instead of when it is needed.

| bot | progress before | change | perfect switches a run |
|---|---|---|---|
| average | 3.28 | +0.03 ± 0.03 | 1.6 |
| expert | 5.30 | +0.08 ± 0.10 | 9.3 |
| average, masher | 3.28 | −0.96 ± 0.04 | 0.0 |
| expert, masher | 5.30 | −1.30 ± 0.07 | 0.0 |

The reward does not move the difficulty: it is a feeling and a score, not a power-up. In the first version only a perfect switch started a wait, and the masher got **more** of them
than the bot that played (30 a run against 9 for the expert). So the ship must have kept its colour for 40 steps before a switch can count (`PERFECT_HOLD`).

The bots do not aim for it: they switch when it is safer. How often a person gets one is in `run_log.csv` (the event `perfect`).

## December 23: a new measuring tool, and what the old one got wrong

- **The simulator had its own copy of the update step** and it had drifted (it let the beam fire while the boss arrives). The step is now `RunStep`, called by the game and by the simulator.
- **Runs were not independent.** `rand()` of Windows starts almost the same for neighbouring seeds, and the bag of attacks of the boss, its last combo and the state of the rival
  were not reset between runs. The second one was a bug of the game too: the second run of a session was not quite a new one. `sim --selftest` guards both.
- **Two scripts still took wave 5 for the boss** (it is wave 6 since the rival got a wave of its own), so their tables of the boss were empty or wrong.
- **Pairs stay pairs**: the random numbers start again at every wave and before the cards, so two versions meet the same waves even after they have diverged. In a comparison of
  400 runs that was worth 3.9 times as many unpaired runs.
- **Speed**: a run of the expert takes 54 ms, it took 270 (two thirds of it was opening the log file for every line, which the game did too). 3000 runs of the three bots: 13 seconds.

| bot (1000 runs, random cards) | clear | progress of 9 | hits | rank S / A / B / C of the clears |
|---|---|---|---|---|
| novice | 3 % (2–5) | 4.83 | 36.7 | 0 / 0 / 24 / 76 % |
| average | 50 % (47–53) | 7.96 | 34.5 | 1 / 12 / 44 / 43 % |
| expert | 97 % (96–98) | 8.96 | 18.6 | 28 / 43 / 22 / 6 % |

What every module adds on its own for the average bot (400 pairs, ± 0.10): BACKUP CORE +0.92, then ECHO +0.54 down to FOCUS +0.31, BREACH +0.13. The order of the earlier tables stands.

## December 23: formations

Waves 2, 3 and 4 have three formations each, so a run has 27 openings and not one. The question of the wave stays, the shape changes: runs, *gates* (a column of four at once, the colour is a place)
and *stairs* (the colour changes on the way up). `balance.py waves` measures what each costs the ship: 19–22 HP in wave 2, 35–44 in wave 3, 33–35 in wave 4 (average bot). Against the version
with one formation the average bot comes as far as before (+0.06 ± 0.07 of 9), the expert too (+0.01 ± 0.02), the novice a little further (+0.41 ± 0.09).

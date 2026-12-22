# Balance report (December 2026)

How the numbers of the game were chosen, what was measured, and which changes the measurements caused. The simulator is described in
[tools/balance_sim/README.md](../tools/balance_sim/README.md).

## Method

- **The real game, without a window.** The simulator calls the same update step as the game. Three bots play it: novice, average and expert differ in how far they look ahead and how fast they react.
- **Progress from 0 to 9.** Waves cleared (0–5), boss phases reached (1–3), one more for a clear. A clear rate alone says little when most runs of a test end early.
- **Paired seeds.** Run *k* meets the same waves and cards in both versions. The intervals below are 95 % intervals of the paired difference.
- **One module at a time.** The value of a module comes from runs that start with that module and pick nothing. The first attempt used runs with random picks and compared the clear rate "when the
  module was owned"; it put MEND and BACKWATER near the top, because long runs own more modules. The controlled test put BACKWATER near the bottom.

The bots are a yardstick for comparing versions. They do not predict what a certain player will reach.

## Current state

1000 runs per bot, random cards:

| bot | clear | progress of 9 | hits | perfect switches | rank S / A / B / C of the clears |
|---|---|---|---|---|---|
| novice | 8 % (7–10) | 5.91 | 37.1 | 0.4 | 0 / 0 / 18 / 82 % |
| average | 66 % (63–69) | 8.35 | 30.9 | 4.9 | 1 / 17 / 53 / 28 % |
| expert | 98 % (97–98) | 8.97 | 16.3 | 8.1 | 40 / 41 / 16 / 3 % |

What one module adds to a run without any other (baseline 3.73 for the average bot, 5.82 for the expert):

| module | average (400–800 runs) | expert (1200–1600 runs) |
|---|---|---|
| BACKUP CORE | +1.06 ± 0.08 | +1.80 ± 0.09 |
| ECHO | +0.56 ± 0.10 | +1.33 ± 0.09 |
| MOMENTUM | +0.56 ± 0.10 | +1.26 ± 0.09 |
| AFTERGLOW | +0.54 ± 0.09 | +0.98 ± 0.09 |
| TWIN | +0.51 ± 0.09 | +0.72 ± 0.09 |
| EMBER | +0.50 ± 0.09 | +0.97 ± 0.09 |
| BACKWATER | +0.47 ± 0.08 | +1.31 ± 0.10 |
| PULSE | +0.45 ± 0.09 | +1.27 ± 0.09 |
| AEGIS | +0.44 ± 0.09 | +1.91 ± 0.09 |
| FOCUS | +0.42 ± 0.09 | +1.22 ± 0.09 |
| OVERFLOW | +0.41 ± 0.10 | +1.78 ± 0.10 |
| MEND | +0.35 ± 0.07 | +1.25 ± 0.10 |
| DEFLECT | +0.34 ± 0.07 | +0.51 ± 0.09 |
| SIPHON | +0.27 ± 0.08 | +0.66 ± 0.09 |
| BREACH | +0.20 ± 0.08 | +0.66 ± 0.10 |

- BACKUP CORE is still the strongest card for the average bot, about twice the next one. It is a second life, and was left as it is.
- BREACH is the weakest for the average bot and the first candidate for the next change.
- AEGIS and OVERFLOW reward a ship that is rarely hit, which is why they gain so much for the expert.
- DEFLECT pays for grazing white bullets. The bots avoid those, so its value for a person is probably higher.

HP lost in each formation of waves 2–4 (1500 runs per bot):

| wave | average: formation 1 / 2 / 3 | expert: formation 1 / 2 / 3 |
|---|---|---|
| 2 | 16.6 / 14.3 / 17.9 | 6.1 / 9.2 / 8.0 |
| 3 | 38.0 / 29.9 / 29.7 | 16.3 / 18.9 / 19.2 |
| 4 | 26.1 / 26.5 / 27.5 | 13.3 / 13.0 / 13.2 |

Formation 1 of wave 3 costs the average bot about 8 HP more than the other two; the expert loses slightly less in it.

## Changes and their measurements

Each entry was measured against the version before it, so numbers of different entries should not be added up.

### Weak cards, first pass

At first ECHO and BACKUP CORE were worth about twice the next card, while OVERFLOW, SIPHON, TWIN and BACKWATER did almost nothing (+0.05 to +0.13). Larger numbers helped MEND (+0.19 → +0.56) and
PULSE (+0.19 → +0.39). They did not help TWIN, SIPHON and OVERFLOW, which stayed under +0.17: the rules of those cards were the problem.

### New rules in place of larger numbers

| module | rule | average before → after |
|---|---|---|
| ECHO | the arc has the colour of the ship and does half damage to enemies of that colour | +0.83 → +0.61 |
| MEND | 25 % of a hit stays on the HP bar for 2 s; every absorb in that time wins 1 HP back | +0.51 → +0.53 |
| BACKWATER | under half HP the energy bar pays for half of every hit | +0.30 → +0.50 |
| OVERFLOW | stored bullets circle the ship, each makes the beam stronger; a hit scatters them | +0.13 → +0.38 |
| SIPHON | the absorb range grows while the ship keeps its colour; a switch resets it | +0.11 → +0.39 |
| TWIN | two half bars, one per colour; with both full, a two-colour beam and 3 s in which both colours are absorbed | +0.16 → +0.50 |

First versions were often far off. MEND with 60 % of a hit and 3 HP per absorb was worth +3.28, BACKWATER paying for the whole hit +5.39. The average bot absorbs almost all the time, so anything paid per
absorb adds up quickly. SIPHON with range alone was worth only +0.10, because a wider net catches bullets that could not hurt anyway; the energy bonus made the card.

### Upgrades removed

An upgrade of an owned module was worth a median of 36 % of a new module, so it was never the right pick. The upgrades and their level factors were removed. Every pick is now a new module, and an elite
pays a *boon*: one of three small boosts for the run. The first boon values were twice the present ones and felt too strong in play.

### Perfect switch

Taking the colour of a bullet within 0.2 s before it hits gives energy, score and a short slow motion.

| bot (1600 pairs, no modules) | change of progress | perfect switches a run |
|---|---|---|
| average | +0.03 ± 0.03 | 1.6 |
| expert | +0.08 ± 0.10 | 9.3 |
| average, pressing the key every 20 steps | −0.96 ± 0.04 | 0.0 |
| expert, pressing the key every 20 steps | −1.30 ± 0.07 | 0.0 |

In the first version a bot that mashed the key got 30 perfect switches a run, three times as many as the expert. The ship now has to keep its colour for 40 steps before a switch can count.

### Rank of a clear

The rank used to depend on numbers that every clear reached. It now follows how the run was played (hits, perfect switches, length of the boss fight; `game/ClearRank.h`) and separates the three bots, as the first
table shows.

### Formations

Waves 2, 3 and 4 have three formations each, drawn when the wave begins: 27 combinations. The task of the wave stays the same, the shape changes. Progress of the average bot +0.06 ± 0.07, expert +0.01 ± 0.02,
novice +0.41 ± 0.09.

### Hit feel

Shots became faster (every 9 steps, not 10; bullet speed 0.040, not 0.030). Enemy HP was raised to make up for it, and kills got hit stop, flash and debris according to the size of the ship. Average +0.15 ± 0.08,
expert +0.01.

### Colour in attack

The colour of a shot had no effect before. A shot of the opposite colour now does 50 % more damage to big ships, whose bullets hurt in exactly that colour: more damage in return for more risk. When a big ship is
shot down, its bullets of the same colour turn into energy.

With the old HP the novice gained +1.52, which was too much. With about 18 % more HP for the big ships: novice +0.67 ± 0.11, average +0.21 ± 0.07 (clears 57 → 66 %), expert 0.00 ± 0.02.

## Errors in the measurements

- **A copy of the update step.** The simulator had its own copy, and it had drifted from the game: the beam could fire while the boss arrived. Both now call `RunStep`.
- **Runs that were not independent.** `rand()` on Windows starts almost the same for neighbouring seeds, and some state of the boss and the rival survived into the next run. The second part was also a bug in the
  game. `sim --selftest` checks both.
- **Wave numbers in two scripts.** They still took wave 5 for the boss after the rival had got a wave of its own.
- **Old object files.** After a change of enemy HP the results stayed exactly the same. The dependency files used another spelling of the path, so make did not rebuild. The Makefile now writes the targets
  explicitly.

The rewrite also brought an expert run from 270 ms down to 54 ms. Two thirds of the old time went into opening the log file for every line, which the game did as well.

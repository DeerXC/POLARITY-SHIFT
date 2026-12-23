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
| novice | 13 % (11–16) | 5.51 | 37.2 | 0.4 | 0 / 0 / 20 / 80 % |
| average | 74 % (71–76) | 8.53 | 31.3 | 8.0 | 4 / 21 / 57 / 18 % |
| expert | 99 % (99–100) | 8.99 | 16.3 | 11.5 | 48 / 36 / 14 / 2 % |

What one module adds to a run without any other (baseline 3.69 for the average bot, 5.77 for the expert):

| module | average (400–800 runs) | expert (1200–1600 runs) |
|---|---|---|
| BACKUP CORE | +0.98 ± 0.08 | +1.82 ± 0.09 |
| AFTERGLOW | +0.61 ± 0.10 | +1.08 ± 0.09 |
| TWIN | +0.49 ± 0.09 | +0.80 ± 0.09 |
| ECHO | +0.49 ± 0.09 | +1.35 ± 0.09 |
| MOMENTUM | +0.47 ± 0.09 | +1.28 ± 0.09 |
| BACKWATER | +0.47 ± 0.08 | +1.36 ± 0.09 |
| EMBER | +0.45 ± 0.10 | +0.96 ± 0.09 |
| FOCUS | +0.42 ± 0.09 | +1.19 ± 0.10 |
| AEGIS | +0.42 ± 0.09 | +1.92 ± 0.10 |
| PULSE | +0.41 ± 0.08 | +1.31 ± 0.10 |
| MEND | +0.37 ± 0.08 | +1.30 ± 0.10 |
| OVERFLOW | +0.36 ± 0.10 | +1.91 ± 0.10 |
| DEFLECT | +0.35 ± 0.08 | +0.55 ± 0.09 |
| SIPHON | +0.31 ± 0.08 | +0.90 ± 0.09 |
| BREACH | +0.14 ± 0.08 | +0.68 ± 0.09 |

- BACKUP CORE is still the strongest card for the average bot, about twice the next one. It is a second life, and was left as it is.
- BREACH is the weakest for the average bot and the first candidate for the next change.
- AEGIS and OVERFLOW reward a ship that is rarely hit, which is why they gain so much for the expert.
- DEFLECT pays for grazing white bullets. The bots avoid those, so its value for a person is probably higher.

HP lost in each formation of waves 2–4 (1500 runs per bot):

| wave | average: formation 1 / 2 / 3 | expert: formation 1 / 2 / 3 |
|---|---|---|
| 2 | 21.8 / 18.6 / 23.5 | 8.1 / 10.4 / 8.5 |
| 3 | 39.8 / 32.9 / 31.8 | 18.4 / 18.6 / 20.1 |
| 4 | 26.2 / 25.9 / 27.3 | 15.0 / 12.4 / 13.6 |

Formation 1 of wave 3 costs the average bot about 7 HP more than the other two; for the expert the three are close.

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

SIPHON had fallen to +0.17 ± 0.08 a few changes later. The first guess was that the game now asks for more switches, and every switch resets the net. It was wrong: a net that grows back four times as fast
changed nothing (−0.01 ± 0.05). Without the energy bonus the card lost most of its worth (−0.15 ± 0.06). The bonus went from 80 % to 150 %: +0.31 for the average bot, +0.90 for the expert.

### Upgrades removed

An upgrade of an owned module was worth a median of 36 % of a new module, so it was never the right pick. The upgrades and their level factors were removed. Every pick is now a new module, and an elite
pays a *boon*: one of three small boosts for the run. The first boon values were twice the present ones and felt too strong in play.

### Perfect switch

Taking the colour of a bullet within 0.2 s before it hits gives energy and score. (It also slowed the world down at first, see *Slow motion and hit stop*.)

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

### The tide

Waves 2–4 had no change of pace between the first ships and the big ones. Now two emitters fly in there and push walls of bullets across the screen (`game/Tide.h`): three in wave 2, four in wave 3, five in
wave 4. A wall leaves no gap, so the ship has to take its colour. In wave 2 a wall has one colour, in wave 3 it is split in the middle, wave 4 mixes both. The walls are 48 to 64 steps apart, longer than the
40 steps a perfect switch needs. If no wall hurts the ship, the emitters burst for score and energy.

The first version had no emitters: five walls came from the edge of the screen in every wave. In play nobody could tell where they came from or what they were for. The numbers had shown nothing wrong with it.

| bot | first version, change of progress | with emitters, change from the first version | perfect switches a run: before → first → now |
|---|---|---|---|
| novice | −0.84 ± 0.11 | +0.33 ± 0.12 | 0.4 → 0.3 → 0.4 |
| average | −0.02 ± 0.07 | +0.02 ± 0.07 | 4.9 → 9.5 → 8.0 |
| expert | 0.00 ± 0.02 | 0.00 ± 0.02 | 8.1 → 13.3 → 11.7 |

These are the numbers of the time when it was made. Since then waves 3 and 4 have got something of their own (below), and the tide is only in wave 2.

**The tide gate.** In wave 2 the tide is now the whole wave: two walls alone, then walls between the ships, and four fast ones at the end if the gate still stands. An emitter takes 12 shots or one
piercing beam, and its half of the walls is gone with it. More walls cost the novice too much (−0.46 ± 0.32 of progress, 300 runs), so a wall does 6 damage instead of 8. A wall that is absorbed gives
6 energy more.

| bot | change of progress | runs |
|---|---|---|
| novice | −0.21 ± 0.18 | 1000 |
| average | +0.11 ± 0.10 | 800 |
| expert | +0.01 ± 0.02 | 400 |

The bots shoot at an emitter only when no ship is there, so they break the gate less often than a person who goes for it.

**The wreck belt.** Wave 3 has no tide any more. Pieces of hull stop the shots of both sides, fuel cells go off in chains, and a wall of hull ends the wave (`game/Wrecks.h`). The difficulty stays where it was: every
change is within the error. Flying into a piece costs 8 HP; the average bot loses 27 to 37 HP in the wave, which lasts 37 to 45 seconds.

| bot | change of progress | runs |
|---|---|---|
| novice | +0.15 ± 0.26 | 400 |
| average | +0.11 ± 0.16 | 400 |
| expert | +0.01 ± 0.02 | 200 |

The bots do not know that a wreck is cover, and they aim at a cell only when no ship is there.

**The cruiser.** Wave 4 has no tide any more. A deck with red and blue turrets closes off the lower edge of the screen, and a bridge with four turrets and a reactor ends the wave (`game/Cruiser.h`). A turret on the deck
has 6 HP, one of the bridge 9, the reactor 20; their bullets do 6 damage. Every change is within the error. The average bot loses 30 to 32 HP in the wave, which lasts 52 to 56 seconds and is the longest of waves 2 to 4.

| bot | change of progress | runs |
|---|---|---|
| novice | −0.18 ± 0.22 | 400 |
| average | +0.01 ± 0.12 | 400 |
| expert | +0.01 ± 0.03 | 400 |

The bots aim at a turret only when no ship is there, so more turrets of the deck pass them than a person would let pass.

**The dock.** Wave 1 begins with three fields of light that cannot hurt and ends with a door that has to be broken (`game/Dock.h`). The lock has 48 HP; a field gives 10 energy. Every change is within the error.

| bot | change of progress | runs |
|---|---|---|
| novice | −0.09 ± 0.27 | 400 |
| average | −0.04 ± 0.15 | 400 |
| expert | 0.00 ± 0.03 | 400 |

The five waves after these changes (`balance.py waves`, 200 runs; the range is that of the formations). A cleared run takes the average bot 5.1 minutes, without the time at the cards.

| wave | seconds, average | HP lost, novice | HP lost, average | HP lost, expert |
|---|---|---|---|---|
| 1 dock | 41 | 29 | 17 | 8 |
| 2 tide gate | 30–38 | 44–55 | 18–27 | 9–10 |
| 3 wreck belt | 38–44 | 40–55 | 27–32 | 15–18 |
| 4 cruiser | 52–53 | 56–63 | 27–33 | 13–17 |
| 5 rival | 52 | 56 | 53 | 33 |

The bots know the colours already. Whether the dock teaches them to a person who has never played can only be seen with such a person.

**The rift.** In wave 5 the place gives a bullet its colour (`game/Rift.h`). That alone made the duel much easier (the average bot lost 31 HP instead of 53), because the colour can be foreseen. Against it the rivals have 130 % of the life in the table (it was 110 %), four bullets more in every volley, more white needles, and 11 damage per bullet (it was 9).

| bot | change of progress | change of clear rate | HP lost in wave 5 | runs |
|---|---|---|---|---|
| novice | +0.30 ± 0.16 | +1.5 % ± 2.9 % | 51 (56) | 400 |
| average | +0.20 ± 0.12 | +5.2 % ± 4.7 % (to 80 %) | 38 (53) | 400 |
| expert | +0.01 ± 0.03 | +0.2 % ± 1.1 % | 23 (33) | 400 |

The game is a little easier than before. It is left there for now: the bots know to the step when the crack passes over the ship, and a person does not. Wave 5 lasts 50 to 55 seconds, a cleared run 5.1 minutes.

### Slow motion and hit stop

Slow motion used to skip steps of the world and draw nothing between them: at a quarter of the speed the picture changed 15 times a second and looked like a dropped frame rate. The world now has a clock that
runs between two steps (`game/TimeFlow`), and every frame of the display shows a new position. Small ships no longer stop the world when they fall. The bots play the same with it, since only the time of the
screen changed.

In play the slow motion of the perfect switch still felt wrong: the ship was slowed as well, for more than half a second in the middle of a dodge. It is gone, and a hit stop is back at full speed after 6 frames, not
after up to 30. Average −0.15 ± 0.27, expert +0.02 ± 0.02 (120 paired runs): no measurable change.

## Errors in the measurements

- **A copy of the update step.** The simulator had its own copy, and it had drifted from the game: the beam could fire while the boss arrived. Both now call `RunStep`.
- **Runs that were not independent.** `rand()` on Windows starts almost the same for neighbouring seeds, and some state of the boss and the rival survived into the next run. The second part was also a bug in the
  game. `sim --selftest` checks both.
- **Wave numbers in two scripts.** They still took wave 5 for the boss after the rival had got a wave of its own.
- **Old object files.** After a change of enemy HP the results stayed exactly the same. The dependency files used another spelling of the path, so make did not rebuild. The Makefile now writes the targets
  explicitly.

The rewrite also brought an expert run from 270 ms down to 54 ms. Two thirds of the old time went into opening the log file for every line, which the game did as well.

### The overload

Only a full piercing beam could break the overload of the boss. A ship without a full bar could do nothing but dodge, and the novice broke 28 % of them. Now four plates stand round the weak point while the
boss charges (2.5 s, not 1.5). Every shot that hits the hull wears them down, the beam breaks all of them at once, and the plates that are left decide how wide and strong the beam of the boss is.

The first setting, 2.6 shots a plate, was far too easy: all three bots broke 95 % or more. Three stronger ones were measured side by side (300 runs per bot):

| shots a plate | novice: broken / clears at the boss | average | expert |
|---|---|---|---|
| old rule | 28 % / 16 % | 50 % / 74 % | 79 % / 99 % |
| 4 | 87 % / 30 % | 92 % / 82 % | 97 % / 99 % |
| **5** | 72 % / 26 % | 83 % / 76 % | 94 % / 99 % |
| 6 | 61 % / 23 % | 76 % / 75 % | 90 % / 98 % |

Five was kept. Against the old rule (400 paired runs): novice +0.20 ± 0.06, average +0.10 ± 0.06, expert +0.01 ± 0.01.

BREACH does twice the damage to the plates. On its own that is worth +0.10 ± 0.06 for the expert and nothing for the average bot, which rarely gets to the boss with a single module: the card is still the weakest.

**The stagger and the damage that stays.** A broken overload now throws the hull back and tears a piece off it, and a missing piece can neither be hit nor hit the ship. The charge, the plates and the length
of the stagger are the same. Against the version before, 400 pairs: clear rate of the average bot +3.8 % ± 3.6 % (to 84 %), novice −1.5 % ± 2.8 %, expert unchanged within the noise.

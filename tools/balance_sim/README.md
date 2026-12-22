# balance_sim

A headless simulator of POLARITY SHIFT. It does **not** re-implement the game: it compiles the real game logic from `src/`
(enemies, waves, the boss, the modules, combat, the player) into a console program. Only the outside world is replaced:

| real game                         | in the simulator                         |
| --------------------------------- | ---------------------------------------- |
| Direct3D renderer, text, audio    | empty stand-ins (`stubs.cpp`)            |
| keyboard / mouse / gamepad        | the keys that the **bot** presses        |
| `PlayScene` + the screens          | nothing: the step itself, `game/RunStep`, is the code of the game |

A number tuned with the simulator is therefore the number the game uses (`rogue/Balance.h`, `GameWave.cpp`, `GameBoss.cpp`, ...).

## Measure

    python tools/balance_sim/balance.py skills        # how far the three bots come, what rank they get
    python tools/balance_sim/balance.py modules       # what every module is worth on its own
    python tools/balance_sim/balance.py damage        # who takes the HP of the ship
    python tools/balance_sim/balance.py waves         # what every formation of waves 2, 3 and 4 costs
    python tools/balance_sim/balance.py compare --set PLAYER_MAX_HP=140     # other numbers of Balance.h
    python tools/balance_sim/balance.py compare --ref HEAD~1                # an older version
    python tools/balance_sim/balance.py compare --module Siphon --set SIPHON_GROW_FRAMES=60     # ... with one module and no picks
    python tools/balance_sim/balance.py player x64/Release/run_log.csv      # a person next to the bots

It builds the simulator itself (make and g++; on Windows the ones of MSYS2, `MSYS2_ROOT` if they are not in `C:/msys64`), plays the runs on all threads but four, and keeps what it has
played in `tools/build/cache` (the same program with the same options is never played twice). `--help` lists the options.

What the measurements rest on:

- run *k* of a seed is the same run in every process, on every platform, whatever was played before it (`sim --selftest`, part of `make test`);
- comparisons are paired: the same seeds, waves and cards on both sides, and the interval is the one of the differences;
- a measurement stops when its interval is narrow enough (`--precision`), whatever the result is;
- the stars of the module table are corrected for the number of modules (Holm).

The simulator by hand: the options and the columns are at the top of `sim_main.cpp`. Also here: `layout_check.cpp` (do the module texts fit the cards, in every language).

## What the bots are (and are not)

The bots are a repeatable yardstick: *novice* looks 12 frames ahead and reacts after 9 frames, *average* looks 16 and reacts after 6,
*expert* looks 22 and reacts after 3. The average and the expert
also switch to the opposite colour of a big ship when no bullet is a danger. The numbers compare two versions of the game, or two modules, with the same bot;
they do not predict the result of a certain player.

What the bots do not do, and the numbers cannot show:

- they never press the TACTIC key, and the simulator plays without the talents of the hangar (`--talents none`);
- with TWIN they fire a half beam as soon as they can, a fixed rule: a person who saves it for a group of enemies gets more out of it;
- they dodge white bullets well, so DEFLECT (it pays for grazing them) is worth less to them than to most people;
- `--draft random` picks cards at random: a person picks for synergies, so a table of "clear rate when a module was owned" from those runs mixes the module
  with the length of the run (a long run owns more modules). `balance.py modules` measures the value of a module.

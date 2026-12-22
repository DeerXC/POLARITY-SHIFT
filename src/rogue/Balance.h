#pragma once
// POLARITY SHIFT: the numbers that decide how hard the game is. ONE file, used by the game (src/) and by the headless simulator
// (tools/balance_sim), so a number that is tuned with the simulator is the number the player gets. No includes, no game types: the enemy
// types are indices (0 scout, 1 sine, 2 heavy, 3 charger, 4 turret, 5 sniper, 6 rival, the order of EnemyType).
//
// Reading guide
//   HP            the ship has Balance::PLAYER_MAX_HP points, not lives. Every source of damage has its own number (below).
//   HP_UNIT       the hit points of an enemy are counted in tenths of a shot: one base shot of the ship takes HP_UNIT points away.
//                 That is what lets a module say "damage -35%" or "armour: 40%" without fractions.
//   energy        absorbing gives ABSORB_ENERGY * ChainScale(heat): the more you absorb in a short time, the less each one gives (the
//                 heat of the chain cools down with CHAIN_DECAY per step). Wide nets and bullet fields do not fill the bar in two seconds.
//   shield        an ELITE (and the rival) has a shield: a plain shot does ELITE_SHIELD of its damage. The piercing beam breaks the shield for good.
namespace Balance
{
// ---- the ship
constexpr int WAVE_COUNT = 5;             // waves before the boss: 1 absorb, 2 switch, 3 control, 4 pressure, 5 the rival
constexpr int BOSS_WAVE = WAVE_COUNT + 1; // the number that the run log and the records use for the boss
constexpr int PLAYER_MAX_HP = 120;
constexpr int CHALLENGE_MAX_HP_PENALTY = 20; // the top challenge level: max HP -20
constexpr int INVINCIBLE_FRAMES = 56;        // after a hit (0.93 s)
constexpr int HP_UNIT = 10;

// ---- the harder mode of the standard run (CHALLENGE 1 .. 3: faster bullets, more life, more elites, more shards) is switched off for now: the title screen offers the
// standard run and the boss practice. (The code and the saves stay as they are: true brings it back.)
constexpr bool CHALLENGES_ENABLED = false;

// ---- boss practice scores like a run: the boss pays by its bar (Mod::UpdateBossScore), a practice run that ends is on the records page with its score, and its score counts
// for the high score and the best combo. (false = practice never touches them)
constexpr bool PRACTICE_SCORES = true;

// ---- boss practice: false = it is on the title screen from the first start (START GAME, LEFT / RIGHT); true = it waits until the player has met the boss once.
// (It waited, and a save that was lost - a deleted build folder, a new machine - took the entry away with it. The practice is the quickest way to show the boss.)
constexpr bool PRACTICE_NEEDS_BOSS = false;

// ---- score of the boss: it is paid while the boss bar goes down, so a fight that is lost is not worth 0
constexpr int BOSS_SCORE_DAMAGE = 4000; // spread over the whole bar of the boss (phase 1 + 2 + 3, by their life): every share that is shot away pays at once
constexpr int BOSS_SCORE_CLEAR = 1000;  // the last blow (4000 + 1000 = the 5000 that the kill alone used to give)
constexpr int BOSS_SCORE_STEP = 10;     // paid in steps of this many points (the score on the HUD does not twitch with every shot)

// ---- the rank of a cleared run (game/ClearRank.h): points for hits not taken, for perfect switches and for a short boss fight
// (measured on 860 cleared runs of the bots, and held against real runs: an S is about 3 of 10 clears of the expert bot and 2 of 100 of the average one)
constexpr int RANK_HITS_MAX = 90; // no hit at all ...
constexpr int RANK_HIT_COST = 3;  // ... and what every hit takes away
constexpr int RANK_HIT_COST_PRACTICE = 5;
constexpr int RANK_PERFECT_EACH = 2;
constexpr int RANK_PERFECT_MAX = 20;
constexpr int RANK_TIME_ZERO_SECONDS = 130; // a boss fight of this length pays nothing, every 3 seconds less pay a point
constexpr int RANK_TIME_SECONDS_PER_POINT = 3;
constexpr int RANK_TIME_MAX = 20;
constexpr int RANK_S = 80;
constexpr int RANK_A = 55;
constexpr int RANK_B = 25;

// ---- how far the mission has come (the defeat screen says it as a percentage)
constexpr float MISSION_WAVES_SHARE = 0.60f; // the five waves are this much of the mission, the boss is the rest
// wave 1..WAVE_COUNT and segment 0..3 of GameWave (3 = everything of the wave has come); bossReached: the waves are done; boss 0..1 = how much of the boss bar is gone
inline float MissionProgress(int wave, int segment, bool bossReached, float boss)
{
    const int w = wave < 1 ? 1 : (wave > WAVE_COUNT ? WAVE_COUNT : wave);
    const int s = segment < 0 ? 0 : (segment > 3 ? 3 : segment);
    float waves = static_cast<float>(3 * (w - 1) + s) / static_cast<float>(3 * WAVE_COUNT);
    if (bossReached) waves = 1.0f;
    const float b = boss < 0.0f ? 0.0f : (boss > 1.0f ? 1.0f : boss);
    return MISSION_WAVES_SHARE * waves + (1.0f - MISSION_WAVES_SHARE) * b;
}

// ---- damage that the ship takes (HP points)
constexpr int DMG_BULLET[7] = {4, 5, 8, 7, 8, 13, 9}; // a bullet of: scout, sine, heavy, charger, turret, sniper, rival
constexpr int DMG_TIDE = 8;                           // a wall of the tide (game/Tide.h)
constexpr int TIDE_SCORE = 1500;                      // no wall has hurt the ship: the score, times the multiplier of the streak ...
constexpr float TIDE_ENERGY = 24.0f;                  // ... and the energy of four bullets
constexpr int DMG_RAM = 16;                           // an enemy flies into the ship
constexpr int DMG_BOSS_BOLT = 8;
constexpr int DMG_BOSS_BEAM = 18;         // the white beams of the boss
constexpr int DMG_BOSS_BODY = 16;         // touching the hull
constexpr float BOSS_P3_BOLT_MUL = 1.25f; // phase 3 of the boss: its bullets hurt this much more ...
constexpr float BOSS_P3_HIT_MUL = 1.20f;  // ... its beams and its hull this much more
constexpr float BOSS_P3_SPEED_MUL = 1.08f;
constexpr float OVERLOAD_BEAM_HP_RATE = 0.30f; // an overload beam of the boss that goes off takes this share of the maximum HP ...

// ---- hit points of the enemies (in shots; multiplied by HP_UNIT in the game): scout, sine, heavy, charger, turret, sniper, rival
constexpr int ENEMY_HP[7] = {1, 2, 21, 2, 30, 19, 108};
constexpr float ELITE_SHIELD = 0.75f; // a plain shot on the shield of an elite / a rival does this much (the piercing beam breaks the shield)
// ---- the colour in attack. A shot of the OTHER colour than the big ship it hits (heavy, turret, sniper, an elite, the rival, the coloured drone of the boss) does more: the ship
// that takes it cannot absorb what that enemy fires. A big ship that is shot down takes the bullets of its colour with it: they become energy (Mod::ShatterBullets).
constexpr float COUNTER_MUL = 1.5f;
// ---- the elite templates (turret, sniper, heavy, charger): their life in shots (instead of ENEMY_HP), and how much faster they attack / move
constexpr int ELITE_HP_TURRET = 68;
constexpr int ELITE_HP_SNIPER = 38;
constexpr int ELITE_HP_HEAVY = 60;
constexpr int ELITE_HP_CHARGER = 17;
constexpr float ELITE_SIZE = 1.20f; // an elite is this much bigger
constexpr int DMG_ELITE_LASER = 18; // the rail of the elite sniper

// ---- energy
constexpr int ENERGY_MAX = 100;
constexpr float ABSORB_ENERGY = 6.0f;      // per absorbed bullet, before the chain and the modules (a full bar = 17 bullets)
constexpr float ABSORB_ENERGY_BOSS = 3.5f; // per absorbed boss bullet (the boss throws more of them)
constexpr float CHAIN_ADD = 1.0f;          // heat of the chain per absorbed bullet
constexpr float CHAIN_DECAY = 0.975f;      // per step: half of the heat is gone after 0.46 s (it cools faster than it did: 0.985)
constexpr float CHAIN_SLOPE = 0.040f;
constexpr float CHAIN_FLOOR = 0.55f;      // a net that never closes still gives this much per bullet
constexpr float ABSORB_MUL_MINE = 3.0f;   // a mine of the heavy gives this many times the energy of a plain bullet ...
constexpr float ABSORB_MUL_HOMING = 2.0f; // ... a bullet that follows the ship this many times (rings and fans: the plain value)

inline float ChainScale(float heat)
{
    const float s = 1.0f - CHAIN_SLOPE * heat;
    return s < CHAIN_FLOOR ? CHAIN_FLOOR : s;
}

// ---- the PERFECT SWITCH: the ship takes the colour of a bullet that is about to hit it (Mod::CheckPerfectSwitch). The switch is the core of the game, and until now it did
// not matter WHEN it was pressed. Only a bullet that would really have hurt counts, so it cannot be farmed by mashing the key on an empty field.
constexpr int PERFECT_WINDOW = 12;      // the bullet would reach the core of the ship within this many steps (0.2 s) ...
constexpr float PERFECT_PAD = 1.4f;     // ... the core counts as this much bigger (a ship that moves is not punished for it)
constexpr float PERFECT_ENERGY = 12.0f; // it gives the energy of two bullets more (through the chain and the modules, like an absorb) ...
constexpr int PERFECT_SCORE = 300;      // ... and this score, times the multiplier of the streak
constexpr int PERFECT_HOLD = 40; // only a switch from a colour that was kept this long counts: a bot that mashed the key had three times the perfect switches of one that played
constexpr float PERFECT_SLOW = 0.30f;    // slow motion: down to this speed ...
constexpr int PERFECT_SLOW_HOLD = 10;    // ... for this many frames of the screen ...
constexpr int PERFECT_SLOW_RECOVER = 20; // ... and back to full speed in these
constexpr int PERFECT_SLOW_WAIT = 150;   // frames until a perfect switch slows the world again (energy and score come every time)

// ---- the modules (they have no levels: a module is what its card says, the elites pay boons instead, see BOON_*)
// absorb
// SIPHON: a steady net. While the ship keeps its colour the absorb box grows from 1 to SIPHON_RANGE in SIPHON_GROW_FRAMES; a colour switch drops it to 1 again. (It was
// SIPHON_RANGE all the time: a passive number with nothing to play. A net that grows with SWITCHES would be farmed by switching all the time; one that grows by NOT
// switching is a choice - a wide net of one colour, while the other colour still hurts.)
constexpr float SIPHON_RANGE = 2.20f;                         // the absorb box at its widest (the area of the net grows with the SQUARE of this)
constexpr int SIPHON_GROW_FRAMES = 120;                       // ... reached after this many steps in one colour (2.5 s)
constexpr float SIPHON_ENERGY_BONUS = 0.80f;                  // ... and a bullet absorbed by the grown net gives this much more energy (in step with the growth)
constexpr int ECHO_EVERY = 4;                                 // ECHO: an arc every this many absorbs ...
constexpr int ECHO_DAMAGE_FIRST = 2;                          // ... that hits the nearest enemy for this many base shots ...
constexpr float ECHO_JUMP_FALLOFF[3] = {0.70f, 0.50f, 0.35f}; // ... and jumps to the next ones for this much of it
constexpr float ECHO_JUMP_RANGE = 0.70f;                      // ... when they are this close to the last one
constexpr int ECHO_TARGETS = 3;                               // ... the first enemy and two jumps
// ... and the arc has the colour of the ship: an enemy of the OTHER colour takes all of it, an enemy of the ship's colour only this much
// (it was full damage on everything: the strongest card on its own by far, and it asked nothing of the player; now it asks for the colour that the enemies are not)
constexpr float ECHO_SAME_COLOUR = 0.5f;
constexpr int OVERFLOW_STORE_MAX = 15;             // OVERFLOW: a full bar stores this many absorbed bullets at most ...
constexpr float OVERFLOW_BOOST_PER_BULLET = 0.18f; // ... each makes the next full beam this much longer and harder; they circle the ship, and a hit scatters them all
// (it was +8% with nothing to lose: the weakest card but one. The store is a bet now - fire the beam or keep it and stay clean - and pays for it: +0.38 of 9 progress
// for the average bot (+0.13 before), +1.96 for the expert one)
// MOMENTUM: fire rate per stack (was 0.08 with a tax of 15 % of the absorb energy: without the tax 0.08 books a fifth of ALL the damage of a run, twice what ECHO or FOCUS do) ...
constexpr float MOMENTUM_STEP = 0.05f;
constexpr int MOMENTUM_MAX_STACKS = 8;    // ... up to this many stacks ...
constexpr int MOMENTUM_HOLD_FRAMES = 240; // ... they start to fade after this long without an absorb
// (MOMENTUM used to take 15 % of the energy of every absorb: a tax that nobody felt and that only made the beam slower. It has its price in the play now: the stacks are
// kept by absorbing, and fade after MOMENTUM_HOLD_FRAMES without an absorb.)
// DEFLECT: white bullets this much outside the box of the ship count as grazing it (the box itself was so small that it did nothing in six runs of ten)
constexpr float DEFLECT_NET = 1.5f;
constexpr float DEFLECT_CHANCE = 0.85f;    // DEFLECT: a white bullet that grazes the ship is absorbed with this chance ...
constexpr float DEFLECT_ENERGY_MUL = 3.0f; // ... and a bullet that was absorbed that way gives this many times the energy
// break
constexpr float BOSS_RESIST = 0.25f; // the boss takes this much less in phase 1 and 2 (not while it is staggered, never in phase 3) ...
// BREACH ignores every damage reduction (the shields of the elites, the resistance of the boss)
// TWIN: the bar is two halves, red and blue. Absorbing a colour (or a mote of a killed enemy of that colour) fills its half, and a half holds no more than half a bar.
// A full half fires a half beam of that colour on its own; both halves full fire a two-colour beam that hits harder. (It was: half a bar fires a half beam - a way to
// spend the bar in two parts, which had nothing to do with the two colours of the game, and the bot found it worth nothing.)
constexpr float TWIN_DAMAGE = 1.30f;     // a half beam lasts half as long and hits this hard (a tick of it) ...
constexpr float TWIN_FULL_BONUS = 0.25f; // ... and the two-colour beam (both halves full) hits this much harder than a plain one
constexpr int TWIN_BOTH_FRAMES = 180;    // the two-colour beam: for this many steps from its start the ship is both colours and absorbs either
constexpr float TWIN_SPILL = 0.75f;   // energy of a colour whose half is full spills into the other half at this rate (at 0 a ship that kept one colour lost a third of its energy)
constexpr int AFTERGLOW_FRAMES = 240; // AFTERGLOW: after the beam, for this long ...
constexpr float AFTERGLOW_BONUS = 0.40f; // ... the gun fires this much faster and each shot does this much more
constexpr float FOCUS_STEP = 0.06f;      // FOCUS: every hit on the same target in a row adds this much damage ...
constexpr int FOCUS_MAX_STACKS = 10;     // ... up to this many times ...
constexpr int FOCUS_IDLE_FRAMES = 60;    // ... and it is gone after this long without a hit
// survive
constexpr float BACKUP_REVIVE_RATE = 0.50f; // BACKUP CORE: the revive gives this much of the maximum HP ...
constexpr float BACKUP_BLAST_HITS = 7.2f;   // ... and the blast hits every enemy for this many base shots (60 % of a full beam) ...
constexpr float BACKUP_BOSS_RATE = 0.06f;   // ... and the boss for this much of the life of the phase it is in
constexpr int PULSE_PERIOD = 240;           // PULSE: the shockwave is ready this many steps after the last one, and goes off when the ship SWITCHES COLOUR ...
constexpr int PULSE_SWITCH_GRACE = 60;      // ... or by itself when the ship has not switched for this much longer (a pulse that waits for ever is a dead card) ...
constexpr int PULSE_HIT_CUT = 180;          // ... a hit brings the next one this much sooner ...
constexpr float PULSE_BODY_CUT = 0.25f;     // ... and a body that flies into the ship does this much less
constexpr int AEGIS_ABSORBS = 32;           // AEGIS: the shield takes ONE hit of any kind and comes back after this many absorbed bullets
// MEND: a hit can be won back. This share of the HP that a hit took stays on the bar as a recoverable segment for MEND_RALLY_FRAMES; every bullet absorbed in that time
// repairs MEND_RALLY_PER_ABSORB of it. (It repaired the ship after some seconds without a hit: a card that asked the player to stay out of danger, in a game that pays for
// going into it - and the average player, who is hit often, never saw it work.)
constexpr float MEND_RALLY_SHARE = 0.25f;
constexpr int MEND_RALLY_FRAMES = 120;
constexpr int MEND_RALLY_PER_ABSORB = 1;
// BACKWATER: under half of the HP the energy bar pays for half of every hit, this much energy for every point of HP (when it runs dry the HP pays all of it) ...
// (it made the beam cheaper, the grace time longer and absorbing worth more: numbers the player did not feel. Now the bar is armour under half HP, and every beam fired there
// is paid with it. Tuned with paired seeds: 2 energy a point for the whole hit, with +50 % absorb energy, was +5.4 of 9 progress for the average bot - the ship that
// absorbs all the time could not die.)
constexpr float BACKWATER_ENERGY_PER_HP = 6.0f;
constexpr float BACKWATER_PAID_SHARE = 0.50f; // ... for this share of the hit at most (the HP always takes the rest)
// resonance: two / three modules of one type
constexpr float RES_ABSORB_RANGE = 0.10f;    // absorb 2: the absorb range
constexpr int RES_ABSORB_ARC_EVERY = 20;     // absorb 3: every this many absorbs an arc (ECHO's arc)
constexpr int RES_BREAK_ENERGY_CUT = 10;     // break 2: the beam needs this much less energy
constexpr float RES_BREAK_BLAST_HITS = 3.0f; // break 3: when the beam ends it bursts along its line for this many base shots
constexpr int RES_SURVIVE_HP = 10;           // survive 2: the maximum HP
constexpr int RES_SURVIVE_PHASE_HEAL = 10;   // survive 3: HP at the start of every phase of the boss
// ---- tactics (the TACTIC key)
constexpr int DECOY_FRAMES = 180;          // DECOY: it stays this long ...
constexpr int DECOY_COOLDOWN = 540;        // ... and can be dropped again after this long
constexpr float DECOY_PULL_RADIUS = 0.45f; // ... bullets of its colour this close are pulled to it
constexpr float DECOY_ENERGY = 0.50f;      // ... and give this much of their energy when it absorbs them
constexpr int DASH_FRAMES = 10;            // DASH: the dash takes this long ...
constexpr float DASH_DISTANCE = 0.40f;     // ... and goes this far (horizontal units; up / down in the same screen distance)
constexpr int DASH_INVINCIBLE = 14;        // ... the ship cannot be hurt for this long
constexpr int DASH_COOLDOWN = 150;
constexpr int CHARGE_FULL = 120; // CHARGE: frames to a full charge ...
constexpr int CHARGE_MIN = 20;   // ... a shorter one fires nothing
constexpr int CHARGE_COOLDOWN = 60;
constexpr float CHARGE_MOVE = 0.70f;    // ... the ship moves this fast while it charges
constexpr float CHARGE_HITS_MIN = 2.0f; // ... the beam hits for this many base shots (a short charge) ...
constexpr float CHARGE_HITS_MAX = 8.0f; // ... up to this many (a full one)
constexpr int REROLLS_PER_RUN = 1;      // the pick screen can be dealt again this many times per run (R); the talent VETERAN adds to it

// ---- the boons: what an elite that was shot down pays (a pick of three, Mod::Boon), and what the routes RESUPPLY and the elite fleet give. They add up. (Halved after the first play test: a boon is the tip of a risk, not a second module.)
// (They replace the upgrades of the modules: an upgrade was a bigger number, worth about a third of a new card, and the card was never taken.)
constexpr int BOON_HULL_HP = 8;            // HULL: the maximum HP (and the ship is repaired as much)
constexpr float BOON_CELLS_ENERGY = 0.05f; // CELLS: an absorbed bullet gives this much more energy
constexpr float BOON_LANCE_DAMAGE = 0.08f; // LANCE: the piercing beam hits this much harder
constexpr int BOON_REPAIR_PERCENT = 20;    // REPAIR: the ship is repaired by this share of its maximum HP (once)
constexpr int BOON_SPARE_REROLLS = 1;      // SPARE PARTS: rerolls on the pick screen
constexpr int RESUPPLY_HEAL_PERCENT = 50;  // the route RESUPPLY (after wave 3): repairs this share of the maximum HP, then a boon pick

// ---- the route nodes
constexpr int BOSS_PHASE_HEAL = 20; // the boss changes phase: the ship is repaired this much (a breather before the next phase)
constexpr float MERCY_MAX = 0.25f;  // mercy: with no HP left a hit takes 25% less, with full HP nothing less (see Mod::ScaleDamageTaken)
// every cleared wave repairs the ship by how much of it was shot down (the ships that were killed / the ships that came)
constexpr int CLEAR_HEAL_FULL = 20; // all of them
constexpr int CLEAR_HEAL_MOST = 14; // 80 % or more
constexpr int CLEAR_HEAL_HALF = 6;  // 50 % or more (less: nothing)
// ---- a kill drops energy (motes that fly to the ship) ...
// (half of the first numbers 4 / 6 / 10 / 25: those made the kills give as much energy as absorbing, the core of the game)
constexpr int KILL_ENERGY_SMALL = 2;  // scout
constexpr int KILL_ENERGY_MID = 3;    // sine, charger
constexpr int KILL_ENERGY_BIG = 5;    // heavy, turret, sniper
constexpr int KILL_ENERGY_ELITE = 12; // an elite, a rival
// ---- ... more with the STREAK: the damage the ship has dealt since it was last hurt (in shots). A hit drops it to the start of the tier below.
constexpr int STREAK_TIER1 = 40;
constexpr int STREAK_TIER2 = 120;
constexpr float STREAK_ENERGY[3] = {1.0f, 1.25f, 1.5f}; // what a kill drops, per tier
constexpr float STREAK_DAMAGE_TIER2 = 0.10f;            // tier 2: plain shots hit this much harder
constexpr int CALIBRATE_REROLLS = 1;                    // the route CALIBRATION (after wave 2): this many more rerolls ...
constexpr int LINK_CHANCE_PERCENT = 55; // ... a card that links to a module the ship owns (a synergy) is on the pick screen with this chance - always, after CALIBRATION
constexpr int WAGER_COST_PERCENT = 30;  // wager (after wave 3): this much of the maximum HP for two new modules

// ---- hangar (shards)
}

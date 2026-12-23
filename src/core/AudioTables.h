#pragma once

// The mix of the game, as two tables: every effect (SOUNDS) and every piece of music (MUSIC). Only GameAudio.cpp includes it.

#include "core/AudioMap.h"
#include "core/GameAudio.h"

namespace AudioTables
{
// ---------------------------------------------------------------------------------------------------------------------------------
// The mix of the effects. One line per sound, in the order of GameSound (the music lines only mark the place: see MUSIC below).
//   voices     how many copies can play at the same time (a new one takes the oldest when all are busy)
//   gainDb     level of the sound in the mix (0 = the level of the file; the files are made to a level of their own, see tools/audio)
//   cooldown   steps (1/60 s) that have to pass before the same sound can start again
//   pitchVar   random pitch spread in semitones (+-): a sound that repeats does not sound like a machine gun
//   duckDb     the music is lowered by this much while the sound plays (0 = no ducking), for duckFrames steps
//   variants   how many files the sound has (name.wav, name_2.wav ...): one is picked at random, never the same twice in a row
//   heat       how much this sound heats up the music (see AudioLogic::Director): kills, damage and big weapons raise the intensity
// ---------------------------------------------------------------------------------------------------------------------------------
struct SoundDef
{
    GameSound id;
    const char* file;
    bool music;
    int voices;
    float gainDb;
    int cooldown;
    float pitchVar;
    bool chain; // the pitch climbs while the sound repeats quickly (and a chime plays on the 3rd and 5th)
    float duckDb;
    int duckFrames;
    int variants;
    float heat;
};

#define BGM(id) {GameSound::id, nullptr, true, 1, 0.0f, 0, 0.0f, false, 0.0f, 0, 1, 0.0f}
#define SE(id, file, voices, gainDb, cooldown, pitchVar, variants, heat)                                                                                                           \
    {GameSound::id, "assets/audio/se/" file, false, voices, gainDb, cooldown, pitchVar, false, 0.0f, 0, variants, heat}
#define SE_DUCK(id, file, voices, gainDb, cooldown, pitchVar, variants, heat, duckDb, duckFrames)                                                                                  \
    {GameSound::id, "assets/audio/se/" file, false, voices, gainDb, cooldown, pitchVar, false, duckDb, duckFrames, variants, heat}
#define SE_CHAIN(id, file, voices, gainDb, cooldown, pitchVar, variants, heat)                                                                                                     \
    {GameSound::id, "assets/audio/se/" file, false, voices, gainDb, cooldown, pitchVar, true, 0.0f, 0, variants, heat}

const SoundDef SOUNDS[] = {
    // ---- music (see MUSIC)
    BGM(TitleBgm),
    BGM(StageBgm),
    BGM(BossBgm),
    BGM(BossBerserkBgm),
    BGM(ClearBgm),
    BGM(GameOverBgm),
    BGM(BossPhase2Bgm),
    // ---- the effects (made by tools/audio/build_sfx.py). Every tone of every effect is D, E, G, A or C (the notes that all the keys of the
    // music share), the big moments play the motto of the theme (A A D), blue is glass and red is ink. The LEVEL of every sound is set in the file (the class of the sound: LEVELS in
    // build_sfx.py: alerts -18, hits -27, shots -31 dB A-weighted ...), so gainDb is 0 everywhere: to make a sound louder or quieter, change its class there or its gainDb here.
    // The pitch spread of a sound that has four variants is small: the variants are four notes of the scale.
    // ---- interface (the two colours fused; quiet, short, never in the way)
    SE(MenuCursor, "cursor.wav", 2, 0.0f, 2, 0.0f, 1, 0.0f),
    SE(MenuDecide, "decide.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(MenuMove, "menu_move.wav", 3, 0.0f, 2, 0.0f, 1, 0.0f),
    SE(MenuAdjust, "menu_adjust.wav", 3, 0.0f, 2, 0.0f, 1, 0.0f),
    SE(MenuApply, "menu_apply.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(MenuError, "menu_error.wav", 2, 0.0f, 6, 0.0f, 1, 0.0f),
    SE(MenuOpen, "menu_open.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(UiHint, "ui_hint.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(Unlock, "unlock.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(SynergyFound, "synergy_found.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f),
    // ---- the ship: BLUE = glass, RED = ink
    // (the four variants are four notes of the scale: the spread is only to keep a sound from being a machine)
    SE(PlayerShotBlue, "player_shot_blue.wav", 5, 0.0f, 0, 0.12f, 4, 0.0f),
    SE(PlayerShotRed, "player_shot_red.wav", 5, 0.0f, 0, 0.12f, 4, 0.0f),
    SE(PolaritySwitchBlue, "polarity_switch_blue.wav", 2, 0.0f, 3, 0.0f, 1, 0.02f),
    SE(PolaritySwitchRed, "polarity_switch_red.wav", 2, 0.0f, 3, 0.0f, 1, 0.02f),
    SE(PerfectSwitch, "perfect_switch.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f),
    SE_CHAIN(AbsorbBlue, "absorb_blue.wav", 6, 0.0f, 2, 0.0f, 3, 0.010f),
    SE_CHAIN(AbsorbRed, "absorb_red.wav", 6, 0.0f, 2, 0.0f, 3, 0.010f),
    SE(AbsorbChime, "absorb_chime.wav", 3, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(EnergyFull, "energy_full.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f),
    SE_DUCK(PlayerDamage, "player_damage.wav", 2, 0.0f, 0, 0.0f, 1, 0.22f, -6.0f, 36),
    SE_DUCK(PlayerDeath, "player_death.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f, -12.0f, 70),
    SE_DUCK(SpecialShot, "special_shot.wav", 2, 0.0f, 0, 0.0f, 1, 0.25f, -6.0f, 66),
    SE(Heal, "heal.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(AegisBlock, "aegis_block.wav", 2, 0.0f, 0, 0.0f, 1, 0.02f),
    SE_DUCK(BackupRevive, "backup_revive.wav", 1, 0.0f, 0, 0.0f, 1, 0.20f, -8.0f, 60),
    SE(EchoArc, "echo_arc.wav", 3, 0.0f, 3, 0.35f, 1, 0.010f),
    SE(LowHpPulse, "low_hp_pulse.wav", 2, -2.0f, 0, 0.0f, 1, 0.0f), // (set by its peak, not by its loudness: it is felt more than heard)
    // ---- enemies
    SE(EnemyHitBlue, "enemy_hit_blue.wav", 6, 0.0f, 2, 0.15f, 4, 0.008f),
    SE(EnemyHitRed, "enemy_hit_red.wav", 6, 0.0f, 2, 0.15f, 4, 0.008f),
    SE(EliteHit, "elite_hit.wav", 6, 0.0f, 2, 0.35f, 3, 0.015f),
    SE(EnemyHitArmor, "enemy_hit_armor.wav", 6, 0.0f, 2, 0.30f, 3, 0.015f),
    SE(EnemyHitGlass, "enemy_hit_glass.wav", 6, 0.0f, 2, 0.30f, 3, 0.015f),
    SE(EnemyHitClash, "enemy_hit_clash.wav", 6, 0.0f, 2, 0.30f, 3, 0.015f),
    SE(EnemyExplosion, "enemy_explosion.wav", 8, 0.0f, 2, 0.30f, 3, 0.050f),
    SE(KillChain, "kill_chain.wav", 4, 0.0f, 2, 0.0f, 1, 0.020f),
    SE_DUCK(EliteExplosion, "elite_explosion.wav", 4, 0.0f, 0, 0.20f, 1, 0.160f, -3.0f, 18),
    SE_DUCK(SniperLock, "sniper_lock.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f, -2.0f, 24),
    SE(SniperFire, "sniper_fire.wav", 3, 0.0f, 0, 0.0f, 1, 0.0f),
    SE_DUCK(ChargerWarning, "charger_warning.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f, -2.0f, 30),
    SE(ChargerDash, "charger_dash.wav", 3, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(TideCharge, "tide_charge.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(TideWall, "tide_wall.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(TideTake, "tide_take.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f),
    SE_DUCK(EmitterBreak, "emitter_break.wav", 2, 0.0f, 0, 0.0f, 1, 0.160f, -3.0f, 18),
    SE(WreckHit, "wreck_hit.wav", 3, 0.0f, 3, 0.30f, 3, 0.004f),
    SE(WreckBreak, "wreck_break.wav", 5, 0.0f, 2, 0.20f, 3, 0.040f),
    SE_DUCK(CellBlast, "cell_blast.wav", 5, 0.0f, 3, 0.10f, 2, 0.080f, -2.5f, 14),
    SE_DUCK(HullGroan, "hull_groan.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f, -2.5f, 50),
    SE(FieldHold, "field_hold.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f),
    SE_DUCK(DockDoor, "dock_door.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f, -2.0f, 40),
    SE_DUCK(DockOpen, "dock_open.wav", 1, 0.0f, 0, 0.0f, 1, 0.050f, -2.5f, 60),
    SE_DUCK(RiftOpen, "rift_open.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f, -2.5f, 50),
    SE(RiftTurn, "rift_turn.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f),
    SE_DUCK(RiftClose, "rift_close.wav", 1, 0.0f, 0, 0.0f, 1, 0.120f, -2.5f, 60),
    SE(TurretFire, "turret_fire.wav", 3, 0.0f, 3, 0.20f, 2, 0.0f),
    SE_DUCK(CruiserHorn, "cruiser_horn.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f, -2.5f, 50),
    SE_DUCK(CruiserBreak, "cruiser_break.wav", 1, 0.0f, 0, 0.0f, 1, 0.200f, -4.0f, 80),
    SE_DUCK(PlateBreak, "plate_break.wav", 4, 0.0f, 2, 0.10f, 1, 0.020f, -2.0f, 12),
    SE_DUCK(RivalTwin, "rival_twin.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f, -2.5f, 40),
    // ---- the boss (the cues also lower the music for a moment: a cue must be heard through the music)
    SE_DUCK(BossWarning, "boss_warning.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f, -4.0f, 60),
    SE_DUCK(BossPhase, "boss_phase.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f, -3.0f, 24), // (the music must not cool down at a phase change)
    SE_DUCK(BossBerserk, "boss_berserk.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f, -3.0f, 30),
    SE_DUCK(BossCannonCharge, "boss_cannon_charge.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f, -2.0f, 24),
    SE(BossCannonFire, "boss_cannon_fire.wav", 4, 0.0f, 2, 0.25f, 2, 0.020f),
    SE_DUCK(BossCannonBreak, "boss_cannon_break.wav", 3, 0.0f, 0, 0.0f, 1, 0.0f, -5.0f, 40),
    SE_DUCK(BossDashWarning, "boss_dash_warning.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f, -2.5f, 24),
    SE(BossDash, "boss_dash.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f),
    SE_DUCK(BossLaserCharge, "boss_laser_charge.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f, -2.0f, 40),
    SE_DUCK(BossLaserFire, "boss_laser_fire.wav", 2, 0.0f, 0, 0.0f, 1, 0.100f, -4.0f, 50),
    SE(BossHit, "boss_hit.wav", 6, 0.0f, 3, 0.45f, 3, 0.008f),
    SE(BossArmor, "boss_armor.wav", 4, 0.0f, 3, 0.45f, 3, 0.004f),
    SE_DUCK(BossExplosion, "boss_explosion.wav", 8, 0.0f, 0, 0.0f, 1, 0.200f, -8.0f, 60),
    SE_DUCK(BossFinalExplosion, "boss_final_explosion.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f, -14.0f, 150),
    SE_DUCK(BossLastHit, "boss_last_hit.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f, -60.0f, 90),
    SE(BossInhale, "boss_inhale.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(BossRestart, "boss_restart.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(BossVent, "boss_vent.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(BossSwap, "boss_swap.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f),
    SE(BossFlip, "boss_flip.wav", 4, 0.0f, 4, 0.15f, 1, 0.0f),
    SE_DUCK(WhiteWarn, "white_warn.wav", 2, 0.0f, 0, 0.0f, 1, 0.0f, -2.5f, 30),
    SE_DUCK(OverloadAlarm, "overload_alarm.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f, -2.0f, 40),
    SE_DUCK(OverloadBreak, "overload_break.wav", 2, 0.0f, 0, 0.0f, 1, 0.12f, -6.0f, 30),
    // ---- the flow of a run
    SE_DUCK(WaveClear, "wave_clear.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f, -2.5f, 40),
    SE(CutInWave, "cutin_wave.wav", 1, 0.0f, 0, 0.0f, 1, 0.0f),
};

constexpr int SOUND_COUNT = static_cast<int>(GameSound::Count);
static_assert(sizeof(SOUNDS) / sizeof(SOUNDS[0]) == SOUND_COUNT, "SOUNDS must have one line per GameSound");

// ---------------------------------------------------------------------------------------------------------------------------------
// The music. A track is `stems` files: name.wav (one layer) or name_s0.wav, name_s1.wav ... (layers, see tools/audio/music.py).
// A sound with several tracks plays another one each time it starts. fadeIn / fadeOut in steps (60 = 1 s): a Stop() followed by a
// PlayLoop() of another sound is a cross fade of these lengths. `boss`: the layers are the phases of the boss.
// ---------------------------------------------------------------------------------------------------------------------------------
struct TrackDef
{
    const char* name;
    int stems;
    float bpm = 0.0f; // the tempo (4 / 4): the layers come in on the next bar and a stinger lands on a beat. 0 = no clock
    // The layers of a track with two faces (tools/audio/bgm6): s0 the foundation, s1 the BLUE face, s2 the RED face, s3 the peak (the title has no s3).
    // 0 = the layers are the levels of the heat, 1 = two faces, played from heat level 1 on, weighted by the colour (AudioLogic::PolarityMix), the peak from level 2,
    // 2 = two faces, everything plays all the time (the title).
    int polar = 0;
};

struct MusicDef
{
    GameSound id;
    int fadeIn;
    int fadeOut;
    float gainDb;
    bool boss;       // a boss theme: the music never falls below the second layer while it plays
    bool startsBoss; // starting it also restarts the count of the boss phases (only the first phase does)
    bool resume;     // a PlayLoop() while it is still fading out brings it back from where it is, it does not restart (the title)
    int trackCount;
    TrackDef tracks[4];
};

// The boss has ONE theme asked in three ways: boss_awaken (phase 1, 112 BPM: the motto alone, very low), boss_split (phase 2, 144: the theme and its mirror a bar apart, a canon) and
// boss_core (phase 3, 168, a step higher: the theme twice as slow in the brass over fast arpeggios). SetBossPhase() switches between them: the new track comes in within 3 steps and starts
// with a hit, the one before is gone in 14, so the change lands on the flash of the transformation instead of a hole in the music.
const MusicDef MUSIC[] = {
    // Every track is the same theme said another way (tools/audio/bgm6/score.py; the command is tools/audio/build_bgm.py). The title has three layers (the foundation and the
    // two faces, all the time), the stage and boss tracks four (s0, blue, red, peak). stage_a is 32 bars of 140 BPM (2,419,200 frames), stage_b 32 bars of 128 (2,646,000), stage_c 32 bars of 120
    // (2,822,400); the boss tracks have 24 bars (112 / 144 / 168 BPM); the title 16 bars of 76; clear (12 bars) and gameover (10 bars) are one layer; every file loops from its first frame
    // (loops.txt has no line for them).
    {GameSound::TitleBgm, 45, 40, 0.0f, false, false, true, 1, {{"title", 3, 76.0f, 2}}},
    {GameSound::StageBgm, 30, 40, 0.0f, false, false, false, 3, {{"stage_a", 4, 140.0f, 1}, {"stage_b", 4, 128.0f, 1}, {"stage_c", 4, 120.0f, 1}}},
    {GameSound::BossBgm, 15, 14, 0.0f, true, true, false, 1, {{"boss_awaken", 4, 112.0f, 1}}},
    {GameSound::BossBerserkBgm, 3, 30, 0.0f, true, false, false, 1, {{"boss_core", 4, 168.0f, 1}}},
    {GameSound::ClearBgm, 6, 40, 0.0f, false, false, false, 1, {{"clear", 1}}},
    {GameSound::GameOverBgm, 30, 40, 0.0f, false, false, false, 1, {{"gameover", 1}}},
    {GameSound::BossPhase2Bgm, 3, 14, 0.0f, true, false, false, 1, {{"boss_split", 4, 144.0f, 1}}},
};
} // namespace AudioTables

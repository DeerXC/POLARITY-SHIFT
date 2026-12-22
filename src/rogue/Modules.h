#pragma once

#include "game/GameTypes.h"
#include "rogue/ModuleDefs.h"

// Roguelite layer of the game: 15 modules the player picks after each wave, hangar unlocks, challenge levels,
// wave routes and the run log. PlayScene and Combat call these hooks; everything behind them is private to rogue/.
namespace Mod
{
void Reset();
void ApplyDebug();
void Tick();
bool ChoiceOpen();
void UpdateChoice();
void UpdateUi();                          // every PlayScene update: slow-motion timers and the energy motes (not affected by the slow-motion)
void ShatterBullets(Polarity polarity);   // the enemy bullets of this colour turn into energy that flies to the ship (not the white ones)
void SlowMotion(int frames, float speed); // the world runs at `speed` at once and comes back to full speed in so many frames of the screen
bool StepWorld();                         // false while the world is slowed down and this update step is skipped
void DrawChoice();
void DrawChips();
void DrawWorld();
void AfterPlayerUpdate();
int RunHits();         // the hits that the ship took in this run
int BossSeconds();     // how long the boss fight of this run has lasted
bool IsPractice();     // boss practice: the run is the boss alone
int PerfectSwitches(); // the perfect switches of this run: the ship took the colour of a bullet that was about to hit it
// one absorbed bullet: energy through the chain (Balance::ChainScale) and the modules. source: the module that made it possible (SIPHON, DEFLECT: the run report)
void OnAbsorb(float baseEnergy, int source = -1);
float MendRallyHp(float& windowLeft);   // MEND: the HP that absorbing can win back right now (0: none), and 0..1 of its window that is left (the HUD)
void NoteHit(int amount = 0);           // the ship was hurt (amount: the HP it lost): the streak drops a tier, MEND opens its window
void NoteDamage(float shots);           // the ship dealt this much damage (in shots): the streak grows
void OnEnemyKilled(const Enemy& enemy); // a kill: energy motes (more with the streak), the clear rate of the wave
int StreakTier();                       // 0 / 1 / 2
float StreakProgress();                 // 0..1: how far the streak is from its next tier (1 at the top)
int LastClearHeal();                    // the HP that the last cleared wave repaired (0: none, or the ship was whole)
int LastClearPercent();                 // the clear rate of the wave that was cleared last (the "CLEARED 85%" line)
bool TryBackupCore();
float SiphonScale();                      // the absorb box of the ship (1 = plain): SIPHON, the resonance of absorb modules, the talent DUAL
int EnergyMax();                          // what the piercing beam needs
int MaxHp();                              // the maximum HP of this run (the challenge level lowers it)
bool TwinBothColours();                   // TWIN: the two-colour beam is firing - the ship absorbs bullets of both colours
bool TwinHalves(float& red, float& blue); // TWIN: how full the red and the blue half of the bar are (0..1); false without TWIN (the HUD)
int OverflowStored();                     // OVERFLOW: how many absorbed bullets wait for the next beam (the HUD shows them)
int OverflowStoredMax();
float ChainRate();                    // 0..1: how much of its energy an absorbed bullet gives right now (the HUD shows it)
float DamageMul();                    // what a shot of the ship does (1 = plain; AFTERGLOW raises it)
int PlayerShotDamage(float armorMul); // HP points of an enemy that one shot takes away (Balance::HP_UNIT per base shot)
float OnShotHit(int target);          // FOCUS: a shot hits a target (an enemy slot, 1000 + a part of the boss): what it does (1 = plain)
// The ship dealt `shots` of damage (the gun, the beam, or a module: see DamageSource). reduction: the share that a shield / the resistance of the boss would have taken (BREACH
// gets it booked), beam: the piercing beam (TWIN, OVERFLOW). Called by Combat and GameBoss.
void NoteDealt(float shots, float reduction, bool beam);
bool FocusLocked();
// BACKWATER is on (under half of the HP): the screen edges glow (PostFx danger)             // synergy WEAKPOINT LOCK: the armour and the resistance of the target are ignored
bool BackwaterActive();
float SpecialDamageMul();                                  // what a tick of the beam that is on does (TWIN, OVERFLOW; 1 = plain)
int SpecialTickDamage();                                   // ... one tick of the piercing beam
bool BeginBeam(int& energy);                               // the beam key: a full beam, or a half beam with TWIN. Takes the energy; false = nothing to fire
float BeamDurationScale();                                 // the length of the beam that BeginBeam started (TWIN, OVERFLOW, the talent LONG PIERCE)
int ScaleDamageTaken(int amount, const char* source = ""); // source: "ram" / "boss_body_..." are bodies (PULSE), "white_..." / "boss_beam_..." what AEGIS stops
int InvincibleFrames();                                    // the invincibility after a hit (the talent BUFFER and BACKWATER make it longer)
float ShotDurationScale();                                 // the talent LONG PIERCE: how much longer the piercing beam lasts (1 = plain)
void OnPhaseStart(bool bossPhase);                         // a wave or a phase of the boss begins: the talent CHARGE fills the bar a little
// DEFLECT: how much larger than the ship the box is in which a white bullet counts as grazing it (1 without the module)
float DeflectNetScale();
float DeflectChance();       // the chance that a white bullet that grazes the ship is absorbed (0 without DEFLECT)
float DeflectEnergyMul();    // ... and what such a bullet gives (times a plain bullet)
bool TryDeflect();           // DEFLECT: a white bullet grazes the ship: is it absorbed? (a roll; false without the module)
void FlushBossAbsorbBonus(); // gives the bonus for the homing bolts of the boss that were absorbed since the last call
// extra energy for a special bullet (a homing boss bolt): through the chain and the modules, but it is not another absorb
void OnAbsorbBonus(float baseEnergy);
float MoveSpeedScale();      // the tactic CHARGE slows the ship while it charges (1 = plain)
float ShieldFactor();        // what a plain shot does to an enemy that still has its shield (Balance::ELITE_SHIELD; BREACH: all of it)
float BossResistFactor();    // what the boss lets through of a shot in phase 1 and 2 (BREACH: more)
void HealPlayer(int amount); // repairs the ship (up to the maximum) with a ring of light and a sound
int RerollsLeft();           // unused rerolls of this run (R on the pick screen)
float AegisCharge();         // -1 = no shield module, 0..1 = how far the shield has recharged (1 = the shield is up)
void UpdateZones();
void OnSpecialActivated();
void UpdateSpecial();
void UpdateWaveEvents();
void LogEvent(const char* event, const char* note);
using LogSink = void (*)(const char* event, const char* note);
void SetLogSink(LogSink sink); // the events go to this function and not to run_log.csv (the simulator)
void CaptureDeath();
void DrawRunResult();
void DrawGameOverSummary(float reveal); // reveal 0..1: slides in from the left
void DrawTitleHint();
bool DrawTitleOverlay();
bool UpdateTitleOverlay();
void OpenHangarFromTitle(); // the HANGAR row of the title menu
// Right end of the HANGAR row: shard balance and the NEW tag. (rowLeft, centerY, rowWidth in virtual 1280x720 pixels)
void DrawHangarRowInfo(float rowLeft, float centerY, float rowWidth, bool lit, float alpha);
// The mouse is over the mode selector of START GAME (or the gap between it and the row): the row keeps its highlight then.
bool IsMouseOnModeSelector();

// Game over screen: a short lock after dying so that a mashed key does not skip the result.
bool ConsumeGameOverLock();

// ---- the report of a run: what every module did (the game over and the clear page)
struct ModuleReportRow
{
    int module;   // Id
    float damage; // shots of damage dealt (or made possible)
    float energy; // units of energy
    float hp;     // points of HP (healed, or not lost)
    int count;    // what it did, counted (COUNT_LABEL in ModulesStats.cpp says what)
};
int ModuleReportCount(); // the modules of the run, in the order they were picked
ModuleReportRow ModuleReportAt(int index);
const char* ModuleReportCountLabel(int module); // Loc key of what the count of a module counts ("ARCS", "BLOCKED" ...)
float ReportTotalDamage();
float ReportTotalEnergy();
void DrawModuleReport(float x, float y, float w, float h, float reveal); // the panel itself (rogue/ModulesDrawMenus.cpp)
}

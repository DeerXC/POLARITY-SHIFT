#include "rogue/Balance.h"
#include "rogue/ModuleDefs.h"
#include "rogue/ModulesInternal.h"
#include <algorithm>

namespace Mod
{
// name, "+" line, second "+" line, "-" line, code, type, hangar price (0: every module is free). Every text is a Loc key (assets/lang/*.txt).
const Info INFO[COUNT] = {{"SIPHON", "KEEP YOUR COLOR: THE NET GROWS", "UP TO +120% RANGE AND +80% ENERGY", "A COLOR SWITCH RESETS IT", "siphon", Verb::Absorb, 0},
                          {"ECHO", "EVERY 4 ABSORBS: AN ARC", "THE ARC JUMPS TO 2 MORE ENEMIES", "HALF DAMAGE ON YOUR OWN COLOR", "echo", Verb::Absorb, 0},
                          {"OVERFLOW", "FULL BAR: ABSORBED BULLETS ARE STORED", "EACH: NEXT BEAM +18% DAMAGE AND LENGTH", "A HIT SCATTERS THE STORE", "overflow", Verb::Absorb, 0},
                          {"MOMENTUM", "EACH ABSORB: FIRE RATE +5%, MAX +40%", "STACKS FADE AFTER 4 SECONDS", nullptr, "momentum", Verb::Absorb, 0},
                          {"DEFLECT", "WHITE BULLETS THAT COME CLOSE: 85% ABSORBED", "AND THEY GIVE TRIPLE ENERGY", nullptr, "deflect", Verb::Absorb, 0},
                          {"EMBER", "FIRE BAND AFTER SPECIAL", "THE FIRE BURNS BULLETS INTO ENERGY", nullptr, "ember", Verb::Break, 0},
                          {"BREACH", "IGNORES ALL DAMAGE REDUCTION", "ELITE SHIELDS, BOSS RESISTANCE", nullptr, "breach", Verb::Break, 0},
                          {"TWIN", "A FULL HALF: A HALF BEAM", "BOTH FULL: BEAM +25%, ABSORB BOTH COLORS 3 S", "EACH COLOR FILLS ITS OWN HALF", "twin", Verb::Break, 0},
                          {"AFTERGLOW", "AFTER THE BEAM: FIRE RATE +40%", "AND SHOT DAMAGE +40% FOR 4 S", nullptr, "afterglow", Verb::Break, 0},
                          {"FOCUS", "HITS ON ONE TARGET: +6% EACH", "UP TO +60%, RESET ON A NEW TARGET", nullptr, "focus", Verb::Break, 0},
                          {"BACKUP CORE", "REVIVE ONCE WITH HALF THE HP", "AND A BLAST OVER THE WHOLE SCREEN", nullptr, "backup_core", Verb::Survive, 0},
                          {"PULSE", "SWITCH COLOUR: A SHOCKWAVE, READY EVERY 4 S", "BULLETS TO ENERGY, BODY HITS -25%", nullptr, "pulse", Verb::Survive, 0},
                          {"AEGIS", "BLOCKS ONE HIT OF ANY KIND", "RECHARGES EVERY 32 ABSORBS", nullptr, "aegis", Verb::Survive, 0},
                          {"MEND", "AFTER A HIT: 25% OF IT CAN BE WON BACK", "FOR 2 S, EACH ABSORB REPAIRS 1 HP", nullptr, "mend", Verb::Survive, 0},
                          {"BACKWATER", "UNDER HALF HP: ENERGY PAYS HALF OF A HIT", "6 ENERGY FOR EACH POINT OF HP", nullptr, "backwater", Verb::Survive, 0}};

const char* const VERB_KEY[3] = {"ABSORB", "BREAK", "SURVIVE"};

// name, "+" line, second "+" line, code, price, icon cell
const TacticInfo TACTICS[TACTIC_COUNT] = {{"DECOY", "TACTIC KEY: DROP A DECOY", "IT PULLS AND ABSORBS BULLETS OF YOUR COLOR", "decoy", 150, 21},
                                          {"DASH", "TACTIC KEY: DASH WHERE YOU MOVE", "INVINCIBLE WHILE DASHING, 2.5 S COOLDOWN", "dash", 150, 22},
                                          {"CHARGE SHOT", "HOLD THE TACTIC KEY: CHARGE A BEAM", "A FULL CHARGE BREAKS AN OVERLOAD", "charge_beam", 150, 23}};

// name, "+" line (the three levels), second "+" line, code, icon cell
const TalentInfo TALENTS[TALENT_COUNT] = {{"BUFFER", "INVINCIBLE AFTER A HIT +8% / +16% / +25%", "MORE TIME TO GET AWAY AFTER A HIT", "buffer", 24},
                                          {"LONG PIERCE", "PIERCING BEAM LASTS +8% / +16% / +25%", "A LONGER BEAM DEALS MORE DAMAGE", "long_pierce", 25},
                                          {"CHARGE", "WAVES AND BOSS PHASES START WITH", "8% / 16% / 24% ENERGY", "charge", 26},
                                          {"DUAL", "RED: FIRE RATE +6% / +12% / +18%", "BLUE: ABSORB RANGE +6% / +12% / +18%", "dual", 27},
                                          {"VETERAN", "+1 / +2 / +3 REROLLS ON THE PICK SCREEN", nullptr, "veteran", 28}};

float TalentValue(Talent talent, int level)
{
    if (level <= 0) return 0.0f;
    const int k = (level > TALENT_LEVELS ? TALENT_LEVELS : level) - 1;
    static const float BUFFER[TALENT_LEVELS] = {0.08f, 0.16f, 0.25f};
    static const float CHARGE[TALENT_LEVELS] = {0.08f, 0.16f, 0.24f};
    static const float DUAL[TALENT_LEVELS] = {0.06f, 0.12f, 0.18f};
    switch (talent)
    {
    case Talent::Buffer:
    case Talent::Pierce:
        return BUFFER[k];
    case Talent::Charge:
        return CHARGE[k];
    case Talent::Dual:
        return DUAL[k];
    case Talent::Veteran:
        return static_cast<float>(level);
    default:
        return 0.0f;
    }
}

// ---- the boons (what a shot-down elite pays; ModulesInternal.h: Boon). The icons are those of the talents that do the same kind of thing.
const BoonInfo BOONS[BOON_COUNT] = {{"HULL", "MAX HP +15", "hull", 24},
                                    {"CELLS", "ABSORB ENERGY +10%", "cells", 26},
                                    {"LANCE", "PIERCING BEAM DAMAGE +15%", "lance", 25},
                                    {"REPAIR", "REPAIR 40% OF MAX HP", "repair", static_cast<int>(Id::Mend)},
                                    {"SPARE PARTS", "+2 REROLLS", "spare", 28}};
}

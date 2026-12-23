"""What happens to an enemy, and the enemies' own cues.

THE FAMILY OF IMPACTS (version 9). A hit, a shield and a kill are the same few layers heard at three sizes (common.impact): a SNAP of noise, a BODY that falls in pitch, a BOLT
(the energy of the weapon) and DEBRIS. Version 8 made them from a wooden bar and a glass bar: it was one instrument, and a struck bar is not a weapon. Now:
    HIT      snap + body + bolt, a little air and a few chips; blue is bright and glassy (the glass layer is on top), red is dark and bitten (the body is on top)
    SHIELD   a dull slap of noise and a click, nothing above 7 kHz and nothing that has a pitch: it says 'nothing happened'
    KILL     the same snap and body as the hit, then it opens: a puff of air that falls in pitch, a few chips, and a figure of three notes rising behind it (quiet: 'it is gone')
The materials differ in the weight of the body, the band of the snap and what rings: armour is low and dull, the sniper's glass is thin and bright, the rival strikes twice.

VERSION 10. Three sounds were wrong, and what was wrong with each is a rule for the others:
    the KILL was too explosive: a light fighter is a small thing, and a blast that falls from 6 kHz to 350 Hz with a boom under it is the size of a building. Now it is a pop: a short
      puff, a soft body, a few chips; the loudness of its class is 3 dB lower.
    the SHIELD sounded like a slapped bucket: a sine that falls from 150 Hz to 66 Hz and a wooden partial an octave under the note is a hollow body that rings (a 'boink'). Now there is
      no tone in it at all: noise through a low-pass that closes, a click, a breath of fizz.
    the LOCK of the charger sounded like an item that was picked up: three notes that rise (D A D) are a reward, and the music plays that very figure for a win. A lock is the opposite:
      one pitch, pings that come faster and faster, then one hard latch and a held tone on that same pitch. Nothing in it rises or falls.

VERSION 11. The game asked for more of a blow. The kill keeps its size (it is still short and there is no boom of a building in it) but its first 80 ms are harder: a brighter snap and a
body that starts higher and falls further. An elite breaks twice. A chain of kills climbs (kill_chain). The levels of both kills are 2 dB higher.
"""
import numpy as np

from .common import P, impact
from .dsp import (T, BAR, Mix, PLATE, WOOD, brass, crack, crackle, drive, env, fit, glass, harm, lp, modal, moving_band, n_, noise, phase, room, saw_amps, shimmer, sizzle, smooth, sweep, thump, tick, zap)
from .registry import sfx


# ==========================================================================================================================================================
# HITS
# ==========================================================================================================================================================
@sfx("enemy_hit_blue", "hit", 4)
def enemy_hit_blue(rng, v):
    """a blue shot on a light fighter: a snap, a bolt that falls onto a note of the palette (E G A C, octave 6-7), a small body, shards. Bright."""
    g = P(*[("E", 6), ("G", 6), ("A", 6), ("C", 7)][v])
    m = impact(rng, dur=0.15,
               snap=(3000, 11000, 0.006, 0.55),
               bolt=(g * 2.4, g, 0.06, "sine", 0.55),
               body=(300, 140, 0.022, 0.42),
               air=(2500, 8000, 0.03, 0.16),
               debris=(700, 3000, 9000, 0.03, 0.14),
               tone=(lambda r: glass(g * 0.5, 0.1, r, tau=0.12), 0.16))
    return fit(m.out(), 0.15) * env(0.15, 0.0004, None, 0.03)


@sfx("enemy_hit_red", "hit", 4)
def enemy_hit_red(rng, v):
    """a red shot on a light fighter: a darker snap, a body that is heavier than the blue one, and a bite of saw that falls onto D E G A (octave 4). Lower and shorter."""
    w = P(*[("D", 4), ("E", 4), ("G", 4), ("A", 4)][v])
    m = impact(rng, dur=0.12,
               snap=(1000, 6500, 0.007, 0.75),
               body=(240, 80, 0.032, 0.95),
               bolt=(w * 1.8, w, 0.05, "saw", 0.42),
               debris=(500, 1200, 5000, 0.025, 0.16))
    return fit(m.out(), 0.12) * env(0.12, 0.0004, None, 0.03)


@sfx("elite_hit", "hit_heavy", 3)
def elite_hit(rng, v):
    """an elite, in general: both layers, a heavier body, a sheet of metal that rings a little under it."""
    w = P(*[("D", 4), ("E", 4), ("G", 4)][v])
    m = impact(rng, dur=0.26,
               snap=(1200, 8000, 0.008, 0.70),
               body=(170, 65, 0.05, 1.0),
               bolt=(w * 2.2, w, 0.08, "tri", 0.40),
               debris=(500, 1500, 6000, 0.04, 0.22),
               tone=(lambda r: modal(w, 0.2, PLATE, r, 0.5), 0.22))
    return fit(m.out(), 0.26) * env(0.26, 0.0005, None, 0.04)


@sfx("enemy_hit_armor", "hit_heavy", 3)
def enemy_hit_armor(rng, v):
    """heavy, charger, turret: thick plate. A dull snap, a big body, a low clank that is gone quickly, a rattle."""
    w = P(*[("D", 3), ("E", 3), ("G", 3)][v])
    m = impact(rng, dur=0.30,
               snap=(700, 4500, 0.010, 0.80),
               body=(140, 52, 0.065, 1.15),
               debris=(350, 600, 3500, 0.05, 0.26),
               tone=(lambda r: modal(w, 0.2, PLATE, r, 0.45), 0.36))
    return fit(m.out(), 0.3) * env(0.3, 0.0005, None, 0.05)


@sfx("enemy_hit_glass", "hit_heavy", 3)
def enemy_hit_glass(rng, v):
    """the sniper: thin and bright. A high snap, a bolt that falls from far above, a small body, and a few glass shards that ring on a note (A D E)."""
    g = P(*[("E", 6), ("A", 6), ("D", 7)][v])
    m = impact(rng, dur=0.24,
               snap=(3500, 12000, 0.008, 0.70),
               bolt=(g * 2.6, g, 0.07, "sine", 0.50),
               body=(230, 110, 0.03, 0.50),
               debris=(1100, 4000, 12000, 0.05, 0.30),
               tone=(lambda r: modal(g * 0.5, 0.24, BAR, r, 0.6), 0.34))
    return fit(m.out(), 0.24) * env(0.24, 0.0004, None, 0.04)


@sfx("enemy_hit_clash", "hit_heavy", 3)
def enemy_hit_clash(rng, v):
    """the rival: two strikes a little apart ('tak-tak'), the second higher and with a rising 'shing' of noise: a duel."""
    w1 = P(*[("D", 4), ("E", 4), ("G", 4)][v])
    w2 = P(*[("A", 4), ("A", 4), ("D", 5)][v])
    m = Mix(0.3)
    impact(rng, dur=0.2, snap=(1500, 8000, 0.008, 0.70), body=(180, 80, 0.04, 0.80), bolt=(w1 * 2.0, w1, 0.06, "tri", 0.35),
           tone=(lambda r: modal(w1, 0.15, PLATE, r, 0.4), 0.22), m=m, at=0.0)
    impact(rng, dur=0.24, snap=(2500, 11000, 0.007, 0.65), body=(210, 100, 0.03, 0.55), bolt=(w2 * 0.9, w2 * 2.2, 0.06, "sine", 0.40),
           debris=(800, 2500, 9000, 0.05, 0.22), tone=(lambda r: modal(w2, 0.2, PLATE, r, 0.45), 0.25), m=m, at=0.034)
    m.add(moving_band(noise(0.08, rng), (2200, 8500)) * env(0.08, 0.003, 0.03, 0.02), 0.034, 0.30)
    return fit(m.out(), 0.3) * env(0.3, 0.0004, None, 0.05)


@sfx("boss_hit", "boss_hit", 3)
def boss_hit(rng, v):
    """a shot on the hull of the boss: the family at the size of a ship's hull - a heavy body, a snap, a sheet of metal."""
    f = [250.0, 280.0, 315.0][v]
    m = impact(rng, dur=0.24,
               snap=(1200, 8000, 0.010, 0.80),
               body=(190, 70, 0.06, 1.0),
               debris=(500, 1500, 6000, 0.04, 0.22),
               tone=(lambda r: modal(f, 0.2, PLATE, r, 0.5), 0.32))
    return fit(m.out(), 0.24) * env(0.24, 0.0005, None, 0.04)


@sfx("boss_armor", "shield", 3)
def boss_armor(rng, v):
    """THE SHIELD (an elite's, the boss's armour): it says 'nothing happened' and it must not say anything else. Version 8 was a ringing glass, version 9 a hollow bucket (a sine
    that falls from 150 Hz and a wooden partial under the note: a body that rings). This one has NO TONE in it: a slap of noise through a low-pass that closes while it dies
    (damped plate: nothing rings, nothing has a pitch), a lower slap of noise under it for the weight (also without a pitch: a sine here is the bucket), a hard click on top,
    and a breath of fizz that falls (the energy being taken). 110 ms."""
    dur = 0.12
    t = T(dur)
    cut = [650.0, 800.0, 980.0][v]
    slap = lp(noise(dur, rng), cut) * np.exp(-t / 0.020)
    weight = lp(noise(dur, rng), 300.0) * np.exp(-t / 0.026)
    m = Mix(dur)
    m.add(slap, 0.0, 1.0)
    m.add(weight, 0.0, 1.1)
    m.add(crack(0.03, rng, 1300, 5200, 0.0035), 0.0, 0.70)
    m.add(moving_band(noise(0.06, rng), (6500, 2200)) * env(0.06, 0.002, 0.02, 0.02), 0.002, 0.20)
    return fit(m.out(), dur) * env(dur, 0.0004, None, 0.03)


# ==========================================================================================================================================================
# KILLS
# ==========================================================================================================================================================
def _rising_figure(m, rng, root, at, gains=(0.10, 0.12, 0.14), step=0.05, size=1.0):
    """three notes of glass that rise (the root, a fourth, an octave): 'it is gone'. Quiet: it ties the kill to the key of the music, it is not the sound."""
    for i, mult in enumerate((1.0, 4.0 / 3.0, 2.0)):
        m.add(glass(root * mult, 0.3 * size + 0.1, rng, tau=0.3 * size), at + i * step, gains[i])


@sfx("enemy_explosion", "kill", 3)
def enemy_explosion(rng, v):
    """the end of a light fighter. Version 10: a POP, not a blast (a blast that falls from 6 kHz to 350 Hz with a boom under it is the size of a building, for a thing that is the
    size of a hand). The same snap as the hit, a soft low body that is gone in 70 ms, a puff of air that falls from 3.2 kHz to 400 Hz and a few chips, and the three notes of glass
    that rise behind it ('it is gone') are a little louder than before and as loud as the puff: that is what makes it a defeat and not an explosion. (Not much louder: three
    notes that rise are also the sound of something picked up.) 360 ms."""
    root = P(*[("D", 5), ("E", 5), ("G", 5)][v])
    m = Mix(0.4)
    impact(rng, dur=0.4, snap=(1100, 8000, 0.009, 0.95), body=(170, 52, 0.062, 0.92), m=m)
    m.add(moving_band(noise(0.22, rng), (3200, 400)) * env(0.22, 0.002, 0.045, 0.05), 0.004, 0.58)
    m.add(crackle(0.2, rng, 600, 1500, 6500, 0.06), 0.02, 0.20)
    _rising_figure(m, rng, root, 0.06, gains=(0.12, 0.14, 0.16), step=0.055)
    return fit(m.out(), 0.4) * env(0.4, 0.0005, None, 0.09)


@sfx("kill_chain", "ui")
def kill_chain(rng, v):
    """KILLS IN QUICK SUCCESSION: it lies on top of the kill and the engine raises it a note of the palette with every kill (D E G A C D). A hard edge (a click and a short bite of
    saw) and a note of glass a fifth wide that is gone in 200 ms: a blade that rings, not a coin."""
    m = Mix(0.3)
    d = P("D", 5)
    m.add(crack(0.03, rng, 2600, 10000, 0.004), 0, 0.50)
    m.add(lp(drive(zap(d * 1.9, d, 0.05, "saw"), 1.5), 5200), 0, 0.40)
    m.add(glass(d, 0.24, rng, tau=0.22), 0.004, 0.62)
    m.add(glass(d * 1.5, 0.2, rng, tau=0.16), 0.004, 0.30)
    return fit(m.out(), 0.3) * env(0.3, 0.0005, None, 0.08)


@sfx("elite_explosion", "kill_heavy")
def elite_explosion(rng, v):
    """the end of an elite: the same pop, bigger and lower - a body an octave down, a puff that falls from 4 kHz to 200 Hz, a rattle of chips, the figure of notes an octave down and
    two more above it. (Version 10: about half of the blast of version 9, and its own class, 3 dB under the explosions of the boss.)"""
    root = P("D", 4)
    m = Mix(0.8)
    impact(rng, dur=0.8, snap=(800, 7500, 0.012, 1.0), body=(135, 40, 0.13, 0.80), m=m)
    m.add(crack(0.05, rng, 500, 4000, 0.014), 0.055, 0.55)                                        # it breaks twice: the plate, then what was behind it
    m.add(thump(88, 40, 0.35, 0.09), 0.055, 0.35)
    m.add(moving_band(noise(0.5, rng), (4000, 200)) * env(0.5, 0.003, 0.12, 0.08), 0.01, 0.50)
    m.add(crackle(0.5, rng, 700, 900, 5500, 0.12), 0.02, 0.25)
    for _ in range(4):
        m.add(modal(float(np.exp(rng.uniform(np.log(900), np.log(3500)))), 0.25, PLATE, rng, 0.3), rng.uniform(0.02, 0.25), rng.uniform(0.04, 0.10))
    _rising_figure(m, rng, root, 0.07, gains=(0.13, 0.15, 0.17), step=0.07, size=1.8)
    for i, (name, octave) in enumerate([("A", 5), ("D", 6)]):
        m.add(glass(P(name, octave), 0.5, rng, tau=0.5), 0.28 + i * 0.07, 0.12)
    return room(m.out(), 0.4, 0.14)


# ==========================================================================================================================================================
# THE CUES OF THE ENEMIES
# ==========================================================================================================================================================
@sfx("sniper_lock", "alert")
def sniper_lock(rng, v):
    """two cold pings, high and hard-edged: where the music is not."""
    m = Mix(0.34)
    for t in (0.0, 0.1):
        m.add(modal(P("G", 7), 0.15, [(1.0, 1.0, 0.05), (2.0, 0.15, 0.02)], rng) * smooth(T(0.15) / 0.0015), t, 0.9)
        m.add(tick(rng, 6000, 0.0008), t, 0.35)
    m.add(modal(P("G", 6), 0.25, [(1.0, 1.0, 0.09)], rng), 0.1, 0.3)
    return m.out()


@sfx("sniper_fire", "ui")
def sniper_fire(rng, v):
    m = Mix(0.3)
    m.add(crack(0.05, rng, 2500, 10000, 0.006), 0, 1.0)
    f = sweep(3400, 450, 0.13)
    m.add(np.sin(phase(f)) * env(0.13, 0.0005, 0.05, 0.03), 0, 0.6)
    m.add(thump(180, 70, 0.12, 0.04), 0, 0.7)
    return room(m.out(), 0.3, 0.12)


@sfx("charger_warning", "alert")
def charger_warning(rng, v):
    """THE CHARGER LOCKS ITS LANE. Version 10: a LOCK-ON, not a reward. (Version 9 rose D A D, and the music plays that very figure for a win; the version before that was a growl,
    dull and loud at once.) Everything here is ONE PITCH, A6 - 1.76 kHz, at the lower edge of the band where the music is not: six hard pings that come faster and faster (the lane is following the ship), then, at
    the moment that the lane is locked (the last 14 of the 45 steps of the warning: 0.52 s in), a latch - a metal click and a short low thunk - and a held tone on the same pitch
    that lasts until the charge starts. Nothing in it rises and nothing falls: a held, steady tone is what a lock sounds like. 0.78 s."""
    f = P("A", 6)
    m = Mix(0.8)
    for i, t in enumerate([0.0, 0.14, 0.255, 0.35, 0.43, 0.50]):
        g = 0.50 + 0.07 * i
        m.add(modal(f, 0.12, [(1.0, 1.0, 0.035), (2.0, 0.14, 0.012)], rng) * smooth(T(0.12) / 0.0012), t, g)
        m.add(tick(rng, 4200, 0.0008), t, 0.22)
    lock = 0.54
    m.add(crack(0.03, rng, 2200, 9000, 0.004), lock, 0.80)                                          # the latch: a metal click ...
    m.add(modal(2300.0, 0.06, [(1.0, 1.0, 0.012), (1.93, 0.4, 0.008)], rng), lock, 0.35)
    m.add(thump(120, 78, 0.09, 0.025), lock, 0.55)                                                  # ... and a short, dry thunk under it
    held = 0.22
    tone = (np.sin(phase(np.full(n_(held), f))) + 0.10 * np.sin(phase(np.full(n_(held), f * 2.0)))) * env(held, 0.004, None, 0.045)
    m.add(tone, lock, 0.50)                                                                         # the held tone on the pitch of the pings
    return m.out()


@sfx("charger_dash", "ui")
def charger_dash(rng, v):
    m = Mix(0.45)
    m.add(moving_band(noise(0.4, rng), (200, 1800)) * env(0.4, 0.04, 0.17, 0.08), 0, 0.8)
    f = sweep(P("D", 2), P("D", 3), 0.3)
    m.add(lp(drive(harm(f, 0.3, saw_amps(10)), 2.0), 900) * env(0.3, 0.02, 0.14, 0.05), 0, 0.5)
    m.add(thump(120, 50, 0.2, 0.06), 0, 0.6)
    return m.out()


@sfx("tide_wall", "kill")
def tide_wall(rng, v):
    """a wall of the tide leaves the emitters: both colours at once. A gate that opens (a low push of air) and a fifth struck in glass and in brass."""
    m = Mix(0.6)
    m.add(moving_band(noise(0.4, rng), (1800, 260)) * env(0.4, 0.004, 0.13, 0.08), 0, 0.55)
    m.add(thump(130, 46, 0.3, 0.08), 0, 0.7)
    m.add(brass(P("D", 3), 0.22, rng, vel=0.7, attack=0.006, scoop=0.02, rel=0.08), 0, 0.40)
    m.add(glass(P("A", 5), 0.45, rng, tau=0.4), 0, 0.30)
    return room(m.out(), 0.6, 0.18)


@sfx("tide_charge", "kill")
def tide_charge(rng, v):
    """the wall charges, 40 steps (0.67 s) that end on the blow of tide_wall: air that is drawn in and a fifth in glass that swells and climbs. It stops short: the gap is the breath
    before the wall."""
    dur = 0.66
    m = Mix(dur)
    t = T(dur)
    rise = (0.02 + 0.98 * smooth(t / 0.60) ** 2) * smooth((dur - t) / 0.03)  # (never silent: the start of the file must not be trimmed)
    m.add(moving_band(noise(dur, rng), (500, 6500)) * rise, 0, 1.10)
    for name, octave, g in [("D", 4, 0.32), ("A", 4, 0.28), ("A", 5, 0.16)]:
        f = P(name, octave)
        m.add(np.sin(phase(sweep(f * 0.75, f, dur))) * rise, 0, g)
    for k in range(4):
        m.add(tick(rng, 3200 + 700 * k, 0.0010), 0.12 + 0.14 * k, 0.12 + 0.06 * k)
    return m.out()


@sfx("tide_take", "chime")
def tide_take(rng, v):
    """the rest of the wall runs into the ship: a breath that closes from both sides (0.23 s, the sweep of the picture) and a small chord of glass where it arrives."""
    m = Mix(0.7)
    m.add(moving_band(noise(0.24, rng), (6500, 900)) * smooth(T(0.24) / 0.18) * smooth((0.24 - T(0.24)) / 0.03), 0, 0.40)
    for k, (name, octave) in enumerate([("A", 5), ("D", 6), ("E", 6)]):
        m.add(glass(P(name, octave), 0.42, rng, tau=0.32), 0.21 + 0.025 * k, 0.34 - 0.05 * k)
    m.add(thump(150, 70, 0.18, 0.05), 0.21, 0.40)
    return room(m.out(), 0.5, 0.16)


@sfx("emitter_break", "kill_heavy")
def emitter_break(rng, v):
    """an emitter of the gate bursts: bigger than a plate, brighter than an elite. The snap, a body, then the tone that held the wall falls and the frame rings after it."""
    m = Mix(1.0)
    impact(rng, dur=0.7, snap=(1100, 9000, 0.014, 1.0), body=(150, 44, 0.10, 0.95), debris=(700, 2200, 9000, 0.22, 0.45), m=m)
    m.add(crack(0.07, rng, 2200, 10000, 0.010), 0.045, 0.60)
    m.add(np.sin(phase(sweep(P("A", 5), P("D", 4), 0.34))) * env(0.34, 0.004, 0.14, 0.05), 0.02, 0.32)
    m.add(modal(P("D", 4), 0.7, PLATE, rng, 0.8), 0.03, 0.38)
    m.add(glass(P("A", 5), 0.5, rng, tau=0.4), 0.10, 0.18)
    return room(m.out(), 0.7, 0.18)


# the wreck belt (wave 3): everything here is DEAD METAL. No note, no glass: it says nothing about the player, so it must not sound like a reward. Only the cells carry a tone.
@sfx("wreck_hit", "shield", 3)
def wreck_hit(rng, v):
    """a shot on a piece of hull: a short dull clank, damped at once."""
    m = impact(rng, dur=0.16, snap=(900, 5200, 0.006, 0.70), body=([190, 165, 215][v], 90, 0.022, 0.55), debris=(300, 1200, 5000, 0.03, 0.16), m=Mix(0.16))
    m.add(modal([310.0, 270.0, 355.0][v], 0.12, PLATE, rng, 0.22), 0.0, 0.40)
    return fit(m.out(), 0.16) * env(0.16, 0.0004, None, 0.04)


@sfx("wreck_break", "kill", 3)
def wreck_break(rng, v):
    """the piece comes apart: a crack, a sheet that tears (a band of noise that jerks downwards) and plates that knock against each other as they fly off."""
    m = Mix(0.55)
    impact(rng, dur=0.5, snap=(900, 7000, 0.012, 0.95), body=([120, 105, 135][v], 42, 0.07, 0.85), debris=(500, 900, 5500, 0.14, 0.40), m=m)
    tear = moving_band(noise(0.24, rng), (2600, 380)) * env(0.24, 0.004, 0.07, 0.05)
    t = T(0.24)
    m.add(tear * (0.65 + 0.35 * np.sign(np.sin(2 * np.pi * (46 + 14 * v) * t))), 0.02, 0.60)
    for k in range(3):
        m.add(modal(float(rng.uniform(260, 760)), 0.18, PLATE, rng, 0.25), 0.05 + 0.07 * k + float(rng.uniform(0, 0.03)), 0.22 - 0.05 * k)
    return fit(m.out(), 0.5) * env(0.5, 0.0005, None, 0.10)


@sfx("cell_blast", "kill_heavy", 2)
def cell_blast(rng, v):
    """a fuel cell bursts, and four of them may follow each other 0.13 s apart: a hard front, a deep body, a flame that opens and falls, short enough that every link is heard."""
    m = Mix(0.8)
    impact(rng, dur=0.6, snap=(700, 8000, 0.012, 1.0), body=([125, 110][v], 40, 0.09, 0.75), debris=(420, 1500, 8000, 0.14, 0.36), m=m)
    m.add(moving_band(noise(0.42, rng), (6500, 300)) * env(0.42, 0.004, 0.11, 0.10), 0.006, 1.40)
    m.add(np.sin(phase(sweep(P("A", 4), P("D", 3), 0.20))) * env(0.20, 0.003, 0.08, 0.04), 0.01, 0.22)
    return room(m.out(), 0.45, 0.14)


@sfx("hull_groan", "entrance")
def hull_groan(rng, v):
    """a wall of hull closes the way: a very large thing bends. Two low scraped tones that slide against each other, a roll of air under them, a knock where it locks."""
    dur = 1.5
    m = Mix(dur)
    t = T(1.35)
    swell = smooth(t / 0.45) * smooth((1.35 - t) / 0.45)
    wobble = 1.0 + 0.018 * np.sin(2 * np.pi * 5.3 * t) + 0.010 * np.sin(2 * np.pi * 8.9 * t)
    for a, b, g in [(P("D", 2), P("A", 2), 0.36), (P("A", 3) * 1.01, P("E", 3), 0.40)]:
        f = sweep(a, b, 1.35) * wobble
        m.add(lp(drive(harm(f, 1.35, saw_amps(18)), 2.4), 2600) * swell, 0, g)
    m.add(moving_band(noise(1.35, rng), (500, 3200)) * swell, 0, 0.80)
    m.add(modal(P("D", 3), 0.5, PLATE, rng, 0.5), 0.98, 0.45)
    m.add(thump(90, 38, 0.4, 0.12), 0.98, 0.70)
    return room(m.out(), 0.7, 0.20)


@sfx("field_hold", "ui")
def field_hold(rng, v):
    """a field of the dock holds the ship: soft, it is no hit and no mistake. Two low notes that stay open, like a question, over the hum of the field."""
    m = Mix(0.6)
    t = T(0.5)
    hum = lp(drive(harm(np.full_like(t, P("D", 3)) * (1.0 + 0.006 * np.sin(2 * np.pi * 9.0 * t)), 0.5, saw_amps(10)), 1.5), 1500)
    m.add(hum * smooth(t / 0.02) * smooth((0.5 - t) / 0.35), 0, 0.45)
    m.add(glass(P("A", 4), 0.3, rng, tau=0.2), 0.0, 0.32)
    m.add(glass(P("E", 5), 0.4, rng, tau=0.25), 0.11, 0.30)
    m.add(thump(120, 70, 0.12, 0.04), 0, 0.35)
    return room(m.out(), 0.4, 0.14)


@sfx("dock_door", "entrance")
def dock_door(rng, v):
    """the outer door of the dock comes into view and shuts: a motor that slows down (1.2 s, as the picture does), then the two leaves meet and the lock falls in."""
    dur = 1.7
    m = Mix(dur)
    t = T(1.2)
    motor = lp(drive(harm(sweep(P("D", 3), P("D", 2), 1.2), 1.2, saw_amps(12)), 2.0), 1100)
    m.add(motor * smooth(t / 0.15) * smooth((1.2 - t) / 0.25), 0, 0.34)
    m.add(moving_band(noise(1.2, rng), (1400, 260)) * smooth(t / 0.2) * smooth((1.2 - t) / 0.3), 0, 0.42)
    m.add(thump(105, 36, 0.5, 0.13, 0.8, rng), 1.14, 1.0)
    m.add(crack(0.05, rng, 900, 6000, 0.010), 1.14, 0.55)
    m.add(modal(P("D", 3), 0.5, PLATE, rng, 0.5), 1.15, 0.40)
    m.add(tick(rng, 2600, 0.0012), 1.30, 0.45)
    m.add(modal(P("A", 4), 0.25, PLATE, rng, 0.2), 1.30, 0.20)
    return room(m.out(), 0.8, 0.20)


@sfx("dock_open", "entrance")
def dock_open(rng, v):
    """the door opens and space is behind it: the bolts let go, the leaves slide apart (0.7 s), the air rushes out and a wide fifth stands in the light."""
    dur = 2.2
    m = Mix(dur)
    for k in range(3):
        m.add(thump(130 - 12 * k, 46, 0.2, 0.06), 0.05 * k, 0.55)
        m.add(tick(rng, 2200 + 300 * k, 0.0015), 0.05 * k, 0.40)
    t = T(1.5)
    m.add(moving_band(noise(1.5, rng), (500, 5200)) * smooth(t / 0.35) * smooth((1.5 - t) / 0.9), 0.12, 0.62)
    slide = lp(drive(harm(sweep(P("D", 2), P("A", 2), 0.8), 0.8, saw_amps(12)), 1.8), 1000)
    m.add(slide * smooth(T(0.8) / 0.1) * smooth((0.8 - T(0.8)) / 0.3), 0.10, 0.34)
    for name, octave, delay, g in [("D", 4, 0.40, 0.26), ("A", 4, 0.46, 0.24), ("E", 5, 0.54, 0.18)]:
        m.add(glass(P(name, octave), 1.3, rng, tau=0.9), delay, g)
    m.add(shimmer(1.2, rng, 3500, 9000, 14, 0.7, 0.1), 0.45, 0.45)
    return room(m.out(), 1.1, 0.24)


@sfx("rift_open", "entrance")
def rift_open(rng, v):
    """the space cracks (1 s, as the picture does): a crack runs across the sky as a row of small breaks, then the two halves stand side by side, a dark fifth and a bright one."""
    m = Mix(2.0)
    for k in range(9):
        at = 0.62 * (k / 8.0) ** 1.5
        m.add(crack(0.05, rng, 1200 + 260 * k, 9000, 0.007), at, 0.28 + 0.05 * k)
        m.add(tick(rng, 2400 + 220 * k, 0.0012), at + 0.01, 0.22)
    m.add(thump(120, 38, 0.6, 0.15, 0.8, rng), 0.64, 0.95)
    t = T(1.1)
    dark = lp(drive(harm(np.full_like(t, P("D", 2)), 1.1, saw_amps(12)), 2.0), 900)
    m.add(dark * smooth(t / 0.05) * smooth((1.1 - t) / 0.8), 0.64, 0.34)
    for name, octave, g in [("A", 4, 0.22), ("E", 5, 0.20)]:
        m.add(glass(P(name, octave), 1.1, rng, tau=0.7), 0.66, g)
    m.add(shimmer(0.9, rng, 4000, 10000, 12, 0.6, 0.1), 0.64, 0.35)
    return room(m.out(), 1.0, 0.22)


@sfx("rift_turn", "entrance")
def rift_turn(rng, v):
    """the crack turns over (3.3 s in the picture, the sound covers the first half): a heavy thing begins to move. A latch, then a low sweep of air that swells and passes."""
    m = Mix(1.9)
    m.add(tick(rng, 1800, 0.0016), 0.0, 0.45)
    m.add(modal(P("D", 4), 0.3, PLATE, rng, 0.3), 0.0, 0.28)
    t = T(1.7)
    swell = smooth(t / 0.9) * smooth((1.7 - t) / 0.7)
    m.add(moving_band(noise(1.7, rng), (420, 2800)) * swell, 0.04, 0.55)
    low = lp(drive(harm(sweep(P("D", 2), P("A", 2), 1.7), 1.7, saw_amps(10)), 1.8), 800)
    m.add(low * swell, 0.04, 0.32)
    return room(m.out(), 0.8, 0.18)


@sfx("rift_close", "entrance")
def rift_close(rng, v):
    """the duel is won and the crack closes: everything runs back into one point, a short breath, then an open chord. The bullets that were left fall as glass."""
    m = Mix(2.3)
    t = T(0.6)
    m.add(moving_band(noise(0.6, rng), (900, 6000)) * smooth(t / 0.5) * smooth((0.6 - t) / 0.04), 0, 0.50)
    m.add(thump(140, 44, 0.45, 0.12, 0.8, rng), 0.62, 0.85)
    for name, octave, delay, g in [("D", 4, 0.62, 0.26), ("A", 4, 0.66, 0.24), ("D", 5, 0.72, 0.20), ("E", 5, 0.80, 0.16)]:
        m.add(glass(P(name, octave), 1.4, rng, tau=0.9), delay, g)
    m.add(shimmer(1.2, rng, 3500, 9500, 18, 0.7, 0.1), 0.10, 0.42)
    return room(m.out(), 1.1, 0.24)


@sfx("turret_fire", "hit", 2)
def turret_fire(rng, v):
    """a deck gun of the cruiser: small for the size of the ship, it is heard often. A knock, a bolt that falls, the recoil of the mount."""
    m = Mix(0.26)
    impact(rng, dur=0.24, snap=(1200, 7000, 0.006, 0.80), body=([170, 150][v], 60, 0.040, 0.80), bolt=([1500, 1320][v], 260, 0.10, "saw", 0.30), m=m)
    m.add(modal([420.0, 380.0][v], 0.12, PLATE, rng, 0.2), 0.05, 0.16)
    return fit(m.out(), 0.24) * env(0.24, 0.0005, None, 0.06)


@sfx("cruiser_horn", "entrance")
def cruiser_horn(rng, v):
    """the bridge comes up: the horn of a very large ship. Two brass notes a fifth apart, the second one enters late, and the weight of the hull under them."""
    dur = 1.7
    m = Mix(dur)
    for name, octave, at, length, g in [("D", 3, 0.0, 1.35, 0.55), ("A", 3, 0.32, 1.05, 0.50), ("D", 4, 0.32, 1.05, 0.22)]:
        t = T(length)
        swell = smooth(t / 0.10) * smooth((length - t) / 0.40)
        f = np.full_like(t, P(name, octave)) * (1.0 + 0.004 * np.sin(2 * np.pi * 4.7 * t))
        m.add(lp(drive(harm(f, length, saw_amps(16)), 1.8), 2400) * swell, at, g)
    m.add(moving_band(noise(1.3, rng), (300, 1100)) * smooth(T(1.3) / 0.3) * smooth((1.3 - T(1.3)) / 0.5), 0, 0.30)
    m.add(thump(80, 40, 0.5, 0.16), 0.0, 0.60)
    return room(m.out(), 0.8, 0.22)


@sfx("cruiser_break", "big")
def cruiser_break(rng, v):
    """the reactor goes up and the hull breaks: the big blast, seven smaller ones that run away along the hull (0.117 s apart, the blasts of the picture), then the keel bends and sinks."""
    dur = 2.6
    m = Mix(dur)
    impact(rng, dur=0.8, snap=(700, 8000, 0.018, 1.0), body=(120, 32, 0.18, 1.0), debris=(500, 1200, 7000, 0.25, 0.35), m=m)
    m.add(moving_band(noise(0.8, rng), (6000, 250)) * env(0.8, 0.003, 0.22, 0.12), 0.0, 0.95)
    for k in range(1, 8):
        g = 0.62 - 0.045 * k
        m.add(thump(130 - 6 * k, 44, 0.22, 0.06), 0.117 * k, g)
        m.add(moving_band(noise(0.22, rng), (5200 - 350 * k, 350)) * env(0.22, 0.002, 0.06, 0.05), 0.117 * k, g)
    t = T(1.3)
    bend = lp(drive(harm(sweep(P("A", 3), P("D", 2), 1.3) * (1.0 + 0.015 * np.sin(2 * np.pi * 6.1 * t)), 1.3, saw_amps(14)), 2.2), 1900)
    m.add(bend * smooth(t / 0.25) * smooth((1.3 - t) / 0.7), 0.95, 0.38)
    m.add(moving_band(noise(1.3, rng), (1600, 200)) * smooth(t / 0.2) * smooth((1.3 - t) / 0.8), 0.95, 0.50)
    for _ in range(10):
        m.add(modal(float(np.exp(rng.uniform(np.log(300), np.log(1800)))), 0.3, PLATE, rng, 0.3), float(rng.uniform(0.3, 1.8)), float(rng.uniform(0.06, 0.16)))
    return room(m.out(), 1.0, 0.24)


@sfx("rival_twin", "entrance")
def rival_twin(rng, v):
    """THE SECOND RIVAL ARRIVES (wave 5, the duel of the twins). Version 9: a WARP-IN, and everything in it is smooth. The twins are the mirror of the theme, so two pure tones
    move towards each other: a BLUE one that glides UP (D4 to D5) and a RED one that glides DOWN (D6 to A5). They never cross - two tones that pass through the same pitch
    beat against each other, and a beat is what the ear hears as rough - they stop a fifth apart, and the fifth (D5 and A5, two pure tones with a breath of their second
    harmonic) blooms and dies away. A soft sub swells under them and a puff of air opens and closes. No brass (a saw sounds like an alarm), no bell (a bell's partials are not
    whole numbers: they beat), no random pings. Nothing above 5 kHz, nothing sharper than a 12 ms attack, and the whole sound is passed through a gentle low-pass."""
    dur = 1.05
    m = Mix(dur)
    glide = 0.42
    t = T(glide)
    swell = smooth(t / 0.30) * smooth((glide - t) / 0.10)
    m.add(np.sin(phase(sweep(P("D", 4), P("D", 5), glide))) * swell, 0.0, 0.42)
    m.add(np.sin(phase(sweep(P("D", 6), P("A", 5), glide))) * swell, 0.0, 0.26)
    m.add(thump(62, 52, 0.7, 0.20) * smooth(T(0.7) / 0.08), 0.0, 0.40)                               # the sub: a soft swell, never a click
    air = moving_band(noise(0.55, rng), (500, 3200)) * smooth(T(0.55) / 0.30) * smooth((0.55 - T(0.55)) / 0.25)
    m.add(air, 0.0, 0.14)
    for name, octave, g in [("D", 5, 1.0), ("A", 5, 0.8)]:                                           # the meeting: a fifth
        f = P(name, octave)
        tone = (np.sin(phase(np.full(n_(0.7), f))) + 0.12 * np.sin(phase(np.full(n_(0.7), f * 2.0)))) * env(0.7, 0.012, 0.28, 0.1)
        m.add(tone, glide - 0.03, 0.36 * g)
    return room(lp(m.out(), 6000), 0.8, 0.20, damp=0.8)

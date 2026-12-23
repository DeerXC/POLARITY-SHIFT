# POLARITY SHIFT — Architecture

C++20 / Direct3D 11 / XAudio2 / Win32. No game engine. The only third-party code in the build is `stb_vorbis` (public domain, Ogg decoding, `src/third_party`); everything else is the Windows SDK.
A 2D horizontal shooter: the ship absorbs bullets of its own polarity (red / blue) and is hurt by the other one.

## Layers

```
main.cpp ─ Game (scene switch, frame loop, fixed 60 Hz step + render interpolation)
│
├─ src/core      platform, rendering and audio (knows nothing about the game)
│   DirectX        device, swap chain (the back buffer is always the size of the screen), the 16:9 game rectangle on any screen shape (GetGameRect), the render size (SetRenderSize)
│   DisplayMath    the arithmetic of the display with no Windows in it: the 16:9 rectangle in any screen, the sizes on offer, the Lanczos scale-down (tested on 19 monitor shapes)
│   Renderer2D     batched sprites / quads / convex polygons, premultiplied alpha, additive draws grouped by texture
│   TextureLoader  PNG -> premultiplied RGBA8 texture with a GPU mip chain (WIC decode, written for this project)
│   PostFx         HDR scene target -> bloom (5-level dual filter) -> grade / lens / danger -> back buffer; fills non-16:9 bars; scales a supersampled picture down
│   TextRenderer   Direct2D / DirectWrite text over the picture
│   DisplaySystem  windowed / full screen, resolutions
│   GameAudio      XAudio2 engine; AudioTables (the mix), AudioFiles (reading), AudioLimiter; AudioLogic / AudioHeat / AudioMap are its plain C++ logic (see "Audio")
│   OggDecode      Ogg Vorbis -> PCM, a thin wrapper round stb_vorbis
│   GameInput, GameSettings, GameTimer, Loc (zh / ja / en tables), Collision, DebugOptions (config.ini)
│
├─ src/game      the shooter
│   Game / GameFlow / GameState / GameSave / scene/*   scenes: title, how to play, records, settings, play, pause, results; the save files
│   GamePlayer, GamePlayerBullet, GameSpecialShot       the ship, its shots, the piercing beam
│   GameEnemy                                7 enemy types: a table of what each starts with, spawning, the update loop
│     EnemyMoves, EnemyRival, EnemyBullets   what each type does; the duel with the rival; the bullets and mines
│     EnemyDraw, EnemyArt                    the drawing; the animation layer (anchors, wind-up light, recoil)
│   GameWave                                 wave script (a table)
│   Tide                                     the emitters and their walls of bullets in wave 2
│   TideGate                                 the scenery of wave 2: the gate that carries the emitters
│   Wrecks                                   the pieces of hull and the fuel cells of wave 3: what they stop, how they break
│   WreckBelt                                the scenery of wave 3, and the shapes of the pieces
│   Cruiser, CruiserDraw                     the ship of wave 4: its deck, its turrets, its bridge
│   Dock, DockDraw                           the launch tunnel of wave 1: the fields that teach the colours, the outer door
│   Rift, RiftDraw                           the divided space of wave 5: the halves, the crack that turns, its dial
│   FieldSigns                               the signs that all waves share: the ring of the colour, the light of a taken wall, the gold corners
│   TimeFlow                                 the clock of the world: hit stop and slow motion
│   Combat                                   absorb / hurt / kill rules, the damage of a shot by its colour
│   Impact                                   hit stop, shake, flash and sound of a kill or a beam, by the weight of the ship
│   RunStep                                  one step of a run, called by the game and by the simulator
│   BeamFx                                   every line of light (see "Beams")
│   GameEffect, GameVfx, GameBackground, ScreenShake   effects in the hard-edged style; the sky
│
├─ src/boss      the three-phase boss ("ARBITER"): GameBoss (state machine, damage), BossPhases (the transformations), BossScheduler (which attack
│                comes next), BossAttacks, BossDrones, BossBullets, BossGeometry + BossMask (where it can be hit), BossSim (what the tests ask), BossDraw,
│                BossWreck + BossWreckDraw (the damage that stays, the ring behind the boss, its end)
│
├─ src/rogue     the roguelite layer (see "The roguelite layer"): modules, picks and routes, the books of what a module did, meta progression, balance tables
│
├─ src/ui        UI: GameHud (battle HUD), GameMenuUi (the menu language "THE SEAM": rows, headers, notices), MenuBackdrop,
│                CutIn (WAVE CLEAR / WARNING cards), SceneFx (screen transitions), UiKit (virtual 1280 x 720 primitives)
│
└─ src/third_party   stb_vorbis
```

Dependencies point down: `ui` and `game` use `core`; apart from the entry point `main.cpp`, `core` never includes `game`, `ui`, `boss` or `rogue`.

### Logic and drawing are separate files

The two biggest systems, the boss and the enemies, are split in two: the files of the behaviour never draw, `BossDraw.cpp` / `EnemyDraw.cpp` draw and never change the game. What the files of a system share (types, numbers, state) is in `BossInternal.h` / `EnemyInternal.h`. The tests link the drawing too, with a renderer that draws nothing, so a change to either half is covered.

## Combat rules and hit feedback

**Colour in attack.** `GameEnemy::IsBigShip` covers the heavy, the turret, the sniper, the elites and the rival. A shot of the opposite colour does `Balance::COUNTER_MUL` times the damage to them, and to the coloured drone of the boss. The piercing beam has no colour and ignores the rule. The colour used is `GameEnemy::ShownPolarity`, the one that is drawn: a turret changes colour before its third volley. When a big ship is destroyed, `Mod::ShatterBullets` turns the enemy bullets of its colour into energy motes.

**Impact.** Shots, the beam and the modules can all destroy an enemy, and all of them call `Impact::Kill`. It decides hit stop, shake, flash, debris and sound together. `Impact` changes no rule of the game.

**Hit stop and slow motion.** `TimeFlow` decides how fast the world runs. The ship stands in that time too, so slowing it takes the ship out of the hands of the player. A *blow* (a big ship falls, the beam fires, the ship is hit) stops the world for 3 to 10 frames (18 for the revive of BACKUP CORE) and is over 6 frames later, the same for all. Small ships do not stop it: they fall too often, and a row of stops looks like a bad frame rate. A *slow* comes only with the last kill of a wave, when there is nothing left to dodge; the camera moves in a little, the colours fade and the music is muffled. What the player does (a switch) and what an enemy begins (a charge) never touches the time. Particles, flashes and the shake run in the time of the screen and go on during a stop. The world still moves in whole steps; the time between two steps is a fraction, and the drawing follows it (see below). A key pressed in a frame without a step is kept for the next one.

**The overload.** After every round of attacks the boss charges a beam for `Balance::OVERLOAD_CHARGE_FRAMES`. Shots that hit the hull wear down the plate next to them (`HitPlates` in `BossScheduler.cpp`), so it takes no exact aim and no energy. All plates broken: the beam is cancelled and the boss is staggered. Some left: the beam is thinner and hurts less by their share. A full piercing beam breaks all of them at once.

A broken overload is one sequence of 110 steps (`UpdateStagger`), inside the window in which the boss resists nothing: the beam runs back into the gun, the charge goes off in the hull (step 7), a piece is torn out, the lights fail and the hull hangs at an angle; 24 steps before the end the engines catch again.

**The damage stays.** `BossWreck.cpp` keeps what the fight leaves behind until the next one. The hull is drawn as a mesh, so a wing tip or a fin can be cut off along a jagged edge and fly away as its own piece; the test for hits leaves out the same area (`PieceGoneAt`). Cracks, burns and smoke open at fixed shares of the life of the boss. Behind the fight stands a ring of 24 segments; every phase and every broken overload breaks some of them.

**The last hit.** `UpdateDefeat` runs in the time of the world: a stop of 32 frames, silence in slow motion, ten blasts that come faster and run to the core, a breath in, the blast, two seconds of afterglow. It is the only place of the fight with slow motion, because the fight is decided. The ship can still move, it does not fire.

**The dock (wave 1).** The first wave teaches absorbing and the switch without a word. Fields of light, hung with bullets of one colour, stand across the launch tunnel. The first has the colour of the ship and runs into it as energy. The next one has the other colour: it holds the ship and does not hurt it, and the lesson waits until the ship has switched. At the end the outer door is shut. It sends more fields, which fill the bar, and its lock breaks under plain shots or at once under the beam. A field goes out after 8 seconds and the door opens after 22, so nothing here can stop a run.

**The rift (wave 5).** A crack divides the space of the duel into a red and a blue half and turns like the hand of a dial. A bullet has the colour of the half it is in, and so have the two rivals (`Rift::Paint`, after everything has moved). Two rules that are known since wave 1 become a question of place: in the half of its own colour the ship absorbs what comes, and a shot that is fired across the crack meets a rival of the other colour, which it hurts more. The crack rests while both rivals are fresh, turns over more often when one is hurt, and never rests when one is alone. It never hurts by itself, white bullets stay white, and it closes with the last rival.

**The keys of the first run.** There is no text in a fight that explains anything. In the first run the HUD draws the bare key next to the ship when it is needed: move and shoot until they have been used, the switch while a field holds the ship, the beam when the bar is full and something can be broken with it (`UpdatePrompts` in `GameHud.cpp`). `tutorial=1` in config.ini says that the beam has been fired once.

**The tide gate (wave 2).** The wave has five parts, played by `GameWave` and `Tide` together: ships while the gate nears; two walls alone; ships between the walls; the elite with walls in pairs; four fast walls if an emitter still stands. Then the camera flies through the gate. Each emitter makes its half of a wall, so breaking one opens that half of the screen. The gate itself is only a picture (`TideGate`). A wall leaves on a beat of the music: `GameAudio::StepsToBeat` moves it by less than one beat. Without music, and in the simulator, the interval is fixed.

**The wreck belt (wave 3).** Pieces of dead hull drift through the fight and are solid for both sides: they stop shots, bullets and the rail of the elite sniper, and a charger that dashes into one breaks. A fuel cell bursts when it is shot. Its blast breaks the hull round it, sweeps bullets away, hurts enemies and sets off the next cell or mine `Wrecks::CHAIN_DELAY` steps later. It never hurts the ship. The wave has the same five parts as the gate: a few pieces while the first ships fly; a cell in a nest of hull and a row of four cells, with no ships; ships between wrecks and cells; the elites; a wall of hull across the whole screen, with a chain of cells in front that opens it. The cells of the scripted parts cannot be set off before they are well on the screen.

**The cruiser (wave 4).** An enemy ship lies along the lower edge of the screen. Its deck is solid: the ship slides along it unhurt (`Cruiser::Floor`), and bullets end on it. The turrets on it are not entries of the enemy array but belong to `Cruiser`; they are red or blue and follow the rule of the big ships, so a shot of the other colour hurts them more and their bullets can be absorbed. The wave has five parts again: ships while the hull rises; a red turret, a blue one and a pair, with no ships; ships and a turret now and then; the elites; the bridge. The bridge has four turrets that fire in turn. While one of them stands, a shield covers the reactor; then the reactor can be shot, blasts run along the hull and it breaks and sinks. A bridge that nobody attacks dives away after 24 seconds, so the wave cannot hang.

**Only what is on the screen can be hit.** Shots, the beam and the modules all ask `GameEnemy::CanBeHit`, which is false until the middle of an enemy is on the screen.

**What a colour means in a fight.** The same colour has the same meaning everywhere. The values are in `core/GameColor.h`, one for each meaning:

| colour | meaning | examples |
|---|---|---|
| red, blue | polarity | bullets, the ship, walls of the tide |
| white line or ring from an enemy | it cannot be absorbed: dodge | needles, lasers, the charge of the overload |
| gold | a chance or a reward of the player | a full bar, plates of the overload, frames round a target, the ring of a perfect switch |
| white flash on an object | it was hit | ships, plates |
| pale blue hexagon | a shield that holds shots off | elites, the core, AEGIS |
| grey noise at the edges of the screen | the HP are low; no colour, since red is a polarity | `postfx.hlsli` |

**What a shape means.** A ring that closes counts down to something; a ring that opens says that it has happened. Four gold corners say *shoot this*, and the place where an enemy attack will land has a closing ring and a point instead. A ring round a bullet that changes its colour at the line already has the new colour.

**How hard a thing shakes.** Every shake is one of four steps (`Shake` in `ScreenShake.h`), and the pad rumbles with it: *tick* (a small ship, the start of a beam, a plate), *blow* (a big ship, a hit on the ship, a part of the boss), *heavy* (an elite, the piercing beam, a hit by a beam or a hull, the next phase) and *huge* (the end of the boss).

**One family of sound for one kind of event.** A hull that begins to move is a dash, small (`ChargerDash`) or large (`BossDash`); a protection that breaks is `PlateBreak`, for the plates of the overload and for the shield of an elite; the tide has a sound for each of its moments: a wall charges (`TideCharge`), leaves (`TideWall`), is drawn into the ship (`TideTake`), an emitter bursts (`EmitterBreak`). The wreck belt is dead metal without a note (`WreckHit`, `WreckBreak`, `HullGroan`); only the chain of its cells (`CellBlast`) climbs, with the notes of the kill chain.

**Signs in place of text.** What the player has to do in the middle of a fight is shown by the picture, not by a sentence:

| moment | sign | code |
|---|---|---|
| the boss charges an overload | four bright plates close in round its weak point; a plate that is hit flashes, one that is nearly broken is thin and flickers. With every plate that breaks, the lane of the beam gets narrower. White light along the edges of the screen meets in the middle when the charge is full | `DrawPlates` in `BossDraw.cpp`, `GameHud::DrawOverloadCue` |
| the overload is broken | the hull leans over with its lights out and a gold wash; the bar of the boss turns gold and a gold line under it shows the time left; the engines light up again just before the end | `BossWreckDraw.cpp`, `GameHud::DrawBossBar` |
| the core is behind its shell (phase 3) | a gold frame round the drones that hold the shell; it moves to the core when the shell opens | `DrawCoreShell` in `BossDraw.cpp` |
| a perfect switch | a gold ring and four rays outside the coloured ring of a normal switch | `Mod::DrawWorld` |
| a wall of the tide | while the ship has the wrong colour, a ring in the right one closes in on it and touches it together with the wall | `FieldSigns::Answer` |
| the next wall of the gate (wave 2) | the lamps of the gate have its colour; the light runs from the far frame to the near one while it charges | `TideGate.cpp` |
| a wall was absorbed | the rest of it runs into the ship as light, from both ends | `FieldSigns::Sweep` |
| a fuel cell can be shot (wave 3) | four gold corners and a bright core; a cell that is not armed yet is dark. A line of light runs from a blast to the next link, and a gold ring opens to where the blast reaches | `Wrecks.cpp`, `WreckBelt.cpp` |
| a piece of hull is about to break | bright cracks grow out of its middle | `WreckBelt.cpp` |
| a turret of the cruiser is about to fire (wave 4) | a light in its colour grows at the muzzle; on the bridge only the next one glows | `CruiserDraw.cpp` |
| what holds the shield of the reactor | a thin line runs to every turret that still stands; when the last one falls the shield breaks and four gold corners appear | `CruiserDraw.cpp` |
| the crack is about to turn (wave 5) | the marks of its dial light up from both of its ends, the way it will go | `RiftDraw.cpp` |
| the crack is about to pass over the ship | the ring in the colour that comes, as at a wall of the tide | `FieldSigns::Answer` |
| a field of the dock holds the ship (wave 1) | the field bends round the ship, and the ring in its colour breathes on the hull | `DockDraw.cpp` |
| an emitter can be broken | four gold corners round it; its core shrinks with every hit, and a broken one takes its half of the wall and of the gate with it | `Tide.cpp`, `TideGate.cpp` |

## The roguelite layer (`src/rogue`)

15 modules in three types (absorb, break, survive), with seven hidden pairs (synergies); an elite that is shot down pays a boon (a small run-wide boost, one of three). The run is five waves and a boss; waves 2, 3 and 4 come in one of three formations each (`GameWave`, a table), drawn when the wave begins, and every wave has a place of its own (`game/Dock`, `game/Tide`, `game/Wrecks`, `game/Cruiser`, `game/Rift`); after every wave the ship picks a card.

**Linking cards.** When a card that completes a synergy with a module the ship owns exists, it is on the pick screen with the chance `Balance::LINK_CHANCE_PERCENT`, and always after the route CALIBRATION. The card says what it links to (`LINKS WITH ECHO`; the name of the synergy once it has been found). See `ModulesPick.cpp: PlaceLinkCard`.

**The routes** trade what the ship already has:

| after | choice | what it does |
|---|---|---|
| wave 2 | ELITE FLEET | an extra elite in waves 3 and 4; each one that is shot down pays a boon pick |
| wave 2 | CALIBRATION | no extra elites; the picks of waves 3 and 4 always show a linking card; one more reroll |
| wave 3 | NEW MODULE | one pick of three new modules |
| wave 3 | RESUPPLY | 50 % of the maximum HP repaired and a boon pick, no new module |
| wave 3 | WAGER | pay 30 % of the maximum HP: two new modules |

Every reward is ONE pick as a base, so none of the three is better than the others in every case (`g_BoonQueue`: the last picks of a sequence are boons). `tools/balance_sim/run_report_test.cpp` plays every sequence.

**What a module did is booked** (`ModulesStats.cpp`) and shown on the game over and the clear page (`Mod::DrawModuleReport`): damage (shots), energy (units of the bar) and HP, and a count of what it did (arcs, blocks ...). A module is credited with what would NOT have happened without it: what it does itself (an arc of ECHO, the fire of EMBER, the HP that MEND repairs), and, for the modules that only multiply (AFTERGLOW, FOCUS, BREACH, MOMENTUM, TWIN, OVERFLOW), the part of every hit that would be missing without them. Credits of different modules can overlap, so they do not add up to the total. The simulator prints the same numbers (`SIM_STATS_FILE`).

## Rendering pipeline (one frame)

1. `PostFx::BeginScene` binds the HDR target (R16G16B16A16_FLOAT, the render size: the size of the 16:9 game rectangle, or larger for a supersample).
2. World: background → enemies → boss → effects → enemy bullets → ship, through `Renderer2D` (one draw call per texture / blend run;
   additive draws are order-independent and are grouped by texture: 50–230 batches a frame become a handful).
3. `PostFx::EndScene`: bright-pass → 5 downsamples → 5 upsamples (additive) → composite (exposure, soft shoulder, saturation,
   contrast, tint, vignette, chromatic aberration only as a short kick, grain, danger edge) → back buffer; on a 16:10 / 21:9 screen
   `PSFill` first fills the bars with a dark extension of the picture and the seam hairlines.
4. Text (DirectWrite) on top, at the size of the screen, then Present.

Blending is premultiplied everywhere: `TextureLoader` stores premultiplied texels, `shader_pixel_2d.hlsl` premultiplies the vertex tint, the blend states are `ONE, INV_SRC_ALPHA` (alpha) and `ONE, ONE` (additive).
Shaders are compiled at build time (FxCompile, shader model 5.0) into `.cso` files next to the program: `shader_vertex_2d / shader_pixel_2d` and `postfx_{vs, prefilter, down, up, composite, fill, resample_h, resample_v}` (all from `shaders/postfx.hlsli`).

### Three sizes: output, game, render

- **Output** is the back buffer: the pixels of the window or of the screen. It is never scaled by Windows (a back buffer that is not the size of the window is stretched by the desktop with a plain bilinear filter, which made a 4K picture on a 1440p screen *softer* than a 1440p one: a line one pixel wide came out at a quarter of its brightness). The text is drawn at this size, so it is always sharp.
- **Game** is the largest 16:9 rectangle in the output, in its middle; the rest of a 16:10 or 21:9 screen is filled by `PostFx` (`DisplayMath::GameRect`, shared by the swap chain, the text and the mouse).
- **Render** is the size of the picture of the world. It equals the game rectangle, or is larger (the RESOLUTION setting in full screen, up to twice the screen: a supersample). A larger picture is graded at its size, then scaled down by two Lanczos passes in *linear light* (`PSResampleH`, `PSResampleV`: the graded picture is read as an sRGB texture, the middle target is float, the last pass writes the sRGB encoding with a triangular dither). `tools/balance_sim/display_test.cpp` tests the arithmetic and the filter (`DisplayMath::ResampleAxis` is the CPU twin of the shader).

## Beams (`game/BeamFx`)

The piercing beam of the ship, the beams and the laser of the boss, the rails of the elite sniper and the band of fire that EMBER leaves are all drawn by one module. Two rules keep them readable in a dense fight:

- **The zone is straight and never moves.** A hard core line and two thin rails at the edge of the danger are the hit box; the player reads them.
- **The plasma moves, inside the rails.** A sheath that writhes, two strands (the two polarity colours) braided round the core, pulses that run along it, arcs and sparks. It is all additive and dimmer than a bullet, so a bullet inside a beam is still the brightest thing on the screen.

The look is made of vertex-coloured ribbons and polygons only, with no texture, so it is as sharp as the screen at any resolution.

## Audio

`core/GameAudio.cpp` is an XAudio2 engine; everything that does not need the operating system (curves, fades, ducking, priorities, the music clock, the "heat" of the fight, the colour cross-fade, the limiter) is in plain headers (`AudioLogic.h`, `AudioHeat.h`, `AudioMap.h`) and is unit-tested.

- **Buses.** Effects play into four buses (UI, PLAYER, WORLD, ALERT) with their own ducking: an alert lowers the world for a moment so that it is heard through the music. A voice budget drops the least important sounds first (Critical / High / Normal / Low).
- **Music.** Ogg Vorbis, decoded once into memory. A battle track is layers of one piece: the foundation, a blue face, a red face and a peak. A "heat" director (driven by what happens in the fight, with a floor that depends on the wave and the boss phase) decides which layers play; the blue and red faces are cross-faded by the colour of the ship. Layers come in on the next bar, stingers land on a beat.
- **Care.** A heartbeat and a muffled music at low HP; a look-ahead limiter on the master; recovery when the audio device is lost.
- **The sound itself is generated** by Python scripts (`tools/audio`, see its [README](tools/audio/README.md)): the music (`build_bgm.py`, a score written as code, played by small physical models of instruments) and the effects (`build_sfx.py`, one recipe per sound). One theme (a three-note motto) is transformed for every track, and every tone of every effect is one of D E G A C, the notes that all the keys of the music share. The loudness of every class of sound is measured (A-weighted) and set in the file; `build_sfx.py --check` also compares the pack with the table of the engine.

## Simulation time and headless testing

The game logic runs at a fixed 60 Hz step; rendering interpolates between the last two steps (`GameTimer::Blend`). In slow motion the steps are further apart and the interpolation is stretched with them, so every frame of the display still shows a new position. The logic never reads the clock or the renderer, which is what lets `tools/balance_sim` run the real game code without a window. One step of a run is `RunStep::Advance` (no screens in it); its random numbers are `core/Rng.h`, so a seed is the same game on every platform.

## Tools (`tools/`)

`make -C tools test` builds and runs the tests with any C++20 compiler (the GitHub workflow in `.github/workflows` does it on every push).

**Tests and simulation**

| tool | what it does |
|---|---|
| `balance_sim` (`sim_main`, `sim_bot.h`) | plays whole runs with the real game logic and a bot. The step of a run is `game/RunStep`, the same code that `PlayScene` calls, not a copy. `sim --selftest` (in `make test`) checks what the measurements stand on: a run depends on its seed only, every hit has a source, neighbouring seeds are different games |
| `balance_sim/balance.py` | every measurement in one tool: the three bots, the value of each module, who takes the HP of the ship, this version against other numbers or an older commit (paired seeds, 95 % intervals), a real player's log next to the bots |
| `boss_hit_test`, `boss_p2_test`, `boss_score_test` | the real boss, frozen or driven: every phase can be hurt by plain shots; the drones of phase 2; the score that the boss pays by its bar |
| `step_b_test`, `pick_test`, `boon_test`, `module_fx_test` | the waves, the elites and the twin rivals; the module picks; the boons; the state behind the module effects |
| `rank_test` | the rank of a cleared run (`game/ClearRank.h`): the limits of the letters, and that playing better never costs points |
| `perfect_test` | the perfect switch: what counts, what does not (no danger, a mashed key), and that a key pressed in slow motion is not lost |
| `run_report_test` | the books of the modules (damage, energy, HP: what each one did and what it only made bigger), PULSE on a switch of colour, the cards that lead to a synergy, every route and reward sequence |
| `abandon_test`, `save_test` | a run that is left keeps its score; the real save code against files |
| `display_test` | the display arithmetic on 19 monitor shapes (1366 x 768 to 5120 x 1440, 16:10, 21:9, portrait): the game rectangle, the sizes on offer, the mouse, and the filter of the scale-down |
| `audio/test_audio_logic`, `audio/test_heat_floor` | the plain C++ part of the audio engine |
| `audio/engine_test` | the real `GameAudio.cpp` on a mock of XAudio2 that mixes: routing, ducking, heartbeat, the layers that wait for a bar, the limiter |

**Generators** (Python; the results are committed, so none of them is needed to build or play)

| tool | what it makes |
|---|---|
| `audio/build_bgm.py`, `audio/build_sfx.py` | the music and the sound effects (see "Audio") |
| `make_galaxy.py` | the Milky Way of the background: a simulated spiral galaxy, ray-marched, drawn in three flat tones (`galaxy.png`) plus its brightest stars (`GalaxyStars.h`) |
| `make_enemy_glow.py` | splits every enemy sprite into a neutral hull and an emissive layer, which the game draws additively in the colour of the enemy (so its plating is red or blue like its bullets and can pulse) |
| `make_wordmark.py` | the letters of the POLARITY SHIFT logo as convex polygons (`WordmarkGlyphs.h`), with a check that no two pieces of a letter overlap |
| `make_icon.py` | the icon of the program (`res/icon.ico`) from the emblem of the game |
| `fonts/subset_fonts.py` | cuts every font down to the characters that the game can show (all its text is in `assets/lang`) |

The source images of the sprites (the models and their renders) are not in this repository.

## Conventions

- Coordinates: the world is normalized (-1..1, y up, `ASPECT = 9 / 16`); UI is virtual 1280 × 720 px (y down) mapped by `UiKit`.
- Private state lives in an anonymous namespace in the `.cpp`; headers expose functions only. The one exception is what the files of the boss and of the enemies share (`BossInternal.h`, `EnemyInternal.h`).
- Balance numbers and the switches of the game (for example `CHALLENGES_ENABLED`, `PRACTICE_SCORES`) live in `rogue/Balance.h`; asset paths in `core/AssetManager.cpp`; texts in `assets/lang/*.txt`.
- Format: `clang-format` 22.1.3 with the `.clang-format` of the repository (Allman braces, 4 spaces, 180 columns); `.clang-format-ignore` lists `src/third_party` and the generated headers. CI checks it. Visual Studio formats with the same file (Ctrl+K, Ctrl+D).

## Known issues

- The process is DPI aware for the system, not per monitor: a window dragged to a screen with another scaling is stretched by Windows.
- The simulator's bot fires TWIN's half beam by a fixed rule and dodges white bullets so well that DEFLECT is worth little to it: those two cards are judged by the numbers of the report in play as much as by the bot (`tools/balance_sim/README.md`: what the bots do not do).

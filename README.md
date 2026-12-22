# POLARITY SHIFT

**Absorb bullets of the ship's own colour. Dodge the others.**

[![CI](https://github.com/DeerXC/POLARITY-SHIFT/actions/workflows/ci.yml/badge.svg)](https://github.com/DeerXC/POLARITY-SHIFT/actions/workflows/ci.yml)

English | [简体中文](README.zh-CN.md) | [日本語](README.ja.md)

![Title screen](docs/title.jpg)

| | |
|---|---|
| ![Wave 3](docs/wave.jpg) | ![The boss, phase 2](docs/boss.jpg) |

A 2D horizontal shooter written from scratch in C++20 with Direct3D 11 and XAudio2. About 37,000 lines of C++ and no game engine. The only third-party code is `stb_vorbis` (public domain).

## Gameplay

The ship is **red or blue** (`C` switches). Bullets of its own colour are **absorbed** and become energy; bullets of the other colour hurt. A switch at the last moment before a hit is a **perfect switch**, with slow motion, bonus energy and score. A full bar fires the **piercing beam**, which breaks armour.

The colour also matters in attack. Big ships take 50 % more damage from the opposite colour, but their bullets hurt in that colour. When one is shot down, its bullets on the screen turn into energy.

A run is five waves and a boss with three phases (ARBITER). Waves 2 to 4 have three formations each, so runs differ. In the middle of these waves, two emitters push walls of bullets across the whole screen; the only way through is to switch to the colour of each wall.

After each wave the player picks one of three modules, out of 15, some of which work together. Elites pay a smaller boost. Shards from a run buy permanent unlocks in the hangar. The boss can be practised separately. The game is available in Chinese, Japanese and English.

| Action | Key |
|---|---|
| Move | `W` `A` `S` `D` / arrow keys / mouse |
| Shoot | `Space` |
| Switch polarity | `C` |
| Piercing beam | `V` |
| Tactic | `Shift` |

Keys, mouse and gamepad buttons can be rebound in the settings.

## Engineering highlights

- **Custom renderer (Direct3D 11).** A batched 2D renderer with premultiplied alpha, an HDR scene target with dual-filter bloom, and a 16:9 game area on any screen shape.
- **Audio engine (XAudio2).** Four buses with ducking, voice priorities, a look-ahead limiter and recovery when the audio device is lost. The music has layers that follow the intensity of the fight and the colour of the ship.
- **Generated audio.** Python scripts generate the music and all 64 sound effects. The tracks share one three-note motif, and the effects use only D, E, G, A and C, which fit every track.
- **Hit feedback by weight (Impact, TimeFlow).** Hit stop, shake, flash and sound of a kill depend on the size of the destroyed ship. Slow motion interpolates between the steps of the logic, so it stays smooth at any speed.
- **Beams (BeamFx).** One module draws every beam in the game. The hit zone is straight and fixed; the animation stays inside it and is dimmer than a bullet.
- **Game logic that runs without a window.** Bots play thousands of runs with the real game code to measure a balance change. The results are in the [balance report](docs/balance-report.md). Automated tests cover the boss, the waves, the modules and the save files.

More detail: [ARCHITECTURE.md](ARCHITECTURE.md).

## Build and play

Requirements: Windows 10 / 11 (x64), Visual Studio 2026 with *Desktop development with C++* (toolset v145), Windows SDK 10.0.26100.0.

1. Open `GE_06.slnx`.
2. Select **x64 / Release** and press `F5`.

A built version is also available: every successful run of [GitHub Actions](https://github.com/DeerXC/POLARITY-SHIFT/actions/workflows/ci.yml) has a **POLARITY-SHIFT-win64** artifact (GitHub sign-in required). The program in it is `x64/Release/GE_06.exe`.

The build compiles the shaders and copies `assets/` next to the program. Python is not needed to build or play: the generated audio is already in `assets/`. Saves (`save.dat`, `history.dat`, `meta.sav`) and `config.ini` are written next to the exe.

## Tests and tools

```
make -C tools test        # build and run every test
make -C tools sim         # the balance simulator (200 runs of a bot)
```

The tests build with g++ on Linux (this is what the GitHub Actions workflow runs). On Windows, use WSL or MSYS2.

The audio and the sky are made by Python scripts (Python 3.12, `numpy`, `scipy`, `soundfile`; `Pillow` for the sky; `ffmpeg` is optional). The rules the sound follows are in [tools/audio/README.md](tools/audio/README.md).

```
python tools/audio/build_sfx.py --check     # render and measure every sound effect
python tools/audio/build_bgm.py --check     # analyse every score
python tools/audio/build_sfx.py             # write assets/audio/se
python tools/audio/build_bgm.py             # write assets/audio/bgm (about 8 minutes)
python tools/make_galaxy.py --png assets/textures/effects/galaxy.png --stars src/game/GalaxyStars.h   # the Milky Way of the background
```

## Repository layout

```
src/core    window, Direct3D 11, rendering, XAudio2, input, settings
src/game    player, enemies, waves, combat, effects, scenes
src/boss    the three-phase boss
src/rogue   modules, meta progression, balance numbers
src/ui      HUD, menus, transitions
shaders/    HLSL
assets/     textures, fonts, music, sound effects, translations (zh / ja / en)
tools/      tests, the balance simulator, the audio, sky and art generators
```

## Design and verification

Game design, art direction and balancing are by the author. The tests and the simulator in `tools/` check that the game behaves as designed.

## Credits and license

- **Source code** (`src/`, `shaders/`, `tools/`): MIT, see [LICENSE](LICENSE).
- **Art, music and sound effects** (`assets/`, except the fonts): © DeerXC, all rights reserved. The music and the sound effects are generated by the scripts in `tools/audio`; the scripts are MIT, the generated files are not.
- **Fonts** (`assets/fonts`): Chakra Petch, Dela Gothic One, M PLUS 1, Noto Sans SC and Smiley Sans, each under the SIL Open Font License. The license text of each font is next to it.
- **`stb_vorbis`** (`src/third_party`): public domain, by Sean Barrett.
- The visual style is inspired by the key art of *Persona 3 Reload* and *Persona 5 Royal*. No asset, font, logo or music of those games is used, and this project is not affiliated with ATLUS or SEGA.

# Dethrace

[![Workflow](https://github.com/dethrace-labs/dethrace/actions/workflows/workflow.yaml/badge.svg)](https://github.com/dethrace-labs/dethrace/actions/workflows/workflow.yml)
[![Twitter](https://badgen.net/badge/icon/twitter?icon=twitter&label)](https://twitter.com/dethrace_labs)
[![Discord Carmageddon server](https://badgen.net/badge/icon/discord?icon=discord&label)](https://discord.gg/f5StsuP)

Dethrace rebuilds the 1997 driving game [Carmageddon](https://en.wikipedia.org/wiki/Carmageddon) in C to run natively on modern systems. You can try the updated driving physics on three built-in maps without any original game files.

## What's new

The optional launcher lets you switch between **Classic** and **Modern** on the **Play** tab. Modern enables the upgrades below. Tune individual settings to create a **Custom** preset. Switching presets preserves your controller mappings.

- **Driving** — Modern single-player handling uses faster steering and a fixed 50 Hz physics step. Adjust steering sensitivity and self-centring speed, or toggle suspension damping and impact rebound independently.
- **Controllers** — SDL 3 supports menu navigation, remappable analog steering and trigger pedals. Set separate vibration strengths for collisions, rough terrain and wheel slip.
- **Chase camera** — Choose Classic, Modern or Cinematic. Adjust how far the camera looks ahead and how much it stabilizes pitch. Use the right stick to orbit the car when steering with the left stick.
- **Display** — Choose a monitor, window mode, frame cap and vertical sync. The software renderer offers longer draw distances, mipmapping and optional bilinear filtering for track textures, vehicle shadows, headlights, brake glow and explosion flashes. The external view also supports widescreen resolutions with wider horizontal framing.
- **Race HUD** — In single-player software rendering, the Modern HUD adds a high-contrast timer, lap and checkpoint information and digital instruments. Adjust the scale and screen-edge inset.

## Quick start

Run `python3 launcher.py` (Windows: `py launcher.py`) beside the executable. The launcher requires Python 3.8+ with Tk. From a source checkout, run `python3 tools/launcher.py` and select the built executable when prompted.

Choose **Modern** on **Play**, then open **Test Drive** to try the handling upgrades. For original races, choose **Carmageddon** or **Splat Pack** on **Play** and select **Play game**. The launcher checks common Steam and GOG locations and remembers a separate folder for each edition.

[Configuration guide](docs/CONFIGURATION.md) · [Build instructions](#building) · [Modernization roadmap](ROADMAP.md)

## Test Drive

Select **Test Drive** in the launcher. Choose a map, 0–7 AI opponents, their pace and a frame cap. **Start Test Drive** saves those choices and starts a session with your Handling settings. The launcher stays open so you can switch maps after exiting. No original game files are required.

| Map | What to try |
| --- | --- |
| Derby Bowl | Ram opponents with your reinforced nose and protect your sides and rear. Impacts cost health. At zero health a car is out. The last car running wins. Choose zero rivals for free practice. |
| Figure Eight | Follow the dashed line around both loops. The two lanes cross at ground level, so watch for side impacts. |
| Test Oval | Take the left lane for the orange jump or pass on the right. Try the bumps on the outside of the return straight. |

The two race circuits time laps and count impacts without eliminating cars. AI cars follow the course and try to reverse out of jams. In the derby they predict their targets' motion and charge. A stranded bot gets five seconds to recover before retirement in the derby or repositioning on a circuit.

You can also launch directly from the repository root with all three upgrades on.

```sh
./build/dethrace --circuit --map derby --ai 5 --pace 1 --fps 60
./build/dethrace --circuit --map eight --ai 7
./build/dethrace --circuit
```

The map names are `oval`, `eight` and `derby`. The oval defaults to solo and the other maps default to five opponents. Pace values are 0 (slow), 1 (normal) and 2 (fast). Frame caps are 30, 60 and 120 fps.

| Control | Action |
| --- | --- |
| WASD or arrows | Accelerate, brake, reverse and steer |
| Space | Handbrake |
| R | Restart the round or reset the grid |
| B / I | On the oval, start at the bumps or facing a wall |
| C / M | Switch all three upgrades off or on |
| 1 / 2 / 3 | Toggle Modern steering, suspension damping or impact response individually |
| F | Cycle the frame cap through 30, 60 and 120 fps |
| Esc | Exit |

Modern steering also accepts the left stick, right trigger for throttle, left trigger for braking and the south button for the handbrake. The circuit uses default controller bindings. Changes made while driving last for the session.

Test Drive uses generated cars and tracks with the game's driving, suspension, tyre, wall and car-to-car collision systems. It has its own AI, chase renderer and impulse-based derby scoring. It skips model deformation, crash rewards and audio. Add `--test` for a headless driving check.

## Building

### Dependencies

Dethrace builds with CMake and requires SDL 3.2 or newer. Install the SDL 3 development package or SDK before configuring.

macOS:

```sh
brew install sdl3 cmake
```

Debian 13 and other Debian-based distributions that provide SDL 3:

```sh
apt-get install libsdl3-dev cmake
```

On Windows, use an SDL 3 development SDK that matches your target architecture. If CMake cannot find it, set `CMAKE_PREFIX_PATH` to the SDK directory.

### Clone

Dethrace uses [git submodules](https://git-scm.com/book/en/v2/Git-Tools-Submodules), so we must pull them after the initial clone:

```sh
git clone https://github.com/dethrace-labs/dethrace
cd dethrace
git submodule update --init --recursive
```

### Build

From the repository root, configure and build with CMake.

```sh
cmake -S . -B build
cmake --build build
```

## Running the game

Dethrace does not ship with the original race content. You'll need access to the data from the original game. If you don't have an original CD then you can [buy Carmageddon from GoG.com](https://www.gog.com/game/carmageddon_max_pack).

`dethrace` also supports the various freeware demos:

- [Original Carmageddon demo](https://rr2000.cwaboard.co.uk/R4/PC/carmdemo.zip)
- [Splat Pack demo](https://rr2000.cwaboard.co.uk/R4/PC/splatdem.zip)
- [Splat Pack Xmas demo](https://rr2000.cwaboard.co.uk/R4/PC/Splatpack_christmas_demo.zip)

Dethrace generally expects to be placed into the top level Carmageddon folder. You know you have the right folder when you see the original `CARMA.EXE` there. On Windows, keep `SDL3.dll` beside `dethrace.exe`. The Windows release archive includes the DLL.

### Configuration INI file

Alternatively, you may configure a different Carmageddon directory and settings by providing a [dethrace.ini file](docs/CONFIGURATION.md).

### CD audio

Dethrace supports the GOG cd audio convention. If there is a `MUSIC` folder in the Carmageddon folder containing files `Track02.ogg`, `Track03.ogg` etc, then Dethrace will use those files in place of the original CD audio functions.

<img width="571" alt="Screenshot 2024-09-30 at 8 31 59 AM" src="https://github.com/user-attachments/assets/cec72203-9156-4c2a-a15a-328609e65c68">

## Reverse engineering progress

<img width="50%" src="https://raw.githubusercontent.com/dethrace-labs/reccmp-report/refs/heads/main/progress.svg">

## Background

Watcom debug symbols for an earlier internal build [were discovered](http://1amstudios.com/2014/12/02/carma1-symbols-dumped) named `DETHRSC.SYM` on the [Carmageddon Splat Pack](http://carmageddon.wikia.com/wiki/Carmageddon_Splat_Pack) expansion CD release. The symbols unfortunately did not match any known released executable, meaning they were interesting but not immediately usable to reverse engineer the game.

This is what it looked like from the Watcom debugger - the names of all the methods were present but the code location they were pointing to was junk:

![watcom-debugger](http://1amstudios.com/img/watcom-debugger.jpg)

We are slowly replacing the original assembly code with equivalent C code, function by function.

### Is "dethrace" a typo?

No, well, I don't think so at least. The original files according to the symbol dump were stored in `c:\DETHRACE`, and the symbol file is called `DETHSRC.SYM`. Maybe they removed the "a" to be compatible with [8.3 filenames](https://en.wikipedia.org/wiki/8.3_filename)?

## Contributing
See [docs](./CONTRIBUTING.md)

## Changelog

[From the beginning until release](docs/CHANGELOG.md)

## Credits

- CrayzKirk (did the first manual matching up functions and data structures in the DOS executable to the debugging symbols and proved it was possible!)
- The developer at Stainless Software who left an old debugging .SYM file on the Splat Pack CD ;)
- https://github.com/isledecomp/reccmp tooling

## Legal

Dethrace is released to the Public Domain. The documentation and function provided by Dethrace may only be utilized with assets provided by ownership of Carmageddon.

The source code in this repository is for non-commerical use only. If you use the source code you may not charge others for access to it or any derivative work thereof.

Dethrace and any of its' maintainers are in no way associated with or endorsed by SCi, Stainless Software or THQ Nordic.

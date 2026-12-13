# L4D2HatFix

[![Build](https://github.com/shyper/L4D2HatFix/actions/workflows/build.yml/badge.svg)](https://github.com/shyper/L4D2HatFix/actions/workflows/build.yml)

A DashLaunch plugin for modded Xbox 360 consoles (RGH/JTAG). It fixes the endless loading screen that **Left 4 Dead 2 (Title Update 6)** shows with some profiles. It changes no game file, no title update and no profile.

Version 1.0.0

## The problem

With an affected profile, Left 4 Dead 2 hangs on the loading screen right after a storage device is chosen at the start screen. It also hangs when that profile joins split screen. Without a storage device, the game runs.

The trigger is the game's per-profile data, not the save game. In the profile's game data (`454108D4.gpd`, setting `0x63E83FFE`, which the game calls *TitleData2*), byte `0x2B` is `TD2.COUNT.ASSET_L4D2_HAT`. That is the progress counter of the avatar award "L4D2 hat". Every time the profile is loaded, the game reads this counter. If it is 1, the game grants the hat again, because it never learns from the console that avatar awards are already earned. With some profiles, this grant during loading never finishes, and the game waits forever.

## What the plugin does

1. It waits until Left 4 Dead 2 (title ID `454108D4`) is running and its `client_360.dll` is loaded.
2. It compares the 16 instructions of the hat counter's read method (at `0x884A4368`) with the TU6 build.
3. Only if all 16 match, it replaces one instruction in memory:

   | Address | Before | After |
   |---|---|---|
   | `0x884A4398` | `lbz r8, 0x2B(r3)`: read the hat counter | `li r8, 0`: use 0 |

   The hat's read method then behaves like the medkit's. The game does not try to grant the hat during loading.
4. If anything does not match (another title update, another build), the plugin changes nothing.

What it does not do:

- It changes no file on the console: not the game, not the title update, not a profile. The change lives only in memory, while the game runs.
- It does not repair profiles. The counter stays at 1, so the plugin must stay installed. It then covers every profile on the console, split-screen players included.
- It gives no feedback: no log file, no on-screen notification.

Side effect: while the plugin is active, the hat avatar award is not granted at load time. Achievements and all other progress are unaffected.

## Requirements

- An Xbox 360 with RGH or JTAG and DashLaunch.
- Left 4 Dead 2 with **Title Update 6** active. Other versions are recognised and left alone.

## Installation

1. Download `L4D2HatFix.xex` from the [latest release](https://github.com/shyper/L4D2HatFix/releases/latest), or build it yourself (see below).
2. Copy it to the console, for example to `Hdd:\Plugins\L4D2HatFix.xex`.
3. Back up `launch.ini`. In its `[Plugins]` section, put the file into a free slot:

   ```ini
   [Plugins]
   plugin3 = Hdd:\Plugins\L4D2HatFix.xex
   ```

4. Fully restart the console.

**Uninstall:** clear the line in `launch.ini` and restart the console.

The plugin is a system DLL at base address `0x91C80000`. If DashLaunch refuses to load it, another plugin probably occupies the same memory range.

## Tested

On one console (RGH, Aurora, DashLaunch), with a profile that hung reliably (hat counter 1). Before each run, the profile was byte-identical to its original state.

| Plugin | Result |
|---|---|
| active | game loads |
| removed from `launch.ini`, console restarted | game hangs on the loading screen |
| active again | game loads |

Reports from other consoles and profiles are welcome as [issues](https://github.com/shyper/L4D2HatFix/issues). Please leave out personal data such as gamertags.

## Building

Needs Python 3 and Zig 0.15.2. The simplest way to get Zig is the Python package:

```bash
python3 -m pip install ziglang==0.15.2
./build.sh
```

The result is `build/L4D2HatFix.xex`. `ZIG=/path/to/zig` selects a different Zig, and `OUT=…` a different output folder.

Built with Zig 0.15.2, version 1.0.0 is reproducible. Its SHA-256 is:

```
616a922321ada350937aeed887f18983aa76bb3b127c05a2a1ecead2e950e7c9  L4D2HatFix.xex
```

### Continuous integration

`.github/workflows/build.yml` builds the plugin on every push and pull request and uploads `L4D2HatFix.xex` as an artifact. For a tag `v*` (for example `v1.0.0`), it also creates a GitHub release with the XEX and its SHA-256.

## Project layout

| Path | Contents |
|---|---|
| `src/hatfix.c` | the plugin: wait for the game, verify the code, write the patch |
| `src/entry.S` | entry points between the Xbox 360 calling convention and the compiler's, and the kernel and XAM imports |
| `src/plugin.ld` | linker script: code from `0x91C81000`, image base `0x91C80000` |
| `tools/elf2xex/` | ELF-to-XEX2 converter from [jessenic/xsdk](https://github.com/jessenic/xsdk) (MIT) |
| `build.sh` | build script |

## Licences and notes

- The plugin (`src/`, `build.sh`, workflow) is under the MIT licence, see `LICENSE`.
- `tools/elf2xex/elf2xex.py` is © 2026 Mena, under the MIT licence (`tools/elf2xex/LICENSE`).
- The plugin contains no game code. The only game data it holds is the 16 instruction words it compares against before patching (64 bytes).
- Left 4 Dead 2 is a trademark of Valve Corporation, and Xbox 360 is a trademark of Microsoft. This project is not affiliated with either.
- Use at your own risk. Back up your profiles and `launch.ini` before changing anything.

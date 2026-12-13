# L4D2HatFix

[![Build](https://github.com/shyper/L4D2HatFix/actions/workflows/build.yml/badge.svg)](https://github.com/shyper/L4D2HatFix/actions/workflows/build.yml)

A DashLaunch plugin for modded Xbox 360 consoles (RGH/JTAG). It fixes the endless loading screen that **Left 4 Dead 2 (Title Update 6)** shows with some profiles. It changes no game file, no title update and no profile.

Version 1.0.1

## What's new in 1.0.1

- Fixed the kernel import stubs. With 1.0.0, the plugin could fail to start on the console. **If you use 1.0.0, please update.**
- The plugin now writes a short log (see below), so you can check that it is loaded and working. It is limited to 64 KB.
- While the game runs, the plugin keeps checking the patch site and patches again if needed.
- More robust start: the plugin's thread is pinned to a hardware thread, as other plugins do it.
- New installation hint about comments in `launch.ini` (see Installation).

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
4. While the game runs, it keeps checking every 10 ms and patches again whenever the original instruction is back. That covers the loader writing the page again, and the game restarting under the same title ID.
5. If anything does not match (another title update, another build), the plugin changes nothing.

Like other DashLaunch plugins, it writes the instruction directly and then flushes the caches. It does not change memory protection.

**Log:** the plugin appends short lines to `Hdd:\L4D2HatFix.log`, one at boot and one per patch:

```
L4D2HatFix 1.0.1 loaded.
L4D2 TU6 found: hat counter read disabled (patch #00001).
```

- The first line comes right at boot and shows that DashLaunch loaded the plugin, without starting the game. If it is missing after a restart, DashLaunch did not load the plugin (see Installation).
- The patch number counts patches since boot. More than one patch per game start means something wrote the original code back.
- With another game build: `L4D2 started, but not the expected TU6 build. Nothing changed.`
- The log contains no profile data. The patch line is written only after the patch, so the disk can never delay it.
- Once the file is larger than 64 KB, the next boot starts it afresh.

What it does not do:

- It changes no file on the console: not the game, not the title update, not a profile. The change lives only in memory, while the game runs.
- It does not repair profiles. The counter stays at 1, so the plugin must stay installed. It then covers every profile on the console, split-screen players included.
- It shows no on-screen notification. A system thread cannot call `XNotifyQueueUI`.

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
5. Check `Hdd:\L4D2HatFix.log`: it should end with `L4D2HatFix 1.0.1 loaded.`

**Comments in `launch.ini`:** DashLaunch only treats lines starting with `;` as comments. A line like `#plugin2 = …` still counts, and if the same key appears more than once, the first one wins. So an old `#plugin2 = …` line above your new `plugin2 = …` line silently replaces it. Comment out old entries with `;`, or use a slot number that appears nowhere else in the file.

**Uninstall:** clear the line in `launch.ini` and restart the console.

The plugin is a system DLL at base address `0x91600000`, in the gap between the system modules `hud.xex` and `ximecore.xex` that other plugins report as free on kernel 17559 (the range `0x91B00000`-`0x91E70000` is crowded). If DashLaunch does not load it although `launch.ini` is right, another plugin probably occupies the same memory range.

## Tested

On one console (RGH, kernel 17559, Aurora, DashLaunch 3.21), with a profile whose hat counter is 1:

- Without the plugin, this profile hung on the loading screen in several game starts, though not in every one.
- With 1.0.1 loaded by DashLaunch from `launch.ini`, after a cold boot, the log showed the patch and the game loaded.

More reports are welcome, especially with the log attached.

Reports from other consoles and profiles are welcome as [issues](https://github.com/shyper/L4D2HatFix/issues). Please leave out personal data such as gamertags.

## Building

Needs Python 3 and Zig 0.15.2. The simplest way to get Zig is the Python package:

```bash
python3 -m pip install ziglang==0.15.2
./build.sh
```

The result is `build/L4D2HatFix.xex`. `ZIG=/path/to/zig` selects a different Zig, and `OUT=…` a different output folder.

Built with Zig 0.15.2, version 1.0.1 is reproducible. Its SHA-256 is:

```
5d66ef1d2d830c627c602f84ea9f728c113f79770f3a6493728ef0571120adee  L4D2HatFix.xex
```

### Continuous integration

`.github/workflows/build.yml` builds the plugin on every push and pull request and uploads `L4D2HatFix.xex` as an artifact. For a tag `v*` (for example `v1.0.0`), it also creates a GitHub release with the XEX and its SHA-256.

## Project layout

| Path | Contents |
|---|---|
| `src/hatfix.c` | the plugin: wait for the game, verify the code, write the patch |
| `src/entry.S` | entry points between the Xbox 360 calling convention and the compiler's, and the kernel and XAM imports |
| `src/log.h` | appends one line to the log file on the hard disk |
| `src/plugin.ld` | linker script: code from `0x91601000`, image base `0x91600000` |
| `tools/elf2xex/` | ELF-to-XEX2 converter from [jessenic/xsdk](https://github.com/jessenic/xsdk) (MIT) |
| `build.sh` | build script |

## Licences and notes

- The plugin (`src/`, `build.sh`, workflow) is under the MIT licence, see `LICENSE`.
- `tools/elf2xex/elf2xex.py` is © 2026 Mena, under the MIT licence (`tools/elf2xex/LICENSE`).
- The plugin contains no game code. The only game data it holds is the 16 instruction words it compares against before patching (64 bytes).
- Left 4 Dead 2 is a trademark of Valve Corporation, and Xbox 360 is a trademark of Microsoft. This project is not affiliated with either.
- Use at your own risk. Back up your profiles and `launch.ini` before changing anything.

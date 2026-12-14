# MH4U Analog Revamp

Real analog camera control for the right stick in **Monster Hunter 4 Ultimate (USA, update v1.1)**, with an in-game settings page.

**Circle Pad Pro must be turned on in the game's options, or the right stick won't do anything.**

![Camera following the right stick: half tilt, full tilt, diagonal](assets/camera.gif)

*The circle shows the stick position: half tilt, full tilt, diagonals.*

The game supports a right stick (Circle Pad Pro, New 3DS C-stick, or the right stick of an emulator), but treats it as a D-pad: no reaction up to about half tilt, then one fixed speed, along one axis at a time. With this patch:

- turn speed follows how far the stick is tilted, in any direction (360°)
- the camera starts and stops with the stick, without the slow ramp up and drift
- aiming is analog too (checked with a bowgun; the bow has not been tested separately)
- the D-pad, L button recentring, target camera and touch panel camera work as before
- the village camera stays fixed, as in the original game

## Settings

START menu, last page, **Camera** (left from page 1). Down or A enters the list, left/right change a value, B goes back. Changes apply immediately and are kept in `sdmc:/mh4u-analog-camera/config.bin`. The patch never writes to the save data.

| Setting | Range | Default |
|---|---|---|
| Analog Camera | on / off (off = original behaviour) | on |
| Invert X, Invert Y | on / off, on top of the game's own options | off |
| Speed X, Speed Y | 1 to 20 | 10 |
| Aim Speed | 1 to 20 | 6 |
| Deadzone | 0 to 50 % | 10 % |
| Stick Curve | linear, soft, softer: finer control near the centre | soft |
| Smoothing | 0 (none) to 3 (original easing) | 1 |

<img src="assets/settings.png" width="440" alt="Camera page in the START menu"> <img src="assets/aiming.png" width="440" alt="Bowgun aiming">

## Install (Azahar)

Requires the USA version with update v1.1 installed, and **Circle Pad Pro** set to on in the game's options.

1. Download `code.ips` from the [releases page](https://github.com/KingOfPoptart/MH4U-Analog-Revamp/releases/latest), or the zip from [Nexus Mods](https://www.nexusmods.com/monsterhunter4ultimate3ds/mods/18).
2. Copy it to `load/mods/0004000000126300/exefs/code.ips` in the Azahar user folder. (On the PC: right-click the game, *Open Mods Location*.)
3. Start the game normally and load the save from the title screen.

**Save states:** a save state contains the game code from when it was made. Loading one made before the installation runs the game without the patch. Start from the title screen and make new save states.

The patch works together with 3GX plugins and romfs mods; `MH4GMods.3gx` is checked. Only one `code.ips` can be active per game. To uninstall, delete the file.

On a console, Luma3DS loads the same file from `luma/titles/0004000000126300/code.ips` with game patching enabled. This is untested.

## Build

Needs Python 3, `arm-none-eabi-gcc` (devkitARM) and the decompressed `code.bin` of update v1.1, taken from your own copy of the game. It is only read to check that every patched instruction is the expected one.

```
python tools/build.py --code path/to/code.bin --gcc path/to/arm-none-eabi-gcc
```

The result is `build/code.ips`. `--no-code-check` builds without the game code, and without that check. `tools/inject.py` writes the patch into a running game through Azahar's RPC server, for quick tests.

### Releases

GitHub Actions builds every push. When a push to `main` changes `code.ips`, it is published as a new release with the next patch version (v1.0.1, v1.0.2, ...). For a minor or major version, run the *Build and release* workflow by hand.

Each release is also uploaded to Nexus Mods when the repository has the secret `NEXUSMODS_API_KEY` and the variables `NEXUS_FILE_ID` and `NEXUS_MOD_ID` (for the changelog).

The workflow has no game code, so it cannot check the patched instructions. Run the local build with `--code` after changing a `hooks.txt`, and test in the game before pushing to `main`.

## How it works

The patch adds code to unused space at the end of `.text` and to duplicate library functions, without changing the size of the program.

| Address | Change |
|---|---|
| `0x00BFCFD8` | the function behind all manual camera movement. `camera_input()` turns the camera by the stick vector, and calls the original for the D-pad |
| `0x00B20CAC` | end of the aiming code. `aim_input()` replaces the fixed reticle step while the stick is tilted |
| `0x00485714`, `0x005B8554`, `0x005B8560` | right stick clamping. The system library cuts off the inner 28 % of the travel |

Source: `src/camera` (camera and aiming), `src/menu` (settings page and storage), `src/common.h` (settings structure).

This repository contains no game code or data. Monster Hunter is a trademark of CAPCOM; this project is not affiliated with it.

Licensed under the [MIT License](LICENSE).

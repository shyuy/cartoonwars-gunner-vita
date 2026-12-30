<h1 align="center">Cartoon Wars: Gunner – PS Vita port</h1>

<p align="center"><img alt="Cartoon Wars: Gunner" src="extras/livearea/pic0.png" width="640"></p>

An unofficial port of the Android game *Cartoon Wars: Gunner* 1.1.1 to the PS Vita. It loads the game's original ARM library and runs it natively, with the Android parts it needs replaced by Vita versions.

**This repository contains no game files.** You need your own copy of the original 1.1.1 APK.

## Requirements

On the Vita (with custom firmware):

- [VitaShell](https://github.com/TheOfficialFloW/VitaShell), or another way to install a VPK and copy files.
- [kubridge](https://github.com/bythos14/kubridge): put `kubridge.skprx` in `ur0:tai/`, add its path under `*KERNEL` in `ur0:tai/config.txt`, then reboot.
- `libshacccg.suprx` in `ur0:data/`. The game's shaders are compiled on the console with it.

On the PC, to prepare the game data: [CMake](https://cmake.org/download/) 3.18 or newer and a build tool it can use, such as `make` or Ninja. No compiler or VitaSDK is needed for this.

## Installation

The release consists of `cartoonwars_gunner.vpk` and a `CMakeLists.txt` that creates the game data from your APK. If you build the port from source, use the `CMakeLists.txt` in this repository's `release/` folder instead.

1. Put your APK in the same folder as that `CMakeLists.txt`, open a terminal there and run:

   ```sh
   cmake -B build
   cmake --build build
   ```

   To use an APK from somewhere else, add `-DAPK=path/to/game.apk` to the first command.

   Only the original, unmodified 1.1.1 APK is accepted. Its SHA-256 is `8fd90df985bc6bdc2db2ff9fb8df996bf4846bee753b3c7dde152bba1481bf47`.

2. Copy the new `cwgunner` folder to `ux0:data/` on the Vita. When updating, keep your existing `saves` folder.

3. Install `cartoonwars_gunner.vpk` and start the game.

The result should look like this:

```
ux0:data/cwgunner/
├── game.apk
├── libgameDSO.so
├── assets/font/
├── res/raw/
└── saves/
```

## Controls

In battle:

| Button | Action |
|---|---|
| Left stick / D-pad | Move |
| Cross | Move up |
| Square / Circle | Fire left / right |
| Right stick left / right | Fire left / right |
| Triangle | Switch weapon |
| L / R | Skills |
| Start | Pause |
| Select | Back |

Use the touchscreen in menus; Circle and Select go back.

The on-screen joystick and attack slider are hidden, but their touch areas still work.

## Known limitations

- Online features and in-app purchases are not available.
- The game isn't told when the Vita is suspended or you leave to the LiveArea, so pause first.

## Troubleshooting

| Problem | Fix |
|---|---|
| "kubridge.skprx is not installed" | Check the `*KERNEL` entry in `ur0:tai/config.txt` and reboot. |
| "Looks like you haven't installed the data files" or "Missing data file" | Compare `ux0:data/cwgunner/` with the layout above. |
| "This is not the original, unmodified 1.1.1 APK", or the game doesn't accept the APK signature | Use the original, unmodified 1.1.1 APK. |
| Old icon or LiveArea after an update | Delete the bubble and install the VPK again. Data in `ux0:data/cwgunner/` is kept. |

## Building from source

This builds the VPK. To prepare the game data, see [Installation](#installation).

You need CMake 3.21 or newer and the [softfp VitaSDK](https://github.com/vitasdk-softfp) in `~/vitasdk-softfp`. The regular VitaSDK won't work, because the game library uses the softfp ABI.

```sh
git clone --recurse-submodules https://github.com/shyuy/cartoonwars-gunner-vita
cd cartoonwars-gunner-vita
cmake --preset release
cmake --build --preset release
```

The VPK ends up in `build/release/`. Use the `debug` preset for a build with logging. Adding `-DFRAME_DIAG=ON` when configuring also writes display diagnostics to `ux0:data/cwgunner/diag/`.

With `-DPSVITAIP=<address>` set, the `send`, `dump` and `reboot` targets work with a Vita on your network.

| Path | Contents |
|---|---|
| `source/main.c` | Startup, main loop and controls |
| `source/java.c` | Stand-ins for the game's Java code |
| `source/patch.c` | Patches to the game library |
| `source/dynlib.c` | Functions provided to the game library |
| `source/game/` | Audio, dialogs and shader fixes |
| `source/reimpl/`, `source/utils/` | Android compatibility layer and helpers |
| `release/` | CMake build that prepares the game data from the APK |

## Credits

- [TheFloW](https://github.com/TheOfficialFloW) – the original so-loader
- [Rinnegatamante](https://github.com/Rinnegatamante) – vitaGL and so_util
- [v-atamanenko](https://github.com/v-atamanenko) – [soloader-boilerplate](https://github.com/v-atamanenko/soloader-boilerplate), which this port is based on, and FalsoJNI
- [bythos14](https://github.com/bythos14) – kubridge
- GAMEVIL – the original game

## License

The code in this repository is available under the MIT license, see [LICENSE](LICENSE). *Cartoon Wars: Gunner*, its artwork and its name belong to their respective owners. This project is not affiliated with or endorsed by them.

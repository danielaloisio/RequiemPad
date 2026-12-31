# RequiemPad

PS5 (DualSense) and Xbox controller support for *Requiem: Avenging Angel* (1999), via SDL2.
The DLL reads the controller and converts it to keyboard and mouse input while the game is in focus.

## Install

Copy `RequiemPad.ini` and **one** of these to the game folder (where `D3D.exe` is):

- `dinput.dll`: the usual case.
- `RequiemPad.asi`: if there is already a `dinput.dll` there (Ultimate ASI Loader, used by the FOV Fix).

In the game, leave "Mouse Free Look" on and the keys at their defaults (or adjust the INI).

Works with the Steam and GOG versions:

- **Steam:** disable Steam Input for the game (Properties > Controller), or Steam will also
  translate the controller and inputs will be doubled.
- **GOG:** nothing extra to do; GOG Galaxy does not remap controllers. If the game folder already
  has a `dinput.dll`, use `RequiemPad.asi` with an ASI loader instead of replacing it.

## Controls

| Controller | Action | With LB/L1 held |
|---|---|---|
| Left / right stick | Move / look and cursor | same |
| RT/R2 | Fire | Next offensive power |
| LT/L2 | Use offensive power | Previous offensive power |
| RB/R1 | Next weapon | Previous weapon |
| A/Cross | Jump | Enter |
| B/Circle | Crouch | same |
| X/Square | Use/talk | same |
| Y/Triangle, touchpad | Weapon and power menu | same |
| D-pad up | Use defensive power | Next defensive |
| D-pad left | Use maneuver power | Next maneuver |
| D-pad right | Use interactive power | Next interactive |
| D-pad down | Next item | Previous item |
| L3 / R3 | Run/walk / hand | same |
| Start/Options | Menu | Quick load |
| Back/Create | Objective | Quick save |

## Build

Visual Studio 2019+ (always Win32, the game is 32-bit):

    cmake -S . -B build -A Win32
    cmake --build build --config Release

MSYS2 (MINGW32 terminal):

    pacman -Syu
    pacman -S --needed git mingw-w64-i686-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
    ./build-msys2.sh

The output goes to `dist/`. The compiler is the 32-bit one; CMake and Ninja come from UCRT64
because they are only tools and still receive updates there.

MinGW on Linux:

    cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake
    cmake --build build

CMake downloads SDL 2.32.10 and links it statically. `-DREQUIEMPAD_SELFTEST=ON`
creates a virtual controller and the `host.exe` test program; do not use that DLL in the game.

## Troubleshooting

Check `RequiemPad.log`, created next to the DLL.

- **No log appears:** the game did not load the DLL, or the folder is not writable.
- **"waiting for controller" and nothing else:** SDL did not find the controller.
- **Controller connected but nothing happens:** check that the game keys match the INI.
- **Look speed too fast or too slow:** change `LookSpeedX/Y` in the INI; it reloads immediately.

## License

[MIT](LICENSE), copyright (c) 2026 M3t4l. The binaries include [SDL2](https://www.libsdl.org/), under the zlib license. MinGW builds also include the MinGW-w64 runtime; `build-msys2.sh` copies its notices to `dist/`.

This is an unofficial fan project, not affiliated with the developers or publishers of the game. No game files are included.

# GodForge Studio
A native Windows x64 research and conversion tool for the PC version of **God of War (2018)**. It reads your own installed copy, shows characters with the game's original material shaders, plays the original animations with synchronized weapons, and exports to Blender, glTF and Jedi Academy (vanilla, OpenJK, NicJK).

It contains no game data. You need a legally obtained installation. The game folder is only ever read. Do not redistribute exported assets.

## Build
Visual Studio 2022 with the Windows 10/11 SDK, and CMake 3.24 or newer:

    cmake -B build -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release

`build/Release/GodForgeStudio.exe` is the app and `godforge.exe` the command line. Keep the `blender` folder next to the executables when you copy them. The `game` test is skipped when the game is not installed.

## Command line
Run `godforge` without arguments for every command. Examples:

    godforge render kratos --out kratos.png
    godforge export-blender kratos --anim attBladesLight01 --out kratos.blend
    godforge export-ja kratos --profile own --out kratos.pk3
    godforge export-package kratos --out kratos_package
    godforge validate kratos_package
    godforge render-level for200_house --out house.png
    godforge export-level for200_house --radius 25 --out house.glb

Presets: `kratos`, `atreus`, `thor`, `zeus`, `youngkratos`. Any other model is addressed as `<wad> <model>`.

Read [docs/DEVELOPMENT_STATUS.md](docs/DEVELOPMENT_STATUS.md) for what is verified and [docs/KNOWN_LIMITATIONS.md](docs/KNOWN_LIMITATIONS.md) for what is not. No license has been chosen for GodForge's own code yet; third-party licenses are in [docs/THIRD_PARTY_LICENSES.md](docs/THIRD_PARTY_LICENSES.md).

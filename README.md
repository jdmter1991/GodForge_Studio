# GodForge Studio
A native Windows x64 tool for looking at, studying and converting assets from the PC version of **God of War (2018)**. It reads your own installed copy, draws characters and levels with the game's original material shaders, plays the original animations with synchronized weapons and their effects, and exports to Blender, glTF and Jedi Academy.

> **No game data is included.** You need a legally obtained installation. The game folder is only ever read, never changed. Do not redistribute exported assets. This is an unofficial fan project, not affiliated with or endorsed by Sony Interactive Entertainment, Santa Monica Studio, Lucasfilm or Raven Software.

**Status: early version (0.2).** Much works, some things do not: see [what is verified](docs/DEVELOPMENT_STATUS.md) and [known limitations](docs/KNOWN_LIMITATIONS.md).

## What it does
- **Characters** with their original layered materials, hair, beards and fur. Armor pieces and shields are listed under their in-game names and chosen separately, weapons by rank.
- **Animations** with root motion, synchronized weapons, hand poses, cloth and hair motion.
- **Levels** with their own lamps, sun, haze, seasons, reflections and neighboring areas. Any loaded character can walk around in them on the game's own collision, invisible walls and the walls scripts switch included, and Kratos leaves a trail in the snow and pushes grass and reeds aside.
- **Your own textures** in place of any material's color, normal or roughness map.
- **Exports:** GLB, `.blend` and FBX through Blender, Jedi Academy player models (OpenJK, NicJK), combat move data as JSON, and lossless packages for study.
- **Every model of the game** in one searchable list: characters and creatures first, then moving objects and the rest. The list needs the asset index, which takes about a minute to build once.
- **Asset browser** with a searchable index, and a command line for everything.

## Download and start
1. Download `GodForgeStudio-<version>-win64.zip` from [Releases](https://github.com/jdmter1991/GodForge_Studio/releases) and unpack it. Keep the files together.
2. Start `GodForgeStudio.exe`.

Needs 64-bit Windows 10 or 11, a Direct3D 11 graphics card, the PC version of God of War (build GoW-4757534 is the only one tested) and the [Microsoft Visual C++ runtime](https://aka.ms/vs/17/release/vc_redist.x64.exe). `.blend` and FBX export need Blender 4.0 or newer. The program is not signed, so Windows may show a warning.

## Command line
Run `godforge` without arguments for every command. Examples:

    godforge render kratos --out kratos.png
    godforge export-blender kratos --anim attBladesLight01 --out kratos.blend
    godforge export-ja kratos --profile own --out kratos_ja
    godforge export-package kratos --out kratos_package
    godforge validate kratos_package
    godforge render-level for200_house --out house.png
    godforge export-level for200_house --radius 25 --out house.glb

Presets: `kratos`, `atreus`, `thor`, `zeus`, `youngkratos`. Any other model is addressed as `<wad> <model>`; `godforge models wolf` finds both names, and `godforge models --check` tries to load them all.

### Your own textures for a character

Put a project file and its images in a folder of their own under `user_textures`, for example `user_textures/zeus/zeus.godforge.json`. The program looks in the folder named by the `GODFORGE_TEXTURES` variable, in `%LOCALAPPDATA%/GodForgeStudio/user_textures`, and in `user_textures` next to the program or up to four folders above it. A character with such a set loads with it, and the Character panel gets a Textures menu to switch between Custom and Original (GoW 2018). The choice is remembered. On the command line use `--character-textures custom|original`. No textures come with the program.

The easiest way to make the file is Materials > Replace color, then File > Save project. Image names may be relative to the file.

## Build it yourself
Visual Studio 2022 with the Windows 10/11 SDK, and CMake 3.24 or newer:

    cmake -B build -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release

`build/Release/GodForgeStudio.exe` is the app and `godforge.exe` the command line. Keep the `blender` folder next to the executables when you copy them. The `game` test is skipped when the game is not installed.

## Documentation
[Architecture](docs/PROJECT_ARCHITECTURE.md) · [Archives](docs/ARCHIVE_FORMATS.md) · [Resources](docs/RESOURCE_FORMATS.md) · [Skeletons](docs/SKELETON_FORMAT.md) · [Helper joints](docs/RIG_NODES.md) · [Mesh shapes](docs/MESH_SHAPES.md) · [Animations](docs/ANIMATION_FORMATS.md) · [Textures](docs/TEXTURE_FORMATS.md) · [Shaders and light](docs/SHADER_RESEARCH.md) · [Levels](docs/LEVELS.md) · [Physics](docs/PHYSICS.md) · [Combat data](docs/COMBAT_DATA.md) · [Blender](docs/BLENDER_EXPORT.md) · [Jedi Academy](docs/JA_EXPORT.md)

## License
No license has been chosen for GodForge's own code yet, so all rights stay with the author. Third-party licenses are in [docs/THIRD_PARTY_LICENSES.md](docs/THIRD_PARTY_LICENSES.md).

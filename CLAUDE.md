# Working on GodForge Studio
- C++20, CMake, VS2022. Core library `src/{core,archives,resources,physics,render,export,index}`, app `src/gui`, command line `src/cli`, tests `tests/tests.cpp`.
- Verify with `ctest --test-dir build -C Release -j2`. `unit` uses synthetic data; `game` needs an installed copy and takes about 20 seconds.
- The game folder and the Jedi Academy installation are read-only. Never commit game data, renders of game assets, shader binaries or disassembly. `evidence/` and `research/probe/` are ignored for that reason.
- Every parser goes through the bounds-checked `View`; malformed input must throw, never read out of range.
- Unknown data is preserved and reported. Do not invent field meanings, substitute effects, or fake a material.
- NicJK is an export target only. Do not change its gameplay, renderer or saber systems for this tool.
- Do not copy code from repositories without a license; see `docs/RESEARCH_INVENTORY.md`.
- Hair, beard and fur must match their textures in the lit view. Compare `render --view lit` with `--view albedo` after any lighting change.
- Update the matching file in `docs/` when a format fact changes, and separate confirmed facts from guesses.

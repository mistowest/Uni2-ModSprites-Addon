# inbox/ — drop modified characters here

Every valid **Type B variation package** placed in this folder is staged into the Mod the next
time you run the Mod build. Packages are never committed to git: this folder is tracked only
for this README.

## What to drop here

A package is the folder produced by `uni2-sprite build` (or the editor's **Build package**
button), or a `.zip` of one. Current packages use **manifest format 2**:

```
<CharacterFolder>/
  <VariationName>/     <- any folder name; the manifest names the variation
    manifest.json
    sprites/chrNNN.cg         <- battle archive
    sprites/csel_chrNNN.cg    <- optional derived character-select archive
    sprites/ava_chrNNN.cg     <- optional derived network avatar archive
    palette.pal               <- optional
```

Legacy manifest format 1 packages that still carry edited `sprites/NNNN.png` files are also
accepted as input; the Mod build validates them and compiles them to manifest format 2 before
staging.

You can drop either the package folder itself (`<VariationName>/`), the character folder
(`<CharacterFolder>/`), a parent folder containing both, or a `.zip` archive containing them.
Several packages — from different characters or variants of the same character — can be
added at any time.

## How it is validated

1. `tools/assemble_mod.py` checks manifest format 1 or 2, safety flags, allowed targets
   (`data/chrNNN/chrNNN.cg` required first, then optionally `data/_csel/csel_chrNNN.cg` and
   `grpdat/Network/new/avater/ava_chrNNN.cg`, each kind at most once), relative paths, file
   sizes, SHA-256 hashes and sprite metadata against the `.cg` image bounds; format 2 rejects
   PNG files and unknown fields (legacy format 1 is battle-only).
2. If `uni2-sprite` is available, the package is validated again with
   `uni2-sprite package validate` (the authoritative C++ validator: archive parse, sprite
   metadata, optional palette, rejection of unexpected or gameplay files; legacy format 1 also
   verifies the PNG hash/decode/pixel round-trip).
3. Valid inputs are compiled to manifest format 2 (`manifest.json`, `sprites/chrNNN.cg`,
   optional `sprites/csel_chrNNN.cg`/`sprites/ava_chrNNN.cg` and optional `palette.pal`), and
   the compiled package is re-validated.
4. The assembler generates the selectable `.pal` for every valid package, refuses any `.png`
   under `UNI2-IM/Packs/ModSprites` or `UNI2-IM/Palettes`, rejects case-insensitive duplicate
   destinations and never overwrites an unrelated `.pal`.
5. Anything invalid is reported and the Mod build stops before writing the output folder.

The Mod build copies compiled packages to `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/`,
generates one selectable `<Variation>.pal` palette per valid package under
`UNI2-IM/Palettes/<Character>/` (from `palette.pal`, or from the `.cg` embedded palette when
the package has no palette), and stages the hybrid add-on at
`UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`.
The native side's background worker scans `Packs/ModSprites/`, writes `catalog.json` and
`status.json`, keeps generated palettes current without overwriting unrelated `.pal` files,
preloads the selected variation's battle `.cg`, and in battle swaps it in memory through a
shadow palette owner for the side wearing that generated palette. No `.cg` is ever written to
`UNI2-IM/Mods/`; selection, character select, lobby and picker previews stay original, P1 and
P2 can wear different variations of the same character, and stock/foreign palettes keep the
original archive. Choose the generated `<Variation>.pal` in the in-game palette menu;
`menu.lua` adds a read-only **Sprite Variations — Status** window under UNI2-IM's `F1 -> Mod`
launcher cards showing hooks, selection, generated palettes, palette collisions, battle
counters/preload state and diagnostics. No `.cg` is copied over the game's own `data/`
folder by the build.

## Build the Mod

Linux / macOS:

```bash
cmake -S . -B build-addon -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/mingw-i686.cmake \
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --target uni2_modsprites_addon
python3 tools/verify_addon.py build-addon/dist/Uni2-ModSprites-Addon/Uni2ModSpritesAddon.dll

cmake --build build --target uni2-mod
# or
python3 tools/assemble_mod.py --addon-dir build-addon/dist/Uni2-ModSprites-Addon \
  --out dist/Uni2-ModSprites-Addon --zip dist/Uni2-ModSprites-Addon.zip
```

Windows (builds the Win32 add-on + assembles the Mod folder + zip):

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_mod.ps1 -Uni2SpriteCli build\Release\uni2-sprite.exe
```

See [docs/MOD_BUILDING.md](../docs/MOD_BUILDING.md) for the complete workflow, GitHub Actions
release pipeline and installation steps.

## Removing a package

Delete its folder from `inbox/` and rebuild. Existing outputs are skipped unless `--overwrite`
(or the CMake option `-DUNI2_MOD_OVERWRITE=ON`) is used; delete the output folder first to get
a clean Mod without a removed variation.

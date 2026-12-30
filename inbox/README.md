# inbox/ — drop modified characters here

Every valid **Type B variation package** placed in this folder is staged into the Mod the next
time you run the Mod build. Packages are never committed to git: this folder is tracked only
for this README.

## What to drop here

A package is the folder produced by `uni2-sprite build` (or the editor's **Build package**
button), or a `.zip` of one. It looks like:

```
<CharacterFolder>/
  <VariationName>/     <- any folder name; the manifest names the variation
    manifest.json
    sprites/chrNNN.cg
    sprites/NNNN.png
    palette.pal               <- optional
```

You can drop either the package folder itself (`<VariationName>/`), the character folder
(`<CharacterFolder>/`), a parent folder containing both, or a `.zip` archive containing them.
Several packages — from different characters or variants of the same character — can be
added at any time.

## How it is validated

1. `tools/assemble_mod.py` checks the manifest layout, safety flags, allowed targets
   (`data/chrNNN/chrNNN.cg` only), relative paths, file sizes and SHA-256 hashes.
2. If `uni2-sprite` is available, the package is validated again with
   `uni2-sprite package validate` (the authoritative C++ validator: archive parse, PNG/index
   round-trip, optional palette, rejection of unexpected or gameplay files).
3. Anything invalid is reported and the Mod build stops before writing the output folder.

The Mod build copies packages to `UNI2-IM/Palettes/<Character>/<Variation>/` and stages the
hybrid add-on at `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}`.
The native side scans those packages, writes `catalog.json` and materialises the selected
`sprites/chrNNN.cg` into `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`, where UNI2-IM's own
file-override layer loads it. `menu.lua` adds the **Sprite Variations** window under
UNI2-IM's `F1 -> Mod` launcher cards so users can pick the active variation per character;
selection changes are applied live (no game restart). No `.cg` is copied over the game's own
`data/` folder by the build.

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

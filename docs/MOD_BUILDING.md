# Building the Mod and Adding Modified Characters

This guide explains how **Uni2-ModSprites-Addon** assembles the **Mod** for
[UNI2-IM (UNI2-Improvement-Mod)](https://github.com/Zanaylo/UNI2-Improvement-Mod) and how to keep adding
modified characters over time. The release Mod is published by the GitHub Actions workflow
`.github/workflows/release.yml` together with the Windows `.exe` bundle and the Linux AppImage.

## What the Mod is

The Mod is a ready-to-extract folder tree for the game folder (`uni2.exe`), installed alongside a normal
UNI2-IM installation:

```
Uni2-ModSprites-Addon/
  UNI2-IM/
    Addons/
      Uni2-ModSprites-Addon/
        addon.ini                 UNI2-IM add-on manifest (API v7)
        menu.lua                  Sprite Variations menu (UNI2-IM Lua UI, live selection)
        Uni2ModSpritesAddon.dll   native add-on: catalog, validation and .cg/.pal overrides
    Palettes/
      <CharacterFolder>/<VariationName>/
        manifest.json         Type B variation package (manifest format 2)
        sprites/<chrNNN>.cg   full rebuilt sprite archive
        palette.pal           optional palette shipped with the variation
  BUILD_INFO.json             what was built, add-on/package hashes, warnings
  LICENSE, THIRD_PARTY_NOTICES.md
```

- The Mod ships a **hybrid UNI2-IM add-on** (`Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`) built against the UNI2-IM add-on API v7 and its Lua UI API. It installs no
  hooks and never patches UNI2-IM binaries: UNI2-IM's own `AddonManager` loads the menu script and DLL at startup.
- The add-on scans `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/` for valid Type B packages, writes the
  selectable list to `catalog.json` and copies the selected `sprites/chrNNN.cg` to
  `UNI2-IM/Mods/data/chrNNN/chrNNN.cg`, where UNI2-IM's existing file-override layer picks it up. When the package
  declares a valid `palette.pal`, it also synthesizes a 130-row game-counted palette and installs it atomically
  with the `.cg` at `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` (battle palette only; `_csel`/`_coloredit` palettes are
  never touched). Only `.cg`/`.pal` files previously installed by this add-on are replaced or removed; an
  unmanaged `.cg` or `.pal` blocks the pair, and pre-existing files, gameplay data, `.ha6` and `.pat` files are
  never touched. See [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md).
- `menu.lua` adds a **Sprite Variations** window to the UNI2-IM `F1 -> Mod` launcher cards. It lists packages per
  character (invalid candidates show their problem), offers **Use** per variation, **Use none (vanilla)** per
  character, global **Auto** / **None**, an **Enable sprite variations** toggle, **Refresh packages** and a
  per-variation **Diagnostics** button, and writes `Enabled` / `Variation` through the host config API plus
  `apply.request` / `rescan.request` / `diagnostics.request` files. The native DLL watches those requests from its
  frame callback (~400 ms), applies the selection live without restarting the game and exports diagnostics to its
  `diagnostics/` folder. Diagnostics exports run on a low-priority background worker thread; the frame callback
  only dispatches the request and delivers the finished log line and toast, so the game keeps running while the
  images are encoded. The Lua menu only presents `catalog.json` and signals the DLL; validation and
  materialisation stay in the native code.
- The release Mod ships **no variation packages** by default because packages embed rebuilt game `.cg` data
  (~30–143 MB each) that must not be committed or redistributed in this repository. Add characters with the
  `inbox/` flow below (your own local build), or build a Mod zip containing your packages.
- `BUILD_INFO.json` records the staged add-on files, package hashes and layout, and whether any packages were
  included.

## Adding modified characters: the `inbox/` flow

1. Create a variation in the editor (**Build package**) or with the CLI:
   ```bash
   uni2-sprite build --project /path/to/project --out /path/to/packages \
     --id variant --name "Variant" --author "MrWest"
   ```
   The package is written to `/path/to/packages/<CharacterFolder>/<VariationName>/`.
   To start a project directly from a local game installation, use `uni2-sprite game import` (or MCP
   `game_import_character`); to move editable PNGs between machines, use `bundle export`, check with
   `bundle validate` and re-import with `bundle import`.
   See [BUNDLE_TRANSFER.md](BUNDLE_TRANSFER.md).
2. Drop the package folder, a folder containing packages, or a `.zip` of one into `inbox/` at the repository
   root. `inbox/` is git-ignored except for its README, so packages never enter version control.
3. Build the Mod (see below). Every package is validated:
   - **Python structural validation** (`tools/assemble_mod.py`): manifest format 1 or 2 / kind
     `uni2-sprite-variant`, safe slug and folder names, `character.id` = `chrNNN`, safety flags, allowed asset
     target (`data/chrNNN/chrNNN.cg` only), safe relative paths, sizes, SHA-256 of assets, sprites and palette,
     sprite metadata (`id`/`width`/`height`) against the `.cg` image bounds, and rejection of unexpected files
     (for example `.pat`, `.ha6`, scripts or executables). Format 2 rejects PNG files and unknown sprite fields.
   - **Authoritative C++ validation** (`uni2-sprite package validate`) when the CLI is available: re-parses the
     `.cg`, re-checks sprite metadata, palette shape and target restrictions; legacy format 1 also verifies the
     PNG hash/decode/pixel round-trip.
4. Valid inputs are compiled to manifest format 2 (`manifest.json`, `sprites/chrNNN.cg` and optional
   `palette.pal`) and copied to `<output>/UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/`.
   Existing variations are skipped unless `--overwrite` is used, so you can add new characters
   repeatedly without clobbering previous staging.

To remove a character, delete its folder from `inbox/` and rebuild into a clean output directory (or delete the
staged folder under `<output>/UNI2-IM/Palettes/`).

## Option A — CMake target `uni2-mod` (assemble a Mod folder)

First build the Win32 add-on DLL (MSVC, or a MinGW i686 cross-toolchain), then assemble the Mod. On Windows the
`uni2-mod` target depends on `uni2_modsprites_addon` automatically:

```powershell
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target uni2-sprite

cmake -S . -B build-addon -A Win32 -DCMAKE_BUILD_TYPE=Release `
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --config Release --target uni2_modsprites_addon
python tools\verify_addon.py build-addon\dist\Uni2-ModSprites-Addon\Uni2ModSpritesAddon.dll
```

On Linux, cross-compile the same target and pass the staged add-on directory to the assembler:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target uni2-sprite

cmake -S . -B build-addon -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/mingw-i686.cmake \
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --target uni2_modsprites_addon
python3 tools/verify_addon.py build-addon/dist/Uni2-ModSprites-Addon/Uni2ModSpritesAddon.dll

cmake -S . -B build -DUNI2_MOD_ADDON_DIR="$PWD/build-addon/dist/Uni2-ModSprites-Addon"
cmake --build build --target uni2-mod
```

`uni2-mod` runs `tools/assemble_mod.py` and writes:

- `build/mod/Uni2-ModSprites-Addon/` — Mod output folder
- `build/mod/Uni2-ModSprites-Addon.zip` — zip with files at the root (extract next to `uni2.exe`)

Useful CMake cache options:

| Option | Default | Meaning |
|---|---|---|
| `UNI2_MOD_INBOX` | `<repo>/inbox` | folder scanned for packages/zips |
| `UNI2_MOD_OUTPUT` | `<build>/mod/Uni2-ModSprites-Addon` | Mod output folder |
| `UNI2_MOD_VARIANTS` | empty | extra package/root/zip path passed as `--variants` |
| `UNI2_MOD_ADDON_DIR` | empty | directory with staged `addon.ini`, `menu.lua` and `Uni2ModSpritesAddon.dll` (auto-set on Windows) |
| `UNI2_MOD_OVERWRITE` | `OFF` | replace variations already present in the Mod output |

Direct CLI use:

```bash
# assemble from inbox/ plus any additional package root outside the repository
python3 tools/assemble_mod.py \
  --inbox inbox \
  --variants "/path/to/packages" \
  --addon-dir build-addon/dist/Uni2-ModSprites-Addon \
  --cli build/uni2-sprite \
  --out dist/Uni2-ModSprites-Addon \
  --zip dist/Uni2-ModSprites-Addon.zip

# optional: verify what was staged
./build/uni2-sprite package list --root dist/Uni2-ModSprites-Addon/UNI2-IM --json
```

`--addon-dir` is required (default: `<repo>/build/dist/Uni2-ModSprites-Addon`); assembly fails if the add-on
manifest, `menu.lua` or DLL is missing or malformed. `package list --root` expects the UNI2-IM data folder (the
folder containing `Palettes/`), hence `<out>/UNI2-IM`.

## Option B — `tools/build_mod.ps1` (Windows add-on build + assembly)

Builds the native Win32 add-on with MSVC, verifies the DLL and then assembles the Mod:

```powershell
# Optional: build the CLI first (used as authoritative package validator)
cmake -S . -B build -A x64 -DCMAKE_BUILD_TYPE=Release -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF
cmake --build build --config Release --target uni2-sprite

powershell -ExecutionPolicy Bypass -File tools\build_mod.ps1 `
  -Uni2SpriteCli build\Release\uni2-sprite.exe `
  -OutDir dist\mod\Uni2-ModSprites-Addon `
  -Zip dist\Uni2-ModSprites-Addon-mod.zip `
  -Overwrite
```

What the script does:

1. Configures and builds the `uni2_modsprites_addon` CMake target for `Win32`/`Release` in `build-addon`,
   producing `dist\Uni2-ModSprites-Addon\Uni2ModSpritesAddon.dll`, `addon.ini` and `menu.lua`.
2. Verifies the DLL with `tools/verify_addon.py`: 32-bit PE32 DLL, exports exactly `UNI2_AddonInit` and
   `UNI2_AddonShutdown` (undecorated), imports only `KERNEL32.dll` and `msvcrt.dll`.
3. Calls `tools/assemble_mod.py` with the staged add-on directory, `inbox/`, `-Variants`, `--overwrite` (if
   `-Overwrite`) and the CLI validator.

Requirements on Windows: Visual Studio with the **Desktop development with C++** workload and x86 (Win32)
tools, CMake, Python 3. No UNI2-IM source tree is cloned or compiled. Pass `-SkipBuild` to reuse already built
add-on files from `-BuildDir`.

**Verification status.** The native logic is unit-tested on Linux (`addon_apply_variation`,
`addon_catalog_and_none_selector`, `addon_palette_override`, `addon_diagnostics_export`), the Lua menu contract is
exercised with a Lua 5.4 host stub
(`addon_menu_lua_contract`), the add-on is checked with a smoke test against a disposable UNI2-IM layout, and it is
cross-compiled for Win32 with MinGW i686 with `tools/verify_addon.py` confirming its exports/imports. Because the
hybrid manifest uses `Entry = menu.lua`, the Lua script loads before the native DLL and a Lua runtime/syntax error
would prevent the DLL from loading; `tools/check_repo.py`, CI and the unit contract validate the script. An MSVC
build and an in-game test were **not** executed in the development environment (Linux, no Visual Studio); the GitHub
Actions `Mod` job builds the add-on on a Windows runner. Report any workflow failure as an issue with the run log.

## GitHub Actions release pipeline

`.github/workflows/release.yml` runs on tags `v*` and on manual dispatch:

| Job | Runner | Output asset |
|---|---|---|
| `linux-appimage` | ubuntu-22.04 | `Uni2-ModSprites-Addon-<version>-x86_64.AppImage` (GTK 3 editor + CLI + audit + MCP) |
| `windows-exe` | windows-latest | `Uni2-ModSprites-Addon-<version>-windows-x64.zip` (`uni2-sprite-editor.exe`, `uni2-sprite.exe`, `uni2-sprite-audit.exe`, MCP servers, docs) |
| `mod` | windows-latest | `Uni2-ModSprites-Addon-<version>-mod.zip` (hybrid add-on `UNI2-IM/Addons/Uni2-ModSprites-Addon/` + assembled `UNI2-IM/Palettes` + `BUILD_INFO.json`) |
| `release` | ubuntu-latest | GitHub **pre-release** with the three assets and `SHA256SUMS.txt` (marked pre-release, not latest) |

To publish a release:

```bash
git tag v0.1.0
git push origin v0.1.0
```

Or run **Build and Release** manually from the Actions tab and optionally provide a tag (for example `v0.1.0`)
in the `tag` input; leave it empty to only build artifacts. Published releases are always marked **pre-release**
(not latest) while the project is under test. `ci.yml` builds and tests Linux/Windows on every push
and pull request, builds the Win32 add-on on Windows and verifies the DLL, and builds the AppImage on Linux.

## Installing the Mod in the game

1. Make sure UNI2-IM itself is already installed in the game folder (where `uni2.exe` is) and that its add-on
   API v7 is available. Back up `UNI2-IM/` before installing custom content.
2. Extract the Mod zip into that directory, merging folders. It adds
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/` and `UNI2-IM/Palettes/`; it does not overwrite UNI2-IM binaries.
3. Start the game. UNI2-IM loads the add-on automatically; the DLL scans `UNI2-IM/Palettes/`, writes
   `catalog.json` next to itself and installs the selected variation package for each character into
   `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` (plus the synthesized `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` when the
   package declares `palette.pal`). UNI2-IM's own file watcher then picks up the override.
4. Open the `F1 -> Mod` launcher cards and the **Sprite Variations** window. Pick a variation per character with
   **Use**, clear one with **Use none (vanilla)**, or use **Auto** (apply only when exactly one valid package
   exists per character) / **None** (all vanilla). **Enable sprite variations** toggles the add-on, and **Refresh
   packages** rescans `Palettes/` after you install or remove a package.
5. The menu writes `Enabled` / `Variation` under `Addon.uni2-modsprites-addon` (the settings table also works
   directly) and creates `apply.request` / `rescan.request` / `diagnostics.request`; the native `OnFrame` callback
   polls them about every 400 ms and applies the change live, so no game restart is required. With an empty
   `Variation`, a character's package is applied automatically only when exactly one valid package exists for that
   character; for multiple packages, selectors such as `Vatista/MyVariation`, `Vatista/variant-id` or a unique
   variation name work, and multiple selectors are separated with `,`, `;` or `|`. If the character is already
   loaded, reload it or re-enter training/versus so the new `.cg`/`.pal` is read. The **Diagnostics** button
   requests a background export under
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; the game stays responsive while
   it runs, and the log/toast reports start and completion.
6. The `.cg`/`.pal` pair is loaded when the character is loaded in character select. Unchecking **Enable sprite
   variations** or choosing **Use none (vanilla)** / **None** makes the add-on remove only the `.cg`/`.pal`
   override files it previously installed and tracked in `state.json`.
7. Install only Type B packages you trust: the add-on materialises whatever valid `.cg` and declared palette are
   inside a package.

The add-on does not add entries to the in-game **Palettes** list. It installs the selected `.cg` sprite override
and, when the package carries a valid palette, the synthesized battle `.pal` override at
`Mods/data/chrNNN/chrNNN.pal`; `_csel` and `_coloredit` palettes are never touched. Each valid variation also has
a **Diagnostics** button that requests a background export of a diagnostics folder under
`UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`.

## Manual in-game verification checklist

Use this checklist after installing a Mod built with your own variation package:

1. Build or obtain the Mod (`Uni2-ModSprites-Addon-<version>-mod.zip` from the release workflow, or a local
   `tools/build_mod.ps1` output with your package in `inbox/`).
2. Back up the game folder (`uni2.exe` directory) and especially `UNI2-IM/`.
3. Extract the Mod into the game folder, merging directories. Confirm
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` exists, the package exists
   under `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/`, and `BUILD_INFO.json` lists both.
4. Launch the game. Check the UNI2-IM log for the `Uni2-ModSprites-Addon:` initialization line and the
   `active variations: ...` message (or `ready; no variation packages are active`). Open `F1 -> Mod -> Sprite
   Variations`; confirm the package is listed and its **Use** button applies it without restarting the game.
5. Confirm `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` exists and matches the package's `sprites/chrNNN.cg` SHA-256,
   that `UNI2-IM/Addons/Uni2-ModSprites-Addon/state.json` records it, and (when the package declares
   `palette.pal`) that `UNI2-IM/Mods/data/chrNNN/chrNNN.pal` exists with 133136 bytes and is recorded too.
6. Select that character in training/versus and verify the edited sprites render as intended (pixels in the
   poses you changed), transparency outside the sprites is intact, animation playback is normal and other
   characters are unaffected.
7. Use the menu to switch to another package (or **Use none (vanilla)**) and verify the managed
   `Mods/data/chrNNN/chrNNN.cg` hash changes or is removed without a restart; reload the character to see it.
8. Uncheck **Enable sprite variations** (or set `Enabled = false`) and verify the managed
   `Mods/data/chrNNN/chrNNN.cg` is removed and the stock character returns after reloading it.
9. Test package refresh: add or remove a package under `Palettes/`, press **Refresh packages**, and confirm the
   menu list updates from the regenerated `catalog.json`.
10. Test overwrite protection: place an unrelated `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` (or `.pal`) before startup
    and verify the add-on logs that it is unmanaged, skips the pair (`skipped == 2`) and leaves it untouched.
11. Test P1 vs P2: select the same character for both players and record the actual behaviour (expected limitation:
    one `.cg` per character, the installed override is shared).
12. Record results and screenshots outside the repository; update
    [CHARACTER_COMPATIBILITY.md](CHARACTER_COMPATIBILITY.md) only for entries actually validated.
13. Press **Diagnostics** for a valid variation and confirm that the game stays responsive (no frozen frames
    while the export runs in the background), that the add-on log reports start and completion, and that
    `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/` contains the diagnostic `.pal`,
    used-index chart, sprite overview, `masks/`, index-count CSV, `layout.json`, `manifest.json` and `README.txt`.
    Confirm `diagnostics.request` is consumed and that a second click during an export is ignored with a warning.
    The menu button/background export path is **Under investigation** until checked manually in the real game.

Known limitations to check while testing:

- Sprites outside the edited set keep stock art.
- Pixels outside stored spans cannot be modified; art must fit existing sprites.
- The add-on applies one `.cg` (and optional paired `.pal`) per character; P1/P2 cannot use different sprite
  variants of the same character simultaneously.
- Palette override affects only the battle `Mods/data/chrNNN/chrNNN.pal`; `_csel`/`_coloredit` palettes are not
  changed. In-game palette pickup, the Diagnostics button and non-blocking background diagnostics export remain
  under investigation until manually verified.
- `.ha6` / `.pat` are untouched; animation names stay Shift-JIS previews.
- Selection changes are applied live by the add-on, but the `.cg` archive is read when the character is loaded;
  reload the character (or re-enter training/versus) after switching if it was already loaded.

The integration behaviour and honest validation status are in [PALETTE_INTEGRATION.md](PALETTE_INTEGRATION.md).

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| `no variation packages found` warning | `inbox/` is empty or only has README. That is valid for a base Mod; add packages or pass `--variants`. |
| `add-on directory not found` / missing DLL | Build the Win32 add-on (`uni2_modsprites_addon` target or `tools/build_mod.ps1`) and pass `--addon-dir` / `-DUNI2_MOD_ADDON_DIR`. |
| `asset SHA-256 mismatch` | Package was copied incompletely or modified after build. Rebuild the package with `uni2-sprite build`. |
| `unexpected file in package` | A format 2 package contains only `manifest.json`, `sprites/chrNNN.cg` and optional `palette.pal`; any `.png` or extra file is rejected. Legacy format 1 packages may also contain the edited `sprites/*.png` files listed by the manifest. Remove stray files. |
| `asset target must be ...cg` | Only `.cg` sprite overrides are supported by the native add-on; rebuild the Type B package without `.pat` targets. |
| `palette` manifest errors / package invalid | `manifest.palette.path` must be exactly `palette.pal`, match the declared size/SHA-256 and parse as `.pal`. Rebuild the package. |
| `variations already staged and skipped` | Output folder already contains the variation. Use `--overwrite` / `-Overwrite` / `-DUNI2_MOD_OVERWRITE=ON`. |
| Add-on not loaded / API version error | Confirm UNI2-IM is installed and uses add-on API v7, and that `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` are present. Check the UNI2-IM log; a Lua error in `menu.lua` also prevents the native DLL from loading because it is the add-on entry script. |
| Sprite Variations window says the catalog is unavailable | Confirm `Uni2ModSpritesAddon.dll` loaded (the menu retries `catalog.json` every 2 s) and press **Refresh packages** to request a rescan. |
| Character still stock after startup or selection | Confirm a valid package is under `UNI2-IM/Palettes/<Character>/<Variation>/`, check the menu/`catalog.json` and the add-on log for the selected/active variation, ensure no unmanaged `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` or `.pal` blocked installation (`skipped == 2`), and reload the character after switching. |
| Character renders with stock colours after selecting a palette package | Confirm the package declares a valid `palette.pal`, `Mods/data/chrNNN/chrNNN.pal` exists with 133136 bytes, no unmanaged `.cg`/`.pal` blocked the pair, and reload the character. In-game palette pickup is under investigation here. |
| Diagnostics button produced no folder | Confirm `Uni2ModSpritesAddon.dll` is loaded, check the add-on log for the background export start and completion (or error) lines, and verify the folder under `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; `diagnostics.request` is consumed immediately and the folder appears when the worker finishes (several seconds for large packages). |
| Diagnostics export says it is already running | Only one export runs at a time; wait for the completion toast/log line before pressing **Diagnostics** again. |

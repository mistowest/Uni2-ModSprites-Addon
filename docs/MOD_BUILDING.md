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
        menu.lua                  status/diagnostics window (UNI2-IM Lua UI)
        Uni2ModSpritesAddon.dll   native add-on: worker thread, catalog, generated palettes, battle shadow owners
    Packs/
      ModSprites/
        <CharacterFolder>/<VariationName>/
          manifest.json           Type B variation package (manifest format 2; legacy format 1 readable)
          sprites/<chrNNN>.cg     full rebuilt battle sprite archive
          sprites/csel_chrNNN.cg  optional derived character-select archive (validated, not materialized)
          sprites/ava_chrNNN.cg   optional derived network avatar archive (validated, not materialized)
          palette.pal             optional palette shipped with the variation
    Palettes/
      <CharacterFolder>/<VariationName>.pal   generated selectable palette for each valid variation
  BUILD_INFO.json             what was built, add-on/package hashes, generated palettes, warnings
  LICENSE, THIRD_PARTY_NOTICES.md
```

- The Mod ships a **hybrid UNI2-IM add-on** (`Id = uni2-modsprites-addon`, `Entry = menu.lua`,
  `Native = Uni2ModSpritesAddon.dll`) built against the UNI2-IM add-on API v7 and its Lua UI API. It never
  patches UNI2-IM binaries: UNI2-IM's own `AddonManager` loads the menu script and DLL at startup.
- The add-on scans `UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/` for valid Type B packages,
  writes the catalog and status diagnostics to `catalog.json` / `status.json`, and generates one selectable
  palette `<VariationName>.pal` under `UNI2-IM/Palettes/<CharacterFolder>/` for every valid package. The
  palette row comes from the package's `palette.pal` when present (parsed with `pal::parseFile`); otherwise it
  comes from the `.cg` embedded palette at offset `0x14` with index 0 normalized to the stock colour
  `(0,140,74,255)` and alpha forced opaque. The generated file is a 1176-byte UNI2-IM counted palette (header
  `{0x0000ffff,1,0,1}`, one 1024-byte row, `UNI2IMPL` trailer) whose trailer name is the variation folder so
  UNI2-IM's palette list can select it.
- Generated palettes are strictly local and never overwrite unrelated files. An existing file with identical
  bytes is adopted as current; a prior managed palette whose bytes still match `state.json` is refreshed; any
  other existing or modified `.pal` blocks that package (`paletteBlocked`), preserves the file and is reported
  in `catalog.json`, `status.json` and the menu. When disabled, the add-on removes only hash-verified generated
  palettes it owns and cleans legacy managed `Mods/` overrides recorded in `state.json`.
- Choosing the generated `<VariationName>.pal` in the game's own palette menu activates the matching variation
  for that side. Nothing is copied to `UNI2-IM/Mods/`: the battle sprite swap happens entirely in memory. The
  add-on preloads and SHA-256-verifies the package `sprites/chrNNN.cg` on its worker thread, and in battle its
  hook on the game's palette-owner wrapper (RVA `0xbf1b0`) substitutes a **shadow palette owner** built from the
  package `.cg` with the game's own loader (`0xa90d0`) and initializer (`0xa9aa0`) only for the side whose
  generated palette is active. Selection, character select, lobby and picker previews always render the original
  sprites. Selection is captured locally by hooks on `PaletteChoice::Apply`, `RememberFor`, `ForgetFor` and
  `ColourSlotMemory::Remember` (with an INI/worn polling fallback) and only the matching variation activates.
  A stock/foreign palette or an empty selection deactivates it; installing a package alone never auto-activates
  a variation. The legacy `Variation` selector setting is ignored; an explicit `variationSelector` in
  `ApplyOptions` remains for tooling/tests only.
- **Per-side P1/P2:** shadow owners are resolved per player character slot and palette owner, so P1 and P2 can
  wear different variations of the same character in the same battle (or one stock and one variation).
- **Online and lobby safety:** during online play only the local side (0 or 1) may activate a variation;
  spectating or unknown local side activates nothing and there is no INI fallback online. Hooks also prevent
  the generated palettes from being shared in palette packets (`BuildLocal` suppression) or lobby avatar
  publications (`PublishDetour` suppression). Generated palettes and sprites remain local: players without the
  add-on or without that variation keep seeing original palettes and sprites.
- `menu.lua` adds a **Sprite Variations — Status** window to the UNI2-IM `F1 -> Mod` launcher cards. It is a
  status/diagnostics view, not a selector: it lists packages per character (invalid candidates show their
  problem, format and palette columns including generated/ready/blocked state), active battle variations, local
  palette selection, bridge hook status (including `battleOwner`) and counters, battle counters
  (`calls`/`swapped`/`unmatched`) with per-variant preload/shadow-owner state, the last apply report and palette
  collisions. Controls are the **Enable local sprite variations** toggle, **Refresh packages** and a
  per-variation **Diagnostics** button. It writes `Enabled`, `apply.request`, `rescan.request` and
  `diagnostics.request` (`Character/id|lang`), and ships English, pt-BR and Spanish text. Scanning, validation,
  palette generation, INI polling, preload/SHA-256 checks and diagnostics exports run off the game thread (a
  single background worker plus a low-priority diagnostics thread); the frame callback only publishes a
  lightweight snapshot, drains results and pre-creates shadow owners one per frame during scene 15, so the game
  keeps running while archives are hashed or images encoded.
- The release Mod ships **no variation packages** by default because packages embed rebuilt game `.cg` data
  (~30–143 MB each) that must not be committed or redistributed in this repository. Add characters with the
  `inbox/` flow below (your own local build), or build a Mod zip containing your packages.
- `BUILD_INFO.json` records the staged add-on files, package hashes, generated palette targets/hashes and
  layout, and whether any packages were included.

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
     targets (`data/chrNNN/chrNNN.cg` required first, then optionally `data/_csel/csel_chrNNN.cg` and
     `grpdat/Network/new/avater/ava_chrNNN.cg`, each kind at most once), safe relative paths, sizes, SHA-256 of
     assets, sprites and palette, sprite metadata (`id`/`width`/`height`) against the `.cg` image bounds,
     palette parsing, and rejection of unexpected files (for example `.pat`, `.ha6`, scripts or executables).
     Format 2 rejects PNG files and unknown sprite fields; legacy format 1 is battle-only.
   - **Authoritative C++ validation** (`uni2-sprite package validate`) when the CLI is available: re-parses the
     `.cg`, re-checks sprite metadata, palette shape and target restrictions; legacy format 1 also verifies the
     PNG hash/decode/pixel round-trip.
4. Valid inputs are compiled to manifest format 2 (`manifest.json`, `sprites/chrNNN.cg`, optional
   `sprites/csel_chrNNN.cg`/`sprites/ava_chrNNN.cg` and optional `palette.pal`) and copied to
   `<output>/UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`.
   The assembler also writes the generated selectable palette to
   `<output>/UNI2-IM/Palettes/<CharacterFolder>/<VariationName>.pal` using the same byte format as the native
   add-on. Existing variations are skipped unless `--overwrite` is used; an unrelated existing `.pal` is never
   overwritten (identical bytes are kept as current, and only a previously generated palette is refreshed with
   `--overwrite`). Case-insensitive duplicate destinations and any `.png` under `UNI2-IM/Packs/ModSprites` or
   `UNI2-IM/Palettes` abort assembly.

To remove a character, delete its folder from `inbox/` and rebuild into a clean output directory (or delete the
staged folder under `<output>/UNI2-IM/Packs/ModSprites/` and its generated `<VariationName>.pal`).

Upgrading from the old layout: move each old `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>/` package
folder to `UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`. The add-on migrates `state.json`
format 1 automatically, removing hash-verified legacy managed `Mods/data/chrNNN/chrNNN.cg` and `.pal` overrides
and then generating the selectable palettes for the migrated packages.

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
| `UNI2_MOD_OVERWRITE` | `OFF` | replace variations already present in the Mod output and refresh generated palettes |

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
folder containing `Packs/ModSprites/`), hence `<out>/UNI2-IM`.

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
`addon_catalog_and_none_selector`, `addon_palette_override`, `addon_palette_collisions_and_adoption`,
`addon_legacy_state_migration_and_cleanup`, `addon_diagnostics_export`, `variant_csel_ava_assets`), the Lua menu
contract is exercised with a Lua 5.4 host stub (`addon_menu_lua_contract`), the add-on is checked with a smoke
test against a disposable UNI2-IM layout, and it is cross-compiled for Win32 with MinGW i686 with
`tools/verify_addon.py` confirming its exports/imports (PE32 i386, `UNI2_AddonInit`/`UNI2_AddonShutdown`, imports
only `KERNEL32.dll`/`msvcrt.dll`). Because the hybrid manifest uses `Entry = menu.lua`, the Lua script loads
before the native DLL and a Lua runtime/syntax error would prevent the DLL from loading; `tools/check_repo.py`,
CI and the unit contract validate the script. The runtime adds a single background worker thread (event-driven,
`THREAD_PRIORITY_BELOW_NORMAL`, 250 ms wait) that owns scanning, validation, INI polling, palette writes,
catalog/status writes and battle archive preload/SHA-256, plus scene-15 shadow-owner pre-creation on the frame
callback. The palette-selection hooks (`PaletteChoice::Apply`, `RememberFor`, `ForgetFor`,
`ColourSlotMemory::Remember`, `BuildLocal`, lobby `Publish`) and the battle owner hook at `0xbf1b0` (with the
game's loader `0xa90d0` and initializer `0xa9aa0`) are statically verified against the installed binaries and
exercised only through unit/test seams. Live in-game selection/wear/clear, shadow owner rendering per side,
online suppression and lobby behaviour still require manual testing in the real game. An MSVC build and an
in-game test were **not** executed in the development environment (Linux, no Visual Studio); the GitHub Actions
`Mod` job builds the add-on on a Windows runner. Report any workflow failure as an issue with the run log.

## GitHub Actions release pipeline

`.github/workflows/release.yml` runs on tags `v*` and on manual dispatch:

| Job | Runner | Output asset |
|---|---|---|
| `linux-appimage` | ubuntu-22.04 | `Uni2-ModSprites-Addon-<version>-x86_64.AppImage` (GTK 3 editor + CLI + audit + MCP) |
| `windows-exe` | windows-latest | `Uni2-ModSprites-Addon-<version>-windows-x64.zip` (`uni2-sprite-editor.exe`, `uni2-sprite.exe`, `uni2-sprite-audit.exe`, MCP servers, docs) |
| `mod` | windows-latest | `Uni2-ModSprites-Addon-<version>-mod.zip` (hybrid add-on `UNI2-IM/Addons/Uni2-ModSprites-Addon/` + assembled `UNI2-IM/Packs/ModSprites` + generated `UNI2-IM/Palettes` + `BUILD_INFO.json`) |
| `release` | ubuntu-latest | GitHub **pre-release** with the three assets and `SHA256SUMS.txt` (marked pre-release, not latest) |

To publish a release:

```bash
git tag v0.3.0
git push origin v0.3.0
```

Or run **Build and Release** manually from the Actions tab and optionally provide a tag (for example `v0.3.0`)
in the `tag` input; leave it empty to only build artifacts. Published releases are always marked **pre-release**
(not latest) while the project is under test. `ci.yml` builds and tests Linux/Windows on every push
and pull request, builds the Win32 add-on on Windows and verifies the DLL, and builds the AppImage on Linux.

## Installing the Mod in the game

1. Make sure UNI2-IM itself is already installed in the game folder (where `uni2.exe` is) and that its add-on
   API v7 is available. Back up `UNI2-IM/` before installing custom content.
2. Extract the Mod zip into that directory, merging folders. It adds
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/`, `UNI2-IM/Packs/ModSprites/` and generated palettes under
   `UNI2-IM/Palettes/`; it does not overwrite UNI2-IM binaries or unrelated `.pal` files.
3. Start the game. UNI2-IM loads the add-on automatically; the DLL's worker scans `UNI2-IM/Packs/ModSprites/`,
   writes `catalog.json` and `status.json` next to itself, generates/refreshes one `<VariationName>.pal` per
   valid package under `UNI2-IM/Palettes/<CharacterFolder>/` (never touching unrelated palettes) and preloads
   the battle archive for the selected variation. No `.cg` is ever written to `UNI2-IM/Mods/`; legacy managed
   overrides recorded in `state.json` are removed hash-verified.
4. Open the game's palette menu and choose the generated `<VariationName>.pal` palette for the character.
   The add-on hooks record the local palette choice and activate the matching variation for that side; choosing a
   stock/foreign palette or clearing the palette deactivates it. With no selection, no variation is active and
   the character stays stock. The modification appears only in battle; selection, character select, lobby and
   picker previews stay original.
5. Open the `F1 -> Mod` launcher cards and the **Sprite Variations — Status** window to inspect packages,
   active battle variations, generated palettes, palette collisions, the current local palette selection, bridge
   hook status/counters, battle counters and per-variant preload/shadow-owner state, the last apply report and
   any battle errors. **Enable local sprite variations** toggles the add-on (disabling removes generated palettes
   it owns and cleans legacy managed overrides), **Refresh packages** rescans `Packs/ModSprites/`, and the
   per-variation **Diagnostics** button requests a background export under
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`. Selection changes and requests
   are applied live without restarting the game.
6. If the character is already loaded in a match, leave and re-enter training/versus once after changing the
   selection so the battle palette request is rebuilt with the new side's owner. Shadow owners are prepared in
   scene 15 (the VS/loading transition) and fall back to on-demand creation on the first battle request.
7. Install only Type B packages you trust: the add-on loads whatever valid `.cg` battle archive and generated
   palette are inside a package into memory. Generated palettes and sprites stay local to this installation;
   online players without the add-on or variation see stock palettes and sprites.

## Manual in-game verification checklist

Use this checklist after installing a Mod built with your own variation package:

1. Build or obtain the Mod (`Uni2-ModSprites-Addon-<version>-mod.zip` from the release workflow, or a local
   `tools/build_mod.ps1` output with your package in `inbox/`).
2. Back up the game folder (`uni2.exe` directory) and especially `UNI2-IM/`.
3. Extract the Mod into the game folder, merging directories. Confirm
   `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` exists, the package exists
   under `UNI2-IM/Packs/ModSprites/<CharacterFolder>/<VariationName>/`, the selectable
   `UNI2-IM/Palettes/<CharacterFolder>/<VariationName>.pal` exists (1176 bytes, trailer name = variation), and
   `BUILD_INFO.json` lists them.
4. Launch the game. Check the UNI2-IM log for the `Uni2-ModSprites-Addon:` initialization line, generated
   palettes and hook status. Open `F1 -> Mod -> Sprite Variations — Status`; confirm the package is listed with
   its manifest format, palette source/target and generated status, and that the bridge hooks show `ok`.
5. Select the generated `<VariationName>.pal` in the game's palette menu for that character. Confirm
   `state.json` (format 2) records the generated palette under `palettes` with `battleTarget`
   `data/chrNNN/chrNNN.cg`, `battleSource`, `battleSha256`, `battleSize` and `active: true`, that `catalog.json`
   shows the variation `active`, that no `.cg`/`.pal` was written under `UNI2-IM/Mods/`, and that the status
   window shows the selection and active battle variation.
6. Select that character in training/versus and verify the edited sprites render as intended (pixels in the
   poses you changed), transparency outside the sprites is intact, animation playback is normal and other
   characters are unaffected. Check that character select, the lobby and the palette-picker preview still show
   the original sprites, and that `status.json` `battle.calls`/`battle.swapped` increase while `unmatched`
   stays for non-player owners and `battle.variants[]` shows the variant preloaded with a shadow owner.
7. Switch to another generated `<VariationName>.pal` (or a stock/foreign palette), leave and re-enter the match,
   and verify the rendered sprites change or revert to stock; verify the "remember/forget" palette paths (save/
   load a palette slot, take the palette off, check the menu/status counters) and that a stock/foreign palette
   keeps the original sprites in battle.
8. Uncheck **Enable local sprite variations** (or set `Enabled = false`) and verify the generated palettes owned
   by the add-on are removed, legacy managed `Mods/` overrides are cleaned, variations deactivate and the stock
   character returns.
9. Test package refresh: add or remove a package under `Packs/ModSprites/`, press **Refresh packages**, and
   confirm the menu list, generated palettes and battle variants update from the regenerated
   `catalog.json`/`state.json`/`status.json`.
10. Test overwrite protection: place an unrelated `UNI2-IM/Palettes/<Character>/<VariationName>.pal` and verify
    the package is marked palette-blocked and the file is preserved; check the collision appears in the menu.
    Place an unrelated `UNI2-IM/Mods/data/chrNNN/chrNNN.cg` and confirm the add-on leaves it untouched (it never
    writes or removes unmanaged files; an unmanaged override still shadows the original archive, so remove it if
    testing the in-memory swap cleanly).
11. Test P1 vs P2 and online safety: in local versus select the same character for both players, give P1 a
    generated variation and P2 another variation (or stock), and verify each side renders its own active palette
    independently. In online/lobby play, verify only the local side (0/1) activates a variation, spectating
    activates nothing, generated palettes are suppressed from shared palette/lobby publications, and a player
    without the add-on/variation sees stock palettes and sprites. All of this is **Under investigation** until
    checked manually in the real game.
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
- The modified art is shown only in battle, only while the generated palette is active for that side and only
  through the in-memory shadow owner; character select, lobby, `csel`/`ava` assets and the picker preview stay
  original by design. A battle already in progress keeps the owner it was built with; leave and re-enter the
  match after changing the selection.
- Generated palette files describe the variation's colour row and drive local selection; they never modify
  stock `chrNNN.pal`, `_csel`/`_coloredit` palettes or other characters. In-game palette selection/wear pickup,
  shadow owner rendering, the online suppression hooks, the Diagnostics button and non-blocking background
  diagnostics export remain under investigation until manually verified.
- `.ha6` / `.pat` are untouched; animation names stay Shift-JIS previews.
- The add-on resolves the battle hook against game/UNI2-IM RVAs (`0xbf1b0`, `0xa90d0`, `0xa9aa0`, character table
  `0xc65280`); a game update that changes them makes creation fail safely and fall back to the original owner,
  reported in `status.json` `hooks.battleOwner` / `battle.variants[].error`.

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
| `refusing to overwrite unrelated palette` | The output already has a `.pal` at `Palettes/<Character>/<Variation>.pal` that is neither byte-identical nor a previously generated palette you are refreshing with `--overwrite`. Move/remove it or rename the variation. |
| `refusing PNG output under UNI2-IM/...` | A `.png` is present under `Packs/ModSprites` or `Palettes` outside a variation being replaced with `--overwrite`. Remove it or rebuild with `--overwrite`. |
| `variations already staged and skipped` | Output folder already contains the variation. Use `--overwrite` / `-Overwrite` / `-DUNI2_MOD_OVERWRITE=ON`. |
| Add-on not loaded / API version error | Confirm UNI2-IM is installed and uses add-on API v7, and that `UNI2-IM/Addons/Uni2-ModSprites-Addon/{addon.ini,menu.lua,Uni2ModSpritesAddon.dll}` are present. Check the UNI2-IM log; a Lua error in `menu.lua` also prevents the native DLL from loading because it is the add-on entry script. |
| Status window says the catalog is unavailable | Confirm `Uni2ModSpritesAddon.dll` loaded (the menu retries `catalog.json` every 2 s) and press **Refresh packages** to request a rescan. |
| Status window says the catalog format is outdated | `menu.lua` only accepts catalog format 2. Update `Uni2ModSpritesAddon.dll` and `menu.lua` together and press **Refresh packages**. |
| Character still stock in battle after selecting the generated palette | Confirm a valid package is under `UNI2-IM/Packs/ModSprites/<Character>/<Variation>/` with its `.pal` generated under `UNI2-IM/Palettes/<Character>/`, check `status.json`/`catalog.json` and the add-on log for hooks, local selection, active variation, battle variant `preloaded`/`shadowOwner`/`error` and `battle.swapped`, ensure no unmanaged `.cg` is shadowing the archive, leave and re-enter the match after switching. Online only the local side (0/1) activates; spectating/unknown side stays stock. Selection, character select, lobby and picker previews are original by design; the change shows only in battle. |
| Package shows `palette blocked` | An existing unrelated or modified `Palettes/<Character>/<Variation>.pal` is in the way. The add-on preserves it and refuses to pair the `.cg`. Remove/move the palette (or rebuild it) and press **Refresh packages**. |
| A bridge hook shows `unavailable` in the status window | The installed UNI2-IM binary did not match the expected hook signature. Selection falls back to state/INI polling; online palette suppression may be incomplete. Check the add-on log for the hook name and report the UNI2-IM version. |
| `battleOwner` hook is not ok or `battle.variants[]` shows an error | The palette-owner hook (`0xbf1b0`) or shadow owner creation (`0xa90d0`/`0xa9aa0`, owner texture fields `+0x15048`/`+0x15054`) failed for this game build; the add-on falls back to the original owner. Check the error in `status.json`/the menu and the add-on log (`load X ms, init Y ms`), and report the game version. |
| Character renders with stock colours after selecting a variation palette | Confirm the generated palette is the one selected in the game's palette menu and the status window shows that selection and active battle variation; check that the package's palette row came from `palette.pal` or the `.cg` embedded palette as intended. The modified sprites appear only in battle; leave and re-enter the match if it was already loaded. In-game palette pickup and shadow-owner rendering are under investigation here. |
| Diagnostics button produced no folder | Confirm `Uni2ModSpritesAddon.dll` is loaded, check the add-on log for the background export start and completion (or error) lines, and verify the folder under `UNI2-IM/Addons/Uni2-ModSprites-Addon/diagnostics/<Character>_<Variation>/`; `diagnostics.request` is consumed immediately and the folder appears when the worker finishes (several seconds for large packages). |
| Diagnostics export says it is already running | Only one export runs at a time; wait for the completion toast/log line before pressing **Diagnostics** again. |

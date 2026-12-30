# Contributing

Contributions are welcome. The project is maintained by **MrWest** and identifies as
**Uni2-ModSprites-Addon**.

## Ground rules

1. **English is the default language.** Code, identifiers, comments, CLI output, JSON fields, schemas, tests,
   `README.md`, and all files under `docs/`, `mcp/`, `knowledge/`, `skills/`, `characters/` are written in
   English. Portuguese and Spanish translations live in localized copies (`README.pt-BR.md`, `README.es.md`,
   `docs/pt-BR/`, `docs/es/`; generated character docs include `pt-BR/` and `es/` folders). Keep command names,
   paths, JSON field names and Markdown links unchanged in translations.
2. **Never commit game files or proprietary assets.** That includes `.cg`, `.pat`, `.ha6`, stock `.pal`,
   extracted or edited sprites from the real game, screenshots containing game art, DLLs, EXEs, archives or
   packages. Tests use the synthetic fixtures in `tests/fixtures/synthetic/`.
3. **Real sprite pixels only.** Edits are palette-index pixels written into `.cg` spans; `.ha6`, `.pat` and
   gameplay data stay untouched.
4. **Honest status.** Do not claim in-game validation, MSVC verification or runtime Windows testing that did not
   happen. Use the compatibility states consistently.
5. **Safety first.** Validate before writing; keep originals immutable; reject unsupported encodings; preserve
   unknown data rather than guessing.

## Development workflow

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
python3 tools/check_repo.py
python3 tools/validate_skills.py
```

Optional Win32 native add-on cross-build (MinGW i686 toolchain) and static PE verification:

```bash
cmake -S . -B build-addon -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/mingw-i686.cmake \
  -DUNI2_SPRITE_BUILD_GUI=OFF -DUNI2_SPRITE_BUILD_TESTS=OFF -DUNI2_SPRITE_ENABLE_LUA=OFF
cmake --build build-addon --target uni2_modsprites_addon
python3 tools/verify_addon.py build-addon/dist/Uni2-ModSprites-Addon/Uni2ModSpritesAddon.dll
```

## Where to change what

| Area | Files |
|---|---|
| Formats (`.cg`, `.pal`, `.pat`, `.ha6`) | `src/formats/`; add unit tests and update `docs/FORMAT_SUPPORT.md` and `knowledge` facts |
| Project/edit/import rules | `src/project/`, `src/reconstruction/`; tests in `tests/unit`, `tests/integration` |
| Image encoding/preview | `src/image/` (lodepng wrapper) |
| Editor model/frontends | `src/editor/` (`EditorModel` plus GTK/Win32 frontends; keep logic in the model) |
| CLI | `src/cli/main.cpp`, `src/cli/audit.cpp`; keep exit codes 0/1/2 and `--json` |
| MCP | `src/mcp/src/*Tools.cpp`; then `uni2-mcp --dump-schemas mcp/schemas`, `tools/generate_docs.py`, tests |
| Variation packages | `src/integration/`; `docs/PROJECT_FORMAT.md` |
| Editable bundles and game-folder import | `src/bundles/`; `docs/BUNDLE_TRANSFER.md`; tests in `tests/unit`, `tests/integration`, `tests/integration/mcp_tests.cpp` |
| UNI2-IM add-on | `src/addon/` (`ModSpritesAddon`, `AddonEntry`, `menu.lua`, `addon.ini`), `tools/verify_addon.py`; keep to the public add-on API v7 and Lua UI API; update the `addon_*` unit contracts when changing catalog/menu behavior |
| Mod assembly | `tools/assemble_mod.py`, `tools/build_mod.ps1`, `CMakeLists.txt`, `.github/workflows/` |
| Knowledge/Skills/Character docs | `tools/generate_knowledge.py`, `tools/generate_skills.py`; sources are facts, not hand edits |
| Localized docs | `docs/pt-BR/`, `docs/es/`, `README.pt-BR.md`, `README.es.md` |

## Adding an MCP tool

1. Implement the handler in the appropriate `src/mcp/src/*Tools.cpp` using the shared core; never shell out.
2. Define a `ToolSpec` with title, description, input/output JSON schemas, annotations (`readOnlyHint`,
   `destructiveHint`, `idempotentHint`, `openWorldHint`) and generated result helper.
3. Add tests to `tests/integration/mcp_tests.cpp` for success, validation errors and write guards.
4. Run `./build/uni2-mcp --dump-schemas mcp/schemas`, then
   `python3 tools/generate_docs.py --repo . --report <audit-report.json>`, `tools/generate_mcp_notes.py` and
   `tools/generate_skills.py` to refresh references/notes (also in pt-BR/es), and update `docs/AI_WORKFLOWS.md`
   and relevant Skills. Update the counts in `tools/check_repo.py` if tools/domains changed.

## Adding a Skill

Create `skills/<group>/<name>/SKILL.md` with the required sections (Objective, Prerequisites, Knowledge, MCP
tools, Procedure, Examples, Cautions, Limitations, Error handling, Validation, References). Run
`python3 tools/validate_skills.py`. Character skills are generated from real audit facts; do not invent
animations, dimensions or hashes.

## Adding character support

1. Run `uni2-sprite-audit --assets <folder> --work <tmp> --report <file.json>` (never write into the assets
   folder).
2. Review the report; add any new technical fact to `tools/generate_knowledge.py` with its classification
   (`Confirmed by code`, `Confirmed by automated test`, `Confirmed inside the game`, `Partially investigated`,
   `Hypothesis`, `Unknown`) and source.
3. Regenerate: `python3 tools/generate_knowledge.py --report <file.json>`,
   `python3 tools/generate_docs.py --repo . --report <file.json>`, `python3 tools/generate_skills.py`.
4. In-game validation is a separate human step; only then change the in-game column and classification.

## Pull requests and commits

- Keep commits focused; explain what was tested and what was not.
- Do not include generated binaries, `.AppImage`, zips, packaged `.cg` files or `.git`-ignored content.
- Use English commit messages. Author identity for this repository: `MrWest`.
- CI (`.github/workflows/ci.yml`) must pass Linux tests, repository checks and the Windows build.

## Security and licensing

See [SECURITY.md](SECURITY.md) and [AI_SECURITY.md](AI_SECURITY.md). By contributing you agree your code is
MIT-licensed (see [LICENSE](../LICENSE)); do not add code with incompatible licensing. Third-party components are
listed in [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md).

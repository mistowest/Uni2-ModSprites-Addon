# scripts/

Helper scripts for local development. They are not part of the release payload and never touch game files.

| Script | Purpose |
|---|---|
| `verify.sh` | Configure, build, run CTest and repository/skill validators on Linux/macOS |
| `verify_windows.ps1` | Configure and build with MSVC, run CTest and Python checks on Windows |

## verify.sh

```bash
scripts/verify.sh                 # builds into ./build
BUILD_DIR=build-check scripts/verify.sh
```

Requires CMake, a C++17 compiler and Python 3. If GTK 3 development files are present, the editor target is
built/kept as configured by CMake.

## verify_windows.ps1

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify_windows.ps1
```

Requires Visual Studio (Desktop development with C++) and Python 3. Mirrors the Windows CI job.

## Other tools

- `tools/assemble_mod.py`, `tools/build_mod.ps1`, `tools/verify_addon.py` — native add-on verification, Mod assembly and full Windows Mod build
- `tools/generate_knowledge.py`, `tools/generate_docs.py`, `tools/generate_skills.py` — regenerate docs/Skills
- `tools/validate_skills.py`, `tools/check_repo.py` — validators run in CI
- `packaging/build_appimage.sh` — Linux AppImage bundle

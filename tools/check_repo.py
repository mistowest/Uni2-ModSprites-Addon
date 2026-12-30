#!/usr/bin/env python3
"""Repository consistency checks (run in CI and locally).

Verifies required files, multilingual docs (English default + pt-BR + es),
generated artefacts, MCP schemas/notes, character docs, relative Markdown links,
bilingual UI string coverage and that no game assets or binaries are tracked.
"""
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

REQUIRED = [
    "LICENSE", "THIRD_PARTY_NOTICES.md", "README.md", "README.pt-BR.md", "README.es.md",
    "CMakeLists.txt", ".gitignore",
    "docs/AI_INTEGRATION.md", "docs/AI_SECURITY.md", "docs/AI_WORKFLOWS.md",
    "docs/ARCHITECTURE.md", "docs/BUILDING.md", "docs/BUNDLE_TRANSFER.md", "docs/CHANGELOG.md",
    "docs/CHARACTER_COMPATIBILITY.md", "docs/CONTRIBUTING.md", "docs/DIAGNOSTICS_EXPORT.md",
    "docs/EDITOR_GUIDE.md", "docs/FORMAT_SUPPORT.md", "docs/MCP_ARCHITECTURE.md",
    "docs/MCP_INSTALLATION.md", "docs/MCP_TOOLS_REFERENCE.md", "docs/MOD_BUILDING.md",
    "docs/PALETTE_INTEGRATION.md", "docs/PALETTE_STUDIO.md", "docs/PROJECT_FORMAT.md",
    "docs/ROADMAP.md", "docs/SECURITY.md", "docs/SKILLS_GUIDE.md",
    "docs/SPRITE_EXTRACTION.md", "docs/SPRITE_RECONSTRUCTION.md",
    "docs/TECHNICAL_DECISIONS.md",
    "docs/mcp/claude_desktop_config.json", "docs/mcp/vscode_mcp.json",
    "docs/mcp/cursor_mcp.json", "docs/mcp/codex_config.toml",
    "inbox/README.md",
    "src/addon/AddonApi.h", "src/addon/AddonEntry.cpp", "src/addon/ModSpritesAddon.h",
    "src/addon/ModSpritesAddon.cpp", "src/addon/addon.ini", "src/addon/menu.lua", "src/addon/Uni2ModSpritesAddon.def",
    "mcp/servers/README.md", "mcp/tools/README.md", "skills/README.md",
    "scripts/verify.sh", "scripts/verify_windows.ps1",
    "scripts/linux/README.md", "scripts/linux/_common.sh",
    "scripts/windows/README.md", "scripts/windows/_common.ps1",
    "scripts/lua/project-summary.lua", "scripts/lua/palette-summary.lua", "scripts/lua/list-edited.lua",
    "tools/assemble_scripts.py", "tools/assemble_mod.py", "tools/build_mod.ps1", "tools/check_repo.py",
    "tools/generate_docs.py", "tools/generate_knowledge.py", "tools/generate_skills.py",
    "tools/generate_mcp_notes.py", "tools/validate_skills.py", "tools/verify_addon.py",
    "packaging/AppRun", "packaging/build_appimage.sh", "packaging/uni2-modsprites-addon.desktop",
    "packaging/uni2-modsprites-addon.png",
    ".github/workflows/ci.yml", ".github/workflows/release.yml",
]

LOCALIZED_DOCS = [
    "AI_INTEGRATION.md", "AI_SECURITY.md", "AI_WORKFLOWS.md", "ARCHITECTURE.md",
    "BUILDING.md", "BUNDLE_TRANSFER.md", "CHANGELOG.md", "CHARACTER_COMPATIBILITY.md", "CONTRIBUTING.md",
    "DIAGNOSTICS_EXPORT.md",
    "EDITOR_GUIDE.md", "FORMAT_SUPPORT.md",
    "MCP_ARCHITECTURE.md", "MCP_INSTALLATION.md", "MCP_TOOLS_REFERENCE.md",
    "MOD_BUILDING.md", "PALETTE_INTEGRATION.md", "PALETTE_STUDIO.md",
    "PROJECT_FORMAT.md", "ROADMAP.md", "SECURITY.md", "SKILLS_GUIDE.md",
    "SPRITE_EXTRACTION.md", "SPRITE_RECONSTRUCTION.md", "TECHNICAL_DECISIONS.md",
]

# Game/proprietary/binary artefacts that must never be committed.
FORBIDDEN_SUFFIXES = {
    ".cg", ".pat", ".ha6", ".pal", ".exe", ".dll", ".lib", ".obj", ".pdb",
    ".appimage", ".zip", ".d3d12", ".pak", ".ttf", ".otf", ".so", ".dylib",
}
BINARY_SUFFIXES = {".png"}
ALLOWED_BINARY = {"packaging/uni2-modsprites-addon.png"}
SKIP_DIRS = {".git", "build", "build-addon", "build-mod", "dist", "out", ".cache", "__pycache__"}
# Ignored CMake build trees such as build-asan/ or cmake-build-*/.
SKIP_DIR_PREFIXES = ("build-", "cmake-build-")


def is_skipped_dir(part: str, names: set[str]) -> bool:
    return part in names or part.startswith(SKIP_DIR_PREFIXES)

LINK_RE = re.compile(r"\[[^\]]*\]\(([^)]+)\)")

# Architecture guard: the project ships a native UNI2-IM add-on (API v7) and
# must not reintroduce the removed source-patch flow or patched UNI2-IM builds.
FORBIDDEN_ARCHITECTURE = [
    "SpriteVariants",
    "integration/uni2-im",
    "uni2-im-sprite-variants",
    "UNI2_IM_SOURCE_DIR",
    "UNI2_IM_BIN_DIR",
    "uni2-im-binaries",
    "patched UNI2-IM",
]
ASSEMBLER_FORBIDDEN = ("dinput8.dll", "UNI2ModLoader.exe", "UNI2IMUpdater.exe", "uni2-im-binaries", "SpriteVariants")
TEXT_SUFFIXES = {".md", ".py", ".yml", ".yaml", ".txt", ".json", ".cpp", ".h", ".ps1", ".sh", ".cmake", ".desktop", ".lua", ".ini"}
FORBIDDEN_WALK_SKIP = {".git", "build", "build-addon", "build-mod", "dist", "out", ".cache", "__pycache__", "third_party"}
SCRIPT_COMMANDS = (
    "uni2-sprite", "tool-info", "game-list", "import-character",
    "palette-info", "palette-set", "palette-reset",
    "export-bundle", "import-bundle", "export-diagnostics",
    "build-variation", "validate-package", "install-variation", "list-packages", "run-lua",
)


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def fail(errors, msg):
    errors.append(msg)


def check_required(errors):
    for rel in REQUIRED:
        if not (ROOT / rel).is_file():
            fail(errors, f"missing required file: {rel}")
    for rel in LOCALIZED_DOCS:
        for lang in ("pt-BR", "es"):
            p = ROOT / "docs" / lang / rel
            if not p.is_file():
                fail(errors, f"missing localized doc: docs/{lang}/{rel}")


def check_links(errors):
    md_files = [ROOT / "README.md", ROOT / "README.pt-BR.md", ROOT / "README.es.md"]
    md_files += sorted((ROOT / "docs").glob("*.md"))
    md_files += sorted((ROOT / "docs" / "pt-BR").glob("*.md"))
    md_files += sorted((ROOT / "docs" / "es").glob("*.md"))
    md_files += sorted((ROOT / "skills").glob("*/*/SKILL.md"))
    md_files += [ROOT / "inbox" / "README.md",
                 ROOT / "scripts" / "README.md",
                 ROOT / "scripts" / "linux" / "README.md",
                 ROOT / "scripts" / "windows" / "README.md",
                 ROOT / "mcp" / "servers" / "README.md", ROOT / "mcp" / "tools" / "README.md"]
    for path in md_files:
        if not path.is_file():
            continue
        text = path.read_text(encoding="utf-8")
        # ignore fenced code blocks
        text = re.sub(r"```.*?```", "", text, flags=re.DOTALL)
        for target in LINK_RE.findall(text):
            target = target.split("#", 1)[0].strip()
            if not target or re.match(r"^[a-z]+://", target) or target.startswith("mailto:"):
                continue
            if target.startswith("<") and target.endswith(">"):
                target = target[1:-1]
            if target.startswith("/"):
                continue
            resolved = (path.parent / target).resolve()
            if not resolved.exists():
                fail(errors, f"broken link in {path.relative_to(ROOT)}: {target}")


def check_binary_and_forbidden(errors):
    for path in ROOT.rglob("*"):
        rel_parts = path.relative_to(ROOT).parts
        if any(is_skipped_dir(part, SKIP_DIRS) for part in rel_parts):
            continue
        if not path.is_file():
            continue
        rel = path.relative_to(ROOT).as_posix()
        suffix = path.suffix.lower()
        if rel.startswith("tests/fixtures/synthetic/") and suffix in {".cg", ".pat", ".ha6", ".pal"}:
            # Synthetic, non-game fixtures generated by tests/fixtures/make_fixtures.py.
            if path.stat().st_size > 200_000:
                fail(errors, f"synthetic fixture unexpectedly large: {rel}")
            continue
        if suffix in FORBIDDEN_SUFFIXES:
            fail(errors, f"forbidden game/binary artefact in repository: {rel}")
        if suffix in BINARY_SUFFIXES and rel not in ALLOWED_BINARY:
            fail(errors, f"unexpected binary image in repository: {rel}")
        if path.stat().st_size > 2_000_000:
            fail(errors, f"large file (>2 MB) in repository: {rel}")


def check_mcp(errors):
    index_path = ROOT / "mcp" / "schemas" / "index.json"
    index = json.loads(index_path.read_text(encoding="utf-8"))
    tools = index["tools"]
    if index.get("tool_count") != len(tools):
        fail(errors, "mcp/schemas/index.json tool_count mismatch")
    names = [t["name"] for t in tools]
    if len(names) != len(set(names)):
        fail(errors, "duplicate MCP tool names in index")
    if len(tools) != 51:
        fail(errors, f"expected 51 MCP tools, found {len(tools)}")
    domains = sorted({t["domain"] for t in tools})
    if len(domains) != 11:
        fail(errors, f"expected 11 MCP domains, found {len(domains)}: {domains}")
    for name in names:
        if not (ROOT / "mcp" / "schemas" / "tools" / f"{name}.json").is_file():
            fail(errors, f"missing schema file for tool {name}")
        if not (ROOT / "mcp" / "tools" / f"{name}.md").is_file():
            fail(errors, f"missing tool note for {name}")
    for domain in domains:
        if not (ROOT / "mcp" / "servers" / f"{domain}.md").is_file():
            fail(errors, f"missing server note for domain {domain}")
    for lang_path in ["docs/MCP_TOOLS_REFERENCE.md", "docs/pt-BR/MCP_TOOLS_REFERENCE.md",
                      "docs/es/MCP_TOOLS_REFERENCE.md"]:
        text = read(lang_path)
        for name in names:
            if f"`{name}`" not in text:
                fail(errors, f"{lang_path} does not mention tool {name}")


def check_knowledge_and_characters(errors):
    knowledge = json.loads(read("knowledge/index.json"))
    facts = knowledge["facts"]
    ids = {f["id"] for f in facts}
    if len(ids) != len(facts):
        fail(errors, "duplicate knowledge fact ids")
    allowed_classes = set(knowledge["classifications"])
    for fact in facts:
        if fact.get("classification") not in allowed_classes:
            fail(errors, f"knowledge fact {fact.get('id')} has invalid classification")
        for key in ("id", "category", "title", "summary", "body", "source", "classification"):
            if not fact.get(key):
                fail(errors, f"knowledge fact {fact.get('id')} missing field {key}")
        if fact.get("classification") == "Confirmed inside the game":
            fail(errors, f"fact {fact['id']} claims in-game confirmation without evidence")
    char_facts = [f for f in facts if f.get("category") == "character"]
    if len(char_facts) != 28:
        fail(errors, f"expected 28 character facts, found {len(char_facts)}")
    char_dirs = sorted(p for p in (ROOT / "characters").glob("chr*") if p.is_dir())
    if len(char_dirs) != 28:
        fail(errors, f"expected 28 character folders, found {len(char_dirs)}")
    doc_files = ["CHARACTER.md", "FILE_FORMATS.md", "SPRITE_STRUCTURE.md",
                 "ANIMATION_MAPPING.md", "PALETTE_INFORMATION.md", "LIMITATIONS.md",
                 "VALIDATION_REPORT.md"]
    for cdir in char_dirs:
        for name in doc_files:
            for base in (cdir, cdir / "pt-BR", cdir / "es"):
                p = base / name
                if not p.is_file() or p.stat().st_size < 50:
                    fail(errors, f"missing/empty localized character doc: {p.relative_to(ROOT)}")
    # Generated compatibility matrix must mention all 28 character IDs.
    for lang in ("", "pt-BR/", "es/"):
        text = read(f"docs/{lang}CHARACTER_COMPATIBILITY.md")
        for cid in [f"chr{i:03d}" for i in range(28)]:
            if cid not in text:
                fail(errors, f"docs/{lang}CHARACTER_COMPATIBILITY.md missing {cid}")


def check_ui_localization(errors):
    ui_h = ROOT / "src" / "editor" / "include" / "sprite" / "UiText.h"
    ui_cpp = ROOT / "src" / "editor" / "src" / "UiText.cpp"
    if not ui_h.is_file() or not ui_cpp.is_file():
        fail(errors, "missing UiText localization sources")
        return
    for lang_file in ("GtkEditor.cpp", "Win32Editor.cpp"):
        text = read(f"src/editor/src/{lang_file}")
        if 'UiText.h' not in text:
            fail(errors, f"{lang_file} does not include UiText.h")
        if text.count("ui(") < 50:
            fail(errors, f"{lang_file} seems to use too few ui() strings")
    table = read("src/editor/src/UiText.cpp")
    keys = re.findall(r'^\t\{"((?:[^"\\]|\\.)*)",\s*"(?:[^"\\]|\\.)*",\s*"(?:[^"\\]|\\.)*"\},', table, re.MULTILINE)
    if len(keys) < 200:
        fail(errors, f"UiText.cpp translation table too small ({len(keys)} entries)")
    used = set()
    for lang_file in ("GtkEditor.cpp", "Win32Editor.cpp"):
        text = read(f"src/editor/src/{lang_file}")
        used.update(re.findall(r'ui\("((?:[^"\\]|\\.)*)"\)', text))
    missing = sorted(k for k in used if k not in keys)
    if missing:
        fail(errors, f"UI strings without translation entry: {missing[:10]}")


def check_no_patch_architecture(errors):
    for path in ROOT.rglob("*"):
        rel_parts = path.relative_to(ROOT).parts
        if any(is_skipped_dir(part, FORBIDDEN_WALK_SKIP) for part in rel_parts):
            continue
        if not path.is_file() or path.suffix.lower() not in TEXT_SUFFIXES:
            continue
        rel = path.relative_to(ROOT).as_posix()
        if rel == "tools/check_repo.py":
            continue
        try:
            text = path.read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError):
            continue
        for token in FORBIDDEN_ARCHITECTURE:
            if token in text:
                fail(errors, f"patch-era reference {token!r} in {rel}")
        if rel.startswith("src/") or rel.startswith("tools/") or rel.startswith(".github/"):
            for token in ("UNI2-IM/Patches", "patched UNI2-IM", "via patch"):
                if token in text:
                    fail(errors, f"patch-era reference {token!r} in {rel}")


def check_english_default(errors):
    # Generated English docs and README must not contain leftover Portuguese
    # status words from earlier drafts (localized dirs and UiText are exempt).
    suspicious = ["Concluído", "Parcialmente implementado", "Não iniciado",
                  "Implementado mas não validado", "Bloqueado"]
    files = [ROOT / "README.md", ROOT / "docs" / "CHANGELOG.md", ROOT / "docs" / "ROADMAP.md",
             ROOT / "docs" / "EDITOR_GUIDE.md", ROOT / "docs" / "BUILDING.md"]
    for path in files:
        if not path.is_file():
            continue
        text = path.read_text(encoding="utf-8")
        for word in suspicious:
            if word in text:
                fail(errors, f"Portuguese status word {word!r} in English file {path.relative_to(ROOT)}")
    for path in sorted((ROOT / "docs").glob("*.md")):
        text = path.read_text(encoding="utf-8")
        if re.search(r"\bTODO\b|\bTBD\b|\bFIXME\b", text):
            fail(errors, f"placeholder TODO/TBD/FIXME in {path.relative_to(ROOT)}")
    building = read("docs/BUILDING.md")
    if "unic2-modsprites-addon" in building:
        fail(errors, "docs/BUILDING.md has the mistyped desktop file name")
    if not (ROOT / "packaging" / "uni2-modsprites-addon.desktop").is_file():
        fail(errors, "missing packaging/uni2-modsprites-addon.desktop")


def check_json_and_workflows(errors):
    for rel in ["mcp/schemas/index.json", "knowledge/index.json",
                "docs/mcp/claude_desktop_config.json", "docs/mcp/vscode_mcp.json",
                "docs/mcp/cursor_mcp.json"]:
        try:
            json.loads(read(rel))
        except Exception as exc:  # noqa: BLE001
            fail(errors, f"invalid JSON {rel}: {exc}")
    ci = read(".github/workflows/ci.yml")
    rel = read(".github/workflows/release.yml")
    for name in ("tools/check_repo.py", "tools/validate_skills.py", "tools/verify_addon.py",
                 "packaging/build_appimage.sh", "uni2_modsprites_addon"):
        if name not in ci:
            fail(errors, f"ci.yml does not reference {name}")
    if "tools/assemble_scripts.py" not in ci:
        fail(errors, "ci.yml does not reference tools/assemble_scripts.py")
    for needle in ("scripts/linux/tool-info.sh", "scripts\\windows\\tool-info.ps1"):
        if needle not in ci:
            fail(errors, f"ci.yml does not smoke test {needle}")
    for name in ("tools/build_mod.ps1", "tools/assemble_mod.py", "tools/verify_addon.py",
                 "packaging/build_appimage.sh", "tools/assemble_scripts.py"):
        if name not in rel:
            fail(errors, f"release.yml does not reference {name}")
    if "windows-x64.zip" not in rel or "-mod.zip" not in rel or ".AppImage" not in rel:
        fail(errors, "release.yml must publish Windows zip, Mod zip and AppImage")
    for token in ("-scripts-linux.zip", "-scripts-windows.zip"):
        if token not in rel:
            fail(errors, f"release.yml must publish script pack asset pattern {token}")
    appimage_script = read("packaging/build_appimage.sh")
    for needle in ("packaging/AppRun", 'AppRun" --help', 'AppRun" cli version', 'AppRun" mcp --list-tools'):
        if needle not in appimage_script:
            fail(errors, f"packaging/build_appimage.sh is missing AppRun dispatcher step: {needle}")
    expected_version_sed = (
        "sed -n 's/.*constexpr const char\\* kVersion = \"\\(.*\\)\";/\\1/p' "
        "src/core/include/sprite/Version.h"
    )
    if rel.count(expected_version_sed) != 4:
        fail(errors, "release.yml version extraction command is missing or malformed")
    if "assemble_mod.py" not in read("tools/build_mod.ps1") or "uni2_modsprites_addon" not in read("tools/build_mod.ps1"):
        fail(errors, "tools/build_mod.ps1 must build the native add-on and call tools/assemble_mod.py")
    # The Mod must not contain or build patched UNI2-IM binaries.
    for token in (ASSEMBLER_FORBIDDEN):
        if token in read("tools/assemble_mod.py"):
            fail(errors, f"tools/assemble_mod.py must not contain patch-era token {token!r}")
    # CLI and MCP project identity.
    version = read("src/core/include/sprite/Version.h")
    if "Uni2-ModSprites-Addon" not in version:
        fail(errors, "Version.h project identity is not Uni2-ModSprites-Addon")
    if "MrWest" not in read("LICENSE"):
        fail(errors, "LICENSE does not name MrWest")


def check_script_packs(errors):
    for name in SCRIPT_COMMANDS:
        linux = ROOT / "scripts" / "linux" / f"{name}.sh"
        windows = ROOT / "scripts" / "windows" / f"{name}.ps1"
        if not linux.is_file():
            fail(errors, f"missing Linux script wrapper: {linux.relative_to(ROOT)}")
        elif not linux.read_text(encoding="utf-8").startswith("#!/usr/bin/env bash"):
            fail(errors, f"Linux wrapper without bash shebang: {linux.relative_to(ROOT)}")
        if not windows.is_file():
            fail(errors, f"missing Windows script wrapper: {windows.relative_to(ROOT)}")
        elif not windows.read_text(encoding="utf-8").startswith("#Requires -Version 5.1"):
            fail(errors, f"Windows wrapper without #Requires directive: {windows.relative_to(ROOT)}")
    for rel in ("scripts/linux/_common.sh", "scripts/windows/_common.ps1",
                "scripts/linux/README.md", "scripts/windows/README.md",
                "scripts/lua/project-summary.lua", "scripts/lua/palette-summary.lua",
                "scripts/lua/list-edited.lua", "tools/assemble_scripts.py"):
        if not (ROOT / rel).is_file():
            fail(errors, f"missing script pack component: {rel}")


def main():
    errors = []
    check_required(errors)
    check_links(errors)
    check_script_packs(errors)
    check_binary_and_forbidden(errors)
    check_mcp(errors)
    check_knowledge_and_characters(errors)
    check_ui_localization(errors)
    check_no_patch_architecture(errors)
    check_english_default(errors)
    check_json_and_workflows(errors)
    if errors:
        print(f"check_repo: {len(errors)} error(s)")
        for err in errors:
            print(" -", err)
        return 1
    print("check_repo: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())

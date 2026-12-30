#!/usr/bin/env python3
"""Validate skills/**/SKILL.md files.

Checks:
  - YAML frontmatter with `name` (lowercase slug) and non-empty `description`;
  - `# Title` followed by the required sections in order:
    Objective, Prerequisites, Knowledge, MCP Tools, Procedure, Examples, Cautions,
    Limitations, Error Handling, Validation, References;
  - every MCP tool name mentioned in the MCP Tools section exists in
    mcp/schemas/index.json (or its generated reference);
  - relative Markdown links resolve to existing files;
  - no unfounded claim of in-game validation.

Exit code 1 on any error. Run from anywhere: paths resolve from the repository root.
"""
import json
import re
import sys
from pathlib import Path

SECTIONS = [
    "Objective", "Prerequisites", "Knowledge", "MCP Tools", "Procedure",
    "Examples", "Cautions", "Limitations", "Error Handling", "Validation",
    "References",
]
SLUG_RE = re.compile(r"^[a-z0-9][a-z0-9-]*$")
TOOL_RE = re.compile(r"`([a-z][a-z0-9]*_[a-z0-9_]+)`")
LINK_RE = re.compile(r"\[[^\]]*\]\(([^)]+)\)")
INGAME_CLAIM_RE = re.compile(
    r"\b(?:confirmed|validated|verified)\s+inside\s+the\s+game\b", re.IGNORECASE)


def main():
    repo = Path(__file__).resolve().parent.parent
    index = json.loads((repo / "mcp" / "schemas" / "index.json").read_text(encoding="utf-8"))
    tools = {t["name"] for t in index["tools"]}
    skills_root = repo / "skills"
    if not skills_root.is_dir():
        print("ERROR: skills/ directory is missing")
        return 1
    skill_files = sorted(skills_root.glob("*/*/SKILL.md"))
    errors = []
    seen_names = {}
    for path in skill_files:
        rel = path.relative_to(repo)
        text = path.read_text(encoding="utf-8")
        lines = text.splitlines()
        if not lines or lines[0].strip() != "---":
            errors.append(f"{rel}: missing YAML frontmatter")
            continue
        try:
            end = lines.index("---", 1)
        except ValueError:
            errors.append(f"{rel}: unterminated YAML frontmatter")
            continue
        meta = {}
        for line in lines[1:end]:
            if ":" in line:
                key, value = line.split(":", 1)
                meta[key.strip()] = value.strip()
        name = meta.get("name", "")
        desc = meta.get("description", "")
        if not SLUG_RE.match(name):
            errors.append(f"{rel}: frontmatter name {name!r} is not a lowercase slug")
        if name in seen_names:
            errors.append(f"{rel}: duplicate skill name {name!r} (also {seen_names[name]})")
        seen_names[name] = str(rel)
        if len(desc) < 10:
            errors.append(f"{rel}: frontmatter description is missing or too short")

        body = "\n".join(lines[end + 1:])
        h1 = re.search(r"^# .+$", body, re.MULTILINE)
        if not h1:
            errors.append(f"{rel}: missing '# Title' heading")
        headings = re.findall(r"^## (.+?)\s*$", body, re.MULTILINE)
        if headings != SECTIONS:
            errors.append(f"{rel}: sections must be exactly {SECTIONS}, got {headings}")

        # Tool names in the MCP Tools section.
        mcp_sec = re.search(r"^## MCP Tools\s*$(.*?)^## ", body, re.MULTILINE | re.DOTALL)
        if mcp_sec:
            mentioned = set(TOOL_RE.findall(mcp_sec.group(1)))
            unknown = sorted(mentioned - tools)
            if unknown:
                errors.append(f"{rel}: unknown MCP tool(s) in MCP Tools: {', '.join(unknown)}")
            if not mentioned:
                errors.append(f"{rel}: MCP Tools section names no tools")

        # Relative links must resolve.
        for target in LINK_RE.findall(body):
            target = target.split("#", 1)[0].strip()
            if not target or re.match(r"^[a-z]+://", target) or target.startswith("mailto:"):
                continue
            resolved = (path.parent / target).resolve()
            if not resolved.exists():
                errors.append(f"{rel}: broken link {target!r}")

        # No unfounded in-game validation claims: the exact phrase may only appear
        # inside a sentence stating it was NOT performed / pending.
        for m in INGAME_CLAIM_RE.finditer(body):
            context = body[max(0, m.start() - 80):m.end() + 80].lower()
            if not any(neg in context for neg in (
                    "not ", "never", "pending", "no ", "without", "unverified", "not yet")):
                errors.append(f"{rel}: unfounded in-game claim near {m.group(0)!r}")
        if "not verified" not in text.lower() and "not been verified" not in text.lower() \
                and "under investigation" not in text.lower():
            errors.append(f"{rel}: must state the honest in-game status (not verified / under investigation)")

        if re.search(r"\bTODO\b|\bTBD\b|\bFIXME\b", body):
            errors.append(f"{rel}: contains TODO/TBD/FIXME placeholder")

    # Every group must exist and every character must have a Skill.
    for group in ("general", "workflows", "characters", "palettes"):
        if not (skills_root / group).is_dir():
            errors.append(f"missing skills/{group}/ group")
    knowledge = json.loads((repo / "knowledge" / "index.json").read_text(encoding="utf-8"))
    char_ids = sorted(f["id"].split("-", 1)[1] for f in knowledge["facts"]
                      if f.get("category") == "character")
    have_char_ids = sorted({p.parent.name.split("-", 1)[0]
                            for p in skills_root.glob("characters/*/SKILL.md")})
    if char_ids != have_char_ids:
        errors.append(f"character skills mismatch: expected {char_ids}, got {have_char_ids}")

    if errors:
        print(f"validate_skills: {len(errors)} error(s)")
        for err in errors:
            print(" -", err)
        return 1
    print(f"validate_skills: OK ({len(skill_files)} skills across 4 groups)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

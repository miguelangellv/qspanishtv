#!/usr/bin/env python3
"""Genera el changelog en Markdown a partir de los commits de git.

Uso:
    changelog.py <rango-de-git>

Ejemplo:
    changelog.py v26.11.2..HEAD
    changelog.py HEAD                # cuando todavía no hay releases

Los commits se agrupan siguiendo Conventional Commits. Los commits que no
siguen ese formato se incluyen en «Otros cambios» para no perder información.
"""

from __future__ import annotations

import os
import re
import subprocess
import sys

# Orden en el que aparecen las secciones del changelog.
SECTION_TITLES = {
    "breaking": "⚠️ Cambios incompatibles",
    "feat": "✨ Novedades",
    "fix": "🐛 Correcciones",
    "perf": "⚡ Rendimiento",
    "refactor": "♻️ Refactorización",
    "docs": "📝 Documentación",
    "test": "✅ Pruebas",
    "build": "📦 Compilación",
    "ci": "🤖 Integración continua",
    "chore": "🧹 Mantenimiento",
    "style": "🎨 Estilo",
    "other": "🔧 Otros cambios",
}

TYPE_ALIASES = {
    "feature": "feat",
    "bugfix": "fix",
    "hotfix": "fix",
    "deps": "build",
    "tests": "test",
}

CONVENTIONAL = re.compile(
    r"^(?P<type>[A-Za-z]+)(?:\((?P<scope>[^)]+)\))?(?P<breaking>!)?:\s*(?P<subject>.+)$"
)

FIELD = "\x1f"
RECORD = "\x1e"


def git(*args: str) -> str:
    return subprocess.check_output(["git", *args], text=True).strip()


def main() -> int:
    range_spec = sys.argv[1] if len(sys.argv) > 1 else "HEAD"

    raw = git(
        "log",
        range_spec,
        "--no-merges",
        f"--pretty=format:%H{FIELD}%h{FIELD}%s{RECORD}",
    )

    repository = os.environ.get("GITHUB_REPOSITORY", "")
    server = os.environ.get("GITHUB_SERVER_URL", "https://github.com")
    base_url = f"{server}/{repository}" if repository else ""

    sections: dict[str, list[str]] = {key: [] for key in SECTION_TITLES}

    for record in raw.split(RECORD):
        record = record.strip("\n")
        if not record:
            continue

        parts = record.split(FIELD)
        if len(parts) != 3:
            continue
        full_hash, short_hash, subject = parts

        match = CONVENTIONAL.match(subject)
        breaking = False
        if match:
            commit_type = match.group("type").lower()
            commit_type = TYPE_ALIASES.get(commit_type, commit_type)
            breaking = bool(match.group("breaking"))
            text = match.group("subject").strip()
            scope = match.group("scope")
            if scope:
                text = f"**{scope}:** {text}"
        else:
            commit_type = "other"
            text = subject.strip()

        if breaking:
            section = "breaking"
        elif commit_type in SECTION_TITLES:
            section = commit_type
        else:
            section = "other"

        if base_url:
            reference = f"[{short_hash}]({base_url}/commit/{full_hash})"
        else:
            reference = short_hash

        sections[section].append(f"- {text} ({reference})")

    lines: list[str] = []
    for key, title in SECTION_TITLES.items():
        entries = sections[key]
        if not entries:
            continue
        if lines:
            lines.append("")
        lines.append(f"### {title}")
        lines.append("")
        lines.extend(entries)

    if not lines:
        lines.append("_No hay cambios registrados._")

    print("\n".join(lines))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

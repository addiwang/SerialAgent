#!/usr/bin/env python3
# SerialAgent offline help resource sync tool (GPL-3.0-or-later).
#
# Builds doc/help/zh/help.json from translated markdown files and embeds both
# English and Chinese offline docs into app/rcc/rcc.qrc under the /help qrc prefix.
# Pure stdlib, Python 3.9 compatible.
#
# Usage:
#   python3 scripts/sync-help-resources.py           # build manifest + update rcc.qrc
#   python3 scripts/sync-help-resources.py --check   # only run QA checks (exit 1 on problems)

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HELP_EN = ROOT / "doc/help"
HELP_ZH = HELP_EN / "zh"
QRC = ROOT / "app/rcc/rcc.qrc"

DROP_PRO_IDS = {"pro-vs-free", "offline-activation", "earn-pro-license", "support-serial-studio"}

SECTION_ZH = {
    "Basics": "基础入门",
    "Connectivity": "连接与协议",
    "Drivers": "接口与驱动",
    "Configuration": "看板与配置",
    "Scripting & Data Logic": "脚本与数据处理",
    "Data Management": "数据与记录",
    "Integration": "集成与自动化",
    "Architecture": "架构与性能",
    "Support": "排障与问答",
    "About": "关于 Serial Agent",
    "Licensing": "许可与隐私",
}

LINK_MD_RE = re.compile(r"\[([^\]]*)\]\(([^)]+\.md(?:#[^)]*)?)\)")


def first_h1(text):
    for line in text.splitlines():
        s = line.strip()
        if s.startswith("# "):
            title = s[2:].strip()
            title = title.replace("**", "").replace("`", "")
            return title
    return ""


def has_cjk(text):
    return sum(1 for ch in text if "\u4e00" <= ch <= "\u9fff")


def clean_links(text, available_md):
    removed = []

    def repl(m):
        label = m.group(1)
        target = m.group(2)
        if target.startswith(("http://", "https://", "mailto:")):
            return m.group(0)
        raw_path = target.split("#")[0]
        if "examples/" in raw_path:
            suffix = raw_path[raw_path.index("examples/"):]
            return "[%s](https://github.com/addiwang/SerialAgent/blob/develop/%s)" % (label, suffix)
        fname = raw_path.rsplit("/", 1)[-1]
        if fname in available_md:
            return "[%s](%s)" % (label, fname)
        removed.append(target)
        return label

    return LINK_MD_RE.sub(repl, text), removed


def sync_manifest(check_only=False):
    en_pages = json.loads((HELP_EN / "help.json").read_text(encoding="utf-8"))
    zh_targets = [p for p in en_pages if p["id"] not in DROP_PRO_IDS]

    problems = []
    warnings = []
    manifest = []

    for p in zh_targets:
        f = p["file"]
        zp = HELP_ZH / f
        src_text = (HELP_EN / f).read_text(encoding="utf-8")
        if not zp.exists():
            problems.append("MISSING: %s" % f)
            continue

        text = zp.read_text(encoding="utf-8")
        cjk = has_cjk(text)
        if cjk < 30:
            problems.append("TOO FEW CHINESE CHARS (%d): %s" % (cjk, f))

        src_fences = src_text.count("```")
        dst_fences = text.count("```")
        if src_fences != dst_fences:
            problems.append("CODE FENCE MISMATCH (%d vs %d): %s" % (src_fences, dst_fences, f))

        ratio = len(text.encode("utf-8")) / max(1, len(src_text.encode("utf-8")))
        if ratio < 0.35:
            warnings.append("LOW LENGTH RATIO (%.2f, may be truncated): %s" % (ratio, f))

        title = first_h1(text)
        if not title:
            problems.append("NO H1 TITLE: %s" % f)
            title = p["title"]

        manifest.append({
            "id": p["id"],
            "title": title,
            "section": SECTION_ZH.get(p["section"], "基础入门"),
            "file": f,
        })

    # Clean links pointing to files that are not bundled in zh
    available_md = {f.name for f in HELP_ZH.glob("*.md")} | {p["file"] for p in manifest}
    stripped_total = 0
    if not check_only:
        for entry in manifest:
            zp = HELP_ZH / entry["file"]
            text = zp.read_text(encoding="utf-8")
            cleaned, removed = clean_links(text, available_md)
            if removed:
                stripped_total += len(removed)
                zp.write_text(cleaned, encoding="utf-8")

    if warnings:
        print("WARNINGS:")
        for w in warnings:
            print("  " + w)
    if problems:
        print("PROBLEMS (%d):" % len(problems), file=sys.stderr)
        for pr in problems:
            print("  " + pr, file=sys.stderr)
        return None

    if not check_only:
        (HELP_ZH / "help.json").write_text(
            json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8"
        )

    print("Chinese manifest entries: %d (links stripped to non-zh files: %d)" % (len(manifest), stripped_total))
    return manifest


def update_qrc():
    lines = []

    def add(alias, rel_src):
        lines.append('        <file alias="%s">%s</file>' % (alias, rel_src))

    # English: all markdown files (including small legacy redirect stubs) + original help.json
    add("en/help.json", "../../doc/help/help.json")
    for p in sorted(HELP_EN.glob("*.md")):
        add("en/" + p.name, "../../doc/help/" + p.name)

    # Chinese: manifest + all translated markdown files
    add("zh/help.json", "../../doc/help/zh/help.json")
    for p in sorted(HELP_ZH.glob("*.md")):
        add("zh/" + p.name, "../../doc/help/zh/" + p.name)

    block = (
        "<qresource prefix=\"/help\">\n"
        + "\n".join(lines)
        + "\n    </qresource>\n"
    )

    qrc_text = QRC.read_text(encoding="utf-8")
    qrc_text = re.sub(
        r'<qresource prefix="/help">.*?</qresource>\s*',
        "",
        qrc_text,
        flags=re.S,
    )
    qrc_text = qrc_text.replace("</RCC>", block + "</RCC>")
    QRC.write_text(qrc_text, encoding="utf-8")
    print("rcc.qrc /help resource entries written: %d" % len(lines))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()

    manifest = sync_manifest(check_only=args.check)
    if manifest is None:
        return 1

    if not args.check:
        update_qrc()
    return 0


if __name__ == "__main__":
    sys.exit(main())

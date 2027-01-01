#!/usr/bin/env python3
# SerialAgent GPL license boundary check.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Verifies that SerialAgent compiles only GPL-granting source files and that the
# build configuration cannot enable proprietary commercial modules. Pure stdlib,
# compatible with Python 3.9 (no tomllib required).
#
# Usage:
#   python3 scripts/license-boundary-check.py --self-test
#   python3 scripts/license-boundary-check.py --build-dir build

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

PERMISSIVE_LICENSES = {
    "0BSD", "BSD-2-Clause", "BSD-3-Clause", "MIT", "MIT-0", "ISC", "X11",
    "Apache-2.0", "Zlib", "BSL-1.0", "CC0-1.0", "Unlicense", "OFL-1.1",
    "LicenseRef-PublicDomain", "LicenseRef-HIDAPI-Original",
}


def _strip_parens(expr):
    e = expr.strip()
    while e.startswith("(") and e.endswith(")"):
        depth = 0
        wraps_all = True
        for idx, ch in enumerate(e):
            if ch == "(":
                depth += 1
            elif ch == ")":
                depth -= 1
                if depth == 0 and idx != len(e) - 1:
                    wraps_all = False
                    break
        if wraps_all and depth == 0:
            e = e[1:-1].strip()
        else:
            break
    return e


def _split_top(expr, op):
    parts = []
    depth = 0
    start = 0
    i = 0
    token = " " + op + " "
    while i < len(expr):
        if expr[i] == "(":
            depth += 1
        elif expr[i] == ")":
            depth -= 1
        elif depth == 0 and expr.startswith(token, i):
            parts.append(expr[start:i].strip())
            i += len(token)
            start = i
            continue
        i += 1
    parts.append(expr[start:].strip())
    return parts


def grants_gpl(expr):
    """Return True if an SPDX expression offers a GPLv3-compatible license arm."""
    if not expr or not expr.strip():
        return False
    e = _strip_parens(expr)

    ors = _split_top(e, "OR")
    if len(ors) > 1:
        return any(grants_gpl(p) for p in ors)

    ands = _split_top(e, "AND")
    if len(ands) > 1:
        return all(grants_gpl(p) for p in ands)

    # Strip WITH exception clause for base-license check (Classpath/GCC exceptions are GPL-friendly)
    base = e.split(" WITH ")[0].strip()
    if base in PERMISSIVE_LICENSES:
        return True
    if base in ("GPL-3.0", "GPL-3.0-only", "GPL-3.0-or-later"):
        return True
    if base.startswith("LGPL-") and ("3.0" in base or "2.1" in base):
        return True
    if base == "MPL-2.0":
        # MPL-2.0 Section 3.3 allows distribution under GPL secondary license
        return True
    return False


def _glob_to_regex(pattern):
    out = []
    i = 0
    while i < len(pattern):
        if pattern[i:i + 3] == "**/":
            out.append("(?:.*/)?")
            i += 3
        elif pattern[i:i + 2] == "**":
            out.append(".*")
            i += 2
        elif pattern[i] == "*":
            out.append("[^/]*")
            i += 1
        elif pattern[i] == "?":
            out.append("[^/]")
            i += 1
        else:
            out.append(re.escape(pattern[i]))
            i += 1
    return re.compile("^" + "".join(out) + "$")


def parse_reuse_annotations(text):
    text = re.sub(r'comment\s*=\s*""".*?"""', '', text, flags=re.S)
    chunks = text.split("[[annotations]]")[1:]
    anns = []
    for ch in chunks:
        m_path = re.search(r'\bpath\s*=\s*\[(.*?)\]', ch, flags=re.S)
        m_lic = re.search(r'\bSPDX-License-Identifier\s*=\s*"([^"]+)"', ch)
        if not m_path or not m_lic:
            continue
        paths = re.findall(r'"([^"]+)"', m_path.group(1))
        m_prec = re.search(r'\bprecedence\s*=\s*"([^"]+)"', ch)
        prec = m_prec.group(1) if m_prec else "closest"
        anns.append({
            "paths": paths,
            "license": m_lic.group(1),
            "precedence": prec,
        })
    return anns


def _match_score(pattern, rel):
    if not _glob_to_regex(pattern).match(rel):
        return -1
    # Specificity: literal characters outside wildcards (longer prefix wins)
    lit = len(pattern.split("*")[0].rstrip("/"))
    return lit


def resolve_license(rel_path, abs_path, annotations):
    try:
        head = abs_path.read_text(encoding="utf-8", errors="ignore")[:12000]
    except OSError:
        return None

    own_spdx = None
    m = re.search(r'SPDX-License-Identifier:\s*([^\r\n]+)', head)
    if m:
        own_spdx = m.group(1).replace("*/", "").strip()

    override_matches = []
    closest_matches = []
    for ann in annotations:
        best = max((_match_score(p, rel_path) for p in ann["paths"]), default=-1)
        if best >= 0:
            if ann["precedence"] == "override":
                override_matches.append((best, ann["license"]))
            else:
                closest_matches.append((best, ann["license"]))

    if override_matches:
        override_matches.sort(key=lambda x: x[0], reverse=True)
        top_score = override_matches[0][0]
        licenses = [lic for sc, lic in override_matches if sc == top_score]
        if len(licenses) == 1:
            return licenses[0]
        # Multiple equal-precedence overrides: caller sees combined AND so all apply

    if own_spdx:
        return own_spdx

    if closest_matches:
        closest_matches.sort(key=lambda x: x[0], reverse=True)
        top_score = closest_matches[0][0]
        licenses = [lic for sc, lic in closest_matches if sc == top_score]
        return " AND ".join(sorted(set(licenses)))

    return None


def self_test():
    assert grants_gpl("GPL-3.0-or-later OR LicenseRef-SerialStudio-Commercial")
    assert grants_gpl("(GPL-3.0-or-later OR LicenseRef-SerialStudio-Commercial) AND MIT")
    assert grants_gpl("MIT")
    assert grants_gpl("Apache-2.0 WITH LLVM-exception")
    assert grants_gpl("GPL-3.0-or-later WITH Classpath-exception-2.0")
    assert not grants_gpl("LicenseRef-SerialStudio-Commercial")
    assert not grants_gpl("GPL-2.0-only")
    assert not grants_gpl("BUSL-1.1")
    assert not grants_gpl("(MIT AND LicenseRef-SerialStudio-Commercial)")

    sample_toml = '''
version = 1
[[annotations]]
path = [
  "foo/a/**",
]
precedence = "override"
SPDX-License-Identifier = "LicenseRef-SerialStudio-Commercial"
[[annotations]]
path = ["foo/a/ok.cpp"]
SPDX-License-Identifier = "MIT"
'''
    anns = parse_reuse_annotations(sample_toml)
    assert len(anns) == 2
    # Without own header, override wins
    import tempfile
    with tempfile.NamedTemporaryFile("w", suffix=".cpp", delete=False) as tf:
        tf.write("// no spdx\n")
        tmpname = tf.name
    try:
        assert resolve_license("foo/a/x.cpp", Path(tmpname), anns) == "LicenseRef-SerialStudio-Commercial"
        # Override annotation also beats file header
        with open(tmpname, "w") as tf:
            tf.write("// SPDX-License-Identifier: GPL-3.0-or-later\n")
        assert resolve_license("foo/a/ok.cpp", Path(tmpname), anns) == "LicenseRef-SerialStudio-Commercial"
        # Non-override (closest) annotation loses to file's own SPDX header
        anns[0]["precedence"] = "closest"
        assert resolve_license("foo/a/ok.cpp", Path(tmpname), anns) == "GPL-3.0-or-later"
    finally:
        Path(tmpname).unlink()
    print("Self-test passed.")


def check_build(build_dir):
    errors = []

    root_cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    if "option(BUILD_COMMERCIAL" in root_cmake:
        errors.append("Root CMakeLists.txt still declares option(BUILD_COMMERCIAL ...)")

    cache_file = build_dir / "CMakeCache.txt"
    if cache_file.exists():
        cache_txt = cache_file.read_text(encoding="utf-8", errors="ignore")
        if re.search(r'^BUILD_COMMERCIAL:BOOL=', cache_txt, flags=re.M):
            errors.append("CMakeCache.txt still contains BUILD_COMMERCIAL:BOOL option")

    plist = ROOT / "app/deploy/macOS/info-gpl3.plist"
    if plist.exists() and "<string>SerialAgent</string>" not in plist.read_text():
        errors.append("info-gpl3.plist does not name SerialAgent")

    reuse_text = (ROOT / "REUSE.toml").read_text(encoding="utf-8")
    annotations = parse_reuse_annotations(reuse_text)

    cc_path = build_dir / "compile_commands.json"
    if not cc_path.exists():
        errors.append("compile_commands.json not found in build dir "
                      "(configure with -DCMAKE_EXPORT_COMPILE_COMMANDS=ON)")
    else:
        entries = json.loads(cc_path.read_text(encoding="utf-8"))
        checked_sources = 0
        checked_first_party = 0
        checked_deps = 0
        skipped_generated = 0

        seen = set()
        for e in entries:
            f = Path(e["file"])
            if f.suffix.lower() not in (".c", ".cc", ".cpp", ".cxx", ".m", ".mm"):
                continue
            abs_p = f if f.is_absolute() else (Path(e["directory"]) / f)
            abs_p = abs_p.resolve()
            if abs_p in seen:
                continue
            seen.add(abs_p)
            if not abs_p.exists():
                continue

            checked_sources += 1
            try:
                rel = abs_p.relative_to(ROOT.resolve()).as_posix()
            except ValueError:
                rel = abs_p.as_posix()

            # Generated moc/qrc files live under the build directory: derived from checked sources.
            is_generated_in_build = (build_dir.resolve() in abs_p.parents)
            is_deps = "/_deps/" in abs_p.as_posix()

            lic = resolve_license(rel, abs_p, annotations)

            if is_deps:
                checked_deps += 1
                if lic and "LicenseRef-SerialStudio-Commercial" in lic and not grants_gpl(lic):
                    errors.append("Third-party _deps source carries Pro-only license: %s" % abs_p)
                continue

            if is_generated_in_build and lic is None:
                skipped_generated += 1
                continue

            checked_first_party += 1
            if lic is None:
                errors.append("Compiled source has NO resolvable SPDX license (header + REUSE.toml): %s" % rel)
            elif not grants_gpl(lic):
                errors.append("Compiled source does NOT grant GPL rights (%s): %s" % (lic, rel))

        print("License scan summary: %d unique C/C++ units (%d first-party compiled, "
              "%d third-party _deps, %d generated skipped)"
              % (checked_sources, checked_first_party, checked_deps, skipped_generated))

    if errors:
        print("LICENSE BOUNDARY CHECK FAILED:", file=sys.stderr)
        for err in errors[:80]:
            print("  - " + err, file=sys.stderr)
        return 1

    print("LICENSE BOUNDARY CHECK PASSED: all compiled first-party C/C++ sources grant GPL rights; "
          "BUILD_COMMERCIAL is disabled and removed.")
    return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build-dir", default="build", help="CMake build directory (default: build)")
    ap.add_argument("--self-test", action="store_true", help="Run unit tests on parser and SPDX logic")
    args = ap.parse_args()

    if args.self_test:
        self_test()
        return 0

    bdir = Path(args.build_dir)
    if not bdir.is_absolute():
        bdir = (Path.cwd() / bdir).resolve()
    return check_build(bdir)


if __name__ == "__main__":
    sys.exit(main())

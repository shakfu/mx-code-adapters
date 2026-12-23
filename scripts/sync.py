#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Copy adapters from this repo into a host, or report how the host's copy differs.

    sync.py check HOST [ADAPTER ...]
    sync.py copy  HOST [ADAPTER ...]

An adapter is source/projects/<name>/ plus the source/thirdparty/<dir>/ folders
its CMakeLists.txt names as ../../thirdparty/<dir>. Without ADAPTER, every
adapter whose folder exists in HOST/source/projects is synced.

- The host's LICENSE.md and CHANGELOG.md in the adapter folder are its own.
- A thirdparty folder the host lacks is skipped: the host keeps that grammar
  elsewhere (joy-max: tree-sitter-joy inside its Joy tree).
- copy deletes files only in the host's adapter folder; extra files in a
  host's thirdparty folder are reported and kept.

check exits 1 when anything differs.
"""
import argparse
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HOST_OWNED = {"LICENSE.md", "CHANGELOG.md"}
IGNORED = {".DS_Store", "__pycache__"}


def adapters(root):
    return sorted(p.parent.name for p in (root / "source/projects").glob("*/CMakeLists.txt"))


def thirdparty_dirs(adapter_dir):
    text = (adapter_dir / "CMakeLists.txt").read_text()
    return sorted(set(re.findall(r"\.\./\.\./thirdparty/([A-Za-z0-9_.-]+)", text)))


def files(top):
    """Relative paths of the files under `top`, without IGNORED parts."""
    if not top.is_dir():
        return set()
    return {
        p.relative_to(top)
        for p in top.rglob("*")
        if p.is_file() and not IGNORED.intersection(p.relative_to(top).parts)
    }


def compare(src, dst, keep=frozenset()):
    """(changed, missing, extra) relative paths; `keep` names are not extra."""
    a, b = files(src), files(dst)
    # Not filecmp: it caches by size and mtime, which a copy can leave unchanged.
    changed = sorted(p for p in a & b if (src / p).read_bytes() != (dst / p).read_bytes())
    missing = sorted(a - b)
    extra = sorted(p for p in b - a if p.name not in keep)
    return changed, missing, extra


def plan(root, host, names):
    """(label, src, dst, keep, delete_extra) per folder, and notes on skipped ones."""
    pairs, notes = [], []
    for name in names:
        src = root / "source/projects" / name
        pairs.append((f"projects/{name}", src, host / "source/projects" / name, HOST_OWNED, True))
        for d in thirdparty_dirs(src):
            dst = host / "source/thirdparty" / d
            if dst.is_dir():
                pairs.append((f"thirdparty/{d}", root / "source/thirdparty" / d, dst, frozenset(), False))
            else:
                notes.append(f"thirdparty/{d}: not in host, skipped")
    return pairs, notes


def run(mode, host, names=None, root=ROOT, out=print):
    """Returns the exit status: 0 when in step (check) or copied (copy)."""
    host = Path(host).resolve()
    known = adapters(root)
    if names:
        unknown = [n for n in names if n not in known]
        if unknown:
            out(f"unknown adapter: {' '.join(unknown)} (known: {' '.join(known)})")
            return 2
    else:
        names = [n for n in known if (host / "source/projects" / n).is_dir()]
        if not names:
            out(f"no adapter of {' '.join(known)} in {host}/source/projects")
            return 2
    pairs, notes = plan(root, host, names)
    differs = False
    copied = deleted = 0
    for label, src, dst, keep, delete_extra in pairs:
        changed, missing, extra = compare(src, dst, keep)
        for tag, paths in (("changed", changed), ("missing", missing), ("extra", extra)):
            for p in paths:
                out(f"{tag:8} {label}/{p.as_posix()}")
        differs |= bool(changed or missing or extra)
        if mode == "copy":
            for p in changed + missing:
                (dst / p).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(src / p, dst / p)
            copied += len(changed) + len(missing)
            if delete_extra:
                for p in extra:
                    (dst / p).unlink()
                deleted += len(extra)
                for d in sorted((d for d in dst.rglob("*") if d.is_dir()), reverse=True):
                    if not any(d.iterdir()):
                        d.rmdir()
    for n in notes:
        out(n)
    if mode == "check":
        out("in step" if not differs else "differs")
        return 1 if differs else 0
    out(f"copied {copied}, deleted {deleted}")
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("mode", choices=["check", "copy"])
    ap.add_argument("host", help="host repository, e.g. ../chuck-max")
    ap.add_argument("adapters", nargs="*", help="default: those the host has")
    a = ap.parse_args(argv)
    return run(a.mode, a.host, a.adapters)


if __name__ == "__main__":
    sys.exit(main())

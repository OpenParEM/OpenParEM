#!/usr/bin/env python3

# script courtesy of Claude AI

"""Delete files in an icons directory that a .qrc file does not use.

    python3 prune_icons.py icons.qrc icons            # preview only
    python3 prune_icons.py icons.qrc icons --delete   # actually delete
"""
import argparse
import os
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

# Kept even if the .qrc does not list them.
ALWAYS_KEEP = ("index.theme", "license", "licence", "copying", "copyright", "authors")


def file_id(path):
    """Identify a file on disk (also copes with case-insensitive filesystems)."""
    st = os.lstat(path)
    return st.st_dev, st.st_ino


def trace(path, keep, depth=0):
    """Mark every symlink on the way to path, and its final file, as needed."""
    if depth > 40:
        raise OSError(f"symlink loop at {path}")
    current = Path(path.anchor)
    for part in path.parts[1:]:
        current = current / part
        if current.is_symlink():
            keep.add(file_id(current))
            target = os.path.normpath(current.parent / os.readlink(current))
            current = trace(Path(target), keep, depth + 1)
    if not current.exists():
        raise FileNotFoundError(path)
    if current.is_file():
        keep.add(file_id(current))
    return current


def trace_tree(path, keep, seen):
    """Like trace(), but a directory keeps everything inside it."""
    real = trace(path, keep)
    if real.is_dir() and real not in seen:
        seen.add(real)
        for child in real.iterdir():
            trace_tree(child, keep, seen)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("qrc", type=Path)
    parser.add_argument("icons_dir", type=Path)
    parser.add_argument("--delete", action="store_true", help="really delete")
    parser.add_argument("--ignore-missing", action="store_true",
                        help="delete even if some .qrc entries do not exist")
    args = parser.parse_args()

    qrc_dir = args.qrc.resolve().parent
    icons = args.icons_dir.resolve()
    if not icons.is_dir():
        sys.exit(f"Not a directory: {icons}")

    keep, seen, missing, used_icons_dir = set(), set(), [], False
    for node in ET.parse(args.qrc).getroot().iter("file"):
        entry = (node.text or "").strip()
        if not entry:
            continue
        path = Path(os.path.normpath(qrc_dir / entry))
        used_icons_dir = used_icons_dir or icons in path.parents or path == icons
        try:
            trace_tree(path, keep, seen)
        except OSError:
            missing.append(entry)

    for entry in missing:
        print(f"MISSING: {entry}", file=sys.stderr)
    if not used_icons_dir:
        sys.exit("No .qrc entry points into the icons directory. Nothing done.")
    if missing and args.delete and not args.ignore_missing:
        sys.exit("Fix the missing entries (or use --ignore-missing). Nothing deleted.")

    doomed, size = [], 0
    for root, dirs, files in os.walk(icons):
        links = [d for d in dirs if os.path.islink(os.path.join(root, d))]
        for name in files + links:
            path = Path(root, name)
            if name.lower().startswith(ALWAYS_KEEP) or file_id(path) in keep:
                continue
            doomed.append(path)
            size += path.lstat().st_size

    for path in doomed:
        print(("delete " if args.delete else "would delete ") + str(path.relative_to(icons)))
        if args.delete:
            path.unlink()

    if args.delete:
        for root, _, _ in os.walk(icons, topdown=False):
            if Path(root) != icons and not os.listdir(root):
                os.rmdir(root)

    print(f"\n{len(doomed)} files, {size / 1024:.1f} KiB "
          + ("removed." if args.delete else "would be removed. Run with --delete to do it."))


if __name__ == "__main__":
    main()

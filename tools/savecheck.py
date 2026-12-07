#!/usr/bin/env python3
"""Saves name cards, state slots and stats by the hash of their names, so one
that goes or is renamed is lost from every save holding it ("save format.md",
"Compatibility"). Lists every such name the last commit has and the working
tree doesn't, and any symbol-table entry that moved.

Exit 1 if there is one. Run by `make test`.
"""
import io
import os
import re
import subprocess
import sys
import tarfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(REPO, "hardware", "tools"))
import cardlib  # noqa: E402

SETS = ["Spells", "Features", "Effects", "Items"]


def committed():
    """path -> text of res/'s text files, as of the last commit"""
    data = subprocess.run(["git", "-C", REPO, "archive", "HEAD", "res"],
                          check=True, capture_output=True).stdout
    with tarfile.open(fileobj=io.BytesIO(data)) as tar:
        return {m.name: tar.extractfile(m).read().decode("utf-8")
                for m in tar if m.isfile() and m.name.endswith(".txt")}


def working():
    files = {}
    for root, _, names in os.walk(os.path.join(REPO, "res")):
        for fn in names:
            if fn.endswith(".txt"):
                path = os.path.join(root, fn)
                files[os.path.relpath(path, REPO)] = open(path, encoding="utf-8").read()
    return files


def saved_names(files):
    names = set()
    for path, text in files.items():
        if path.split(os.sep)[1] not in SETS:
            continue
        for card in cardlib.parse_cards(text, path):
            label = f"{card.kind} {card.title}"
            names.add(f"card {label}")
            for key, _, value in card.fields:
                if key == "state":
                    # list values (`picks: {}`) and strings hold no slot names
                    inner = re.sub(r'"[^"]*"|\{[^{}]*\}', "", value.strip()[1:-1])
                    for slot in re.findall(r"([A-Za-z_]\w*)\s*:", inner):
                        names.add(f"slot {label}: {slot}")
    for line in files["res/Stats.txt"].splitlines():
        m = re.match(r"([A-Za-z][A-Za-z0-9]*) =", line)
        if m:
            names.add(f"stat {m.group(1)}")
    return names


def symbols(files):
    return [l for l in files["res/symbols.txt"].splitlines() if l and not l.startswith("#")]


old, new = committed(), working()
lost = sorted(saved_names(old) - saved_names(new))
for name in lost:
    print(f"  saves lose: {name}")
a, b = symbols(old), symbols(new)
moved = b[:len(a)] != a
if moved:
    print("  res/symbols.txt: an entry moved or went (it's append-only)")
print(f"save names: {len(lost)} lost")
sys.exit(1 if lost or moved else 0)

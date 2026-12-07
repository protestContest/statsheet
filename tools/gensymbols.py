#!/usr/bin/env python3
"""Add new entries to res/symbols.txt ("card format.md", "The symbol table").

The table is append-only: the cards on tags and in saves hold its indices, so
an entry keeps its place forever, even once nothing uses it. It holds:

  - every trap in the model ("card authoring.md" Part II, section H);
  - every stat in res/Stats.txt (the model's section I);
  - every string used by three or more cards (names, string attributes,
    state strings and code strings, counted once per card).
"""
import collections
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(REPO, "hardware", "tools"))
import cardlib  # noqa: E402

MIN_CARDS = 3


def section(text, start, end):
    return text[text.index(start):text.index(end)]


guide = open(os.path.join(REPO, "support", "card authoring.md"),
             encoding="utf-8").read()

traps = []
for t in re.findall(r"\^([A-Z][A-Za-z0-9]*)",
                    section(guide, "## H. Traps", "## I. Stats")):
    if t not in traps:
        traps.append(t)

# every stat res/Stats.txt defines, in its order (the guide's §I names them;
# the file holds all of them, the weapon masteries included)
stats = []
for line in open(os.path.join(REPO, "res", "Stats.txt"), encoding="utf-8"):
    m = re.match(r"([A-Za-z][A-Za-z0-9]*) =", line)
    if m and m.group(1) not in stats:
        stats.append(m.group(1))

attrs, hooks = cardlib.load_keys()
attr_types = {name: kind for name, kind in attrs.values()}
hook_names = set(hooks.values())
uses = collections.defaultdict(set)
for root, _, files in os.walk(os.path.join(REPO, "res")):
    for fn in files:
        if not fn.endswith(".txt") or root == os.path.join(REPO, "res"):
            continue
        path = os.path.join(root, fn)
        for card in cardlib.parse_cards(open(path, encoding="utf-8").read(), path):
            found = {card.title}
            for key, _, value in card.fields:
                kind = attr_types.get(key)
                if kind == "STRING" or (kind == "SHAPE" and
                                        not cardlib._is_integer(value)):
                    found.add(value)
                elif kind in ("CODE", "LIST") or key in hook_names or key == "state":
                    found.update(re.findall(r'"([^"\n]*)"', value))
            for s in found:
                uses[s].add((card.kind, card.title))

strings = sorted(s for s, cards in uses.items() if len(cards) >= MIN_CARDS)

path = os.path.join(REPO, "res", "symbols.txt")
old = open(path, encoding="utf-8").read()
have = set(old.splitlines())
new = [e for e in [f"trap {t}" for t in traps] + [f"stat {s}" for s in stats] +
       [f"string {s}" for s in strings] if e not in have]
with open(path, "a", encoding="utf-8") as f:
    for e in new:
        f.write(e + "\n")
print(f"symbols: {len(new)} added")

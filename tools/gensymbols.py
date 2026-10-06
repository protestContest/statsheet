#!/usr/bin/env python3
"""Generate res/symbols.txt ("card format.md", "The symbol table").

The table is fixed for a card format version; run this only when the version
changes. It holds:

  - every trap in the model ("card authoring.md" Part II, section H);
  - every stat in the model (section I);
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

ABILITIES = ["STR", "DEX", "CON", "INT", "WIS", "CHA"]
SKILLS = ["Acrobatics", "AnimalHandling", "Arcana", "Athletics", "Deception",
          "History", "Insight", "Intimidation", "Investigation", "Medicine",
          "Nature", "Perception", "Performance", "Persuasion", "Religion",
          "SleightOfHand", "Stealth", "Survival"]
stats = []
for row in re.findall(r"^\| [^|]+ \| (.+) \|$",
                      section(guide, "## I. Stats", "## J. "), re.M):
    for t in re.findall(r"`([^`]+)`", row):
        if t == "ModSTR":
            names = ["Mod" + a for a in ABILITIES]
        elif t == "SaveSTR":
            names = ["Save" + a for a in ABILITIES]
        elif t in ("SaveSTRProf", "SaveSTRExp"):
            names = ["Save" + a + t[7:] for a in ABILITIES]
        elif t in ("<Skill>Prof", "<Skill>Exp"):
            names = [s + t[7:] for s in SKILLS]
        elif t in ("L1Slots", "L1SlotsUsed"):
            names = [f"L{n}" + t[2:] for n in range(1, 10)]
        elif re.fullmatch(r"[A-Z][A-Za-z0-9]*", t) and t not in (
                "ModCHA", "SaveCHA", "L9Slots", "L9SlotsUsed"):
            names = [t]
        else:
            continue  # an expression, a pattern or a range end
        stats += [n for n in names if n not in stats]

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
                elif kind == "CODE" or key in hook_names or key == "state":
                    found.update(re.findall(r'"([^"\n]*)"', value))
            for s in found:
                uses[s].add((card.kind, card.title))

strings = sorted(s for s, cards in uses.items() if len(cards) >= MIN_CARDS)

with open(os.path.join(REPO, "res", "symbols.txt"), "w", encoding="utf-8") as f:
    f.write("# The symbol table (support/card format.md, \"The symbol table\").\n"
            "# Fixed for card format version 1; tools/gensymbols.py made it.\n"
            "# An entry's number is its position among the entries, from 0.\n")
    for t in traps:
        f.write(f"trap {t}\n")
    for s in stats:
        f.write(f"stat {s}\n")
    for s in strings:
        f.write(f"string {s}\n")
print(f"symbols: {len(traps)} traps, {len(stats)} stats, {len(strings)} strings")

#!/usr/bin/env python3
"""The card format round trip, for every card file in res/:

  1. packed alone with `rmake -c` (as a tag would be), the payload equals the
     one in the ROM's packed resources (build/Resources);
  2. disassembled back to text (hardware/tools/cardlib.py) and packed again,
     it gives the same bytes.

Exit 1 on any mismatch. Run by `make test`.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(REPO, "hardware", "tools"))
import cardlib  # noqa: E402

SETS = ["Spells", "Features", "Effects", "Items"]


def rom_payloads(path):
    """(kind, primary title) -> payload bytes, from the packed resource archive"""
    data = open(path, "rb").read()
    count = struct.unpack_from("<I", data, 12)[0]
    offsets = {}
    for i in range(count + 1):
        rid, off = struct.unpack_from("<II", data, 16 + 8 * i)
        offsets[rid] = off
    payloads = {}
    for name in SETS:
        off = offsets[cardlib.hash_str(name)] + 4  # past the resource header
        n = struct.unpack_from("<I", data, off)[0]
        off += 4
        for _ in range(n):
            length = struct.unpack_from("<I", data, off)[0]
            payload = data[off + 4:off + 4 + length]
            primary = cardlib.decode_cards(payload, symbols, keys)[0]
            payloads[(primary.kind, primary.title)] = payload
            off += 4 + (length + 3) // 4 * 4
    return payloads


symbols = cardlib.load_symbols()
keys = cardlib.load_keys()
rom = rom_payloads(os.path.join(REPO, "build", "Resources"))
names = cardlib.known_names(cardlib.default_res_dir())

# res/Cards.txt, when it exists, lists the card files the ROM packs
listed = os.path.join(REPO, "res", "Cards.txt")
packedList = None
if os.path.exists(listed):
    with open(listed) as f:
        packedList = {line.split("#")[0].strip() for line in f} - {""}

problems = 0
checked = 0
for name in SETS:
    for root, _, files in os.walk(os.path.join(REPO, "res", name)):
        for fn in sorted(files):
            if not fn.endswith(".txt"):
                continue
            path = os.path.join(root, fn)
            rel = os.path.relpath(path, REPO)
            if packedList is not None and os.path.relpath(path, os.path.join(REPO, "res")) not in packedList:
                continue
            try:
                packed = cardlib.compile_file(path)
                cards = cardlib.decode_cards(packed, symbols, keys)
                if rom.get((cards[0].kind, cards[0].title)) != packed:
                    print(f"  {rel}: packed alone, differs from the ROM's payload")
                    problems += 1
                text = "\n\n".join(cardlib.card_to_text(c, names) for c in cards)
                if cardlib.compile_text(text) != packed:
                    print(f"  {rel}: disassembled and repacked, the bytes differ")
                    problems += 1
            except (cardlib.CardError, KeyError, ValueError) as e:
                print(f"  {rel}: {e}")
                problems += 1
            checked += 1

print(f"card format round trip: {checked} card files, {problems} problems")
sys.exit(1 if problems else 0)

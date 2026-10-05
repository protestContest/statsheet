"""Shared card tooling: text-format parsing, binary compilation, LZSS, and
resource blocks. Used by pack-card (compile) and write-card (write to tag).

Formats: bisquik/support/card authoring.md (text, "Card files"),
bisquik/support/card format.md (binary), bisquik/support/res archive.md
(resource blocks). The compiler is a port of the ROM packer
(tools/rmake/src/pack_cards.c) and must match its output byte-for-byte for
a single-file payload; the ROM font is MacRoman, so all hashing and stored
text transcodes UTF-8 -> MacRoman first, exactly as rmake does.
"""

import os
import re
import time

CARD_FORMAT_VERSION = 0
KINDS = {"S": "spell", "F": "feature", "I": "item", "E": "effect"}

# Key vocabularies (pack_cards.c): lifecycle/viewdef keys emit code attrs
# (vtype 2), hook keys emit hook records (repeatable, scoped), `state` emits
# the slot table, and everything else is a generic attribute — an integer if
# it looks like one, else a string stored as hash + pool text.
CODE_KEYS = {
    "onadd", "onremove", "onequip", "onunequip", "onattune", "onunattune",
    "onunconcentrate", "onuse", "onedit", "viewdef",
    "onlevelup", "onshortrest", "onlongrest", "contains", "featoffers",
    "abilities",
}
HOOK_KEYS = {
    "preroll", "postroll", "listattacks", "castoffers", "spellcast",
    "damage", "predamage", "preadd", "preparedspells", "setup",
    "levelupactions", "editactions", "shortrestactions", "longrestactions",
}
# index is the packed scope byte (inc/feature.h); "assigned" the default
SCOPE_WORDS = ["assigned", "equipped", "attuned", "prepared"]

ATTR_LETTERS = {"V": 1, "S": 2, "C": 4, "R": 8, "E": 16}
FLAG_WORDS = {"wearable": 1, "attunable": 2, "container": 4, "countable": 8}

TYPE_INT, TYPE_STRING, TYPE_CODE = 0, 1, 2

NTAG216_BUDGET = 870
CLASSIC4K_BUDGET = 3440


def macroman(s: str) -> bytes:
    """UTF-8 text -> MacRoman bytes, rmake's MacRomanize (strings.c)."""
    return s.encode("mac_roman", "replace")


def hash_str(s: str) -> int:
    """DJB2 over the MacRoman bytes, identical to the app's HashStr
    (kit: h = h*33 + byte) after rmake's source-wide transcode."""
    h = 5381
    for b in macroman(s):
        h = ((h << 5) + h + b) & 0xFFFFFFFF
    return h


# ---------------------------------------------------------------- LZSS

def lzss_compress(data: bytes) -> bytes:
    """LZSS per the resource spec: flag byte (MSB-first, 1=backref) + 8
    units; backref = (len-3)<<4 | disp_hi, disp_lo; copies from dest-disp-1.
    Window 4096, match len 3..18. Never distance 1 (format v0 rule)."""
    n = len(data)
    index: dict = {}
    units: list = []
    i = 0
    while i < n:
        best_len, best_disp = 0, 0
        if i + 3 <= n:
            for j in reversed(index.get(data[i:i + 3], [])):
                if j < i - 4096:
                    break
                if j == i - 1:
                    continue
                max_len = min(18, n - i)
                length = 3
                while length < max_len and data[j + length] == data[i + length]:
                    length += 1
                if length > best_len:
                    best_len, best_disp = length, i - j - 1
                    if length == 18:
                        break
        if best_len >= 3:
            units.append((best_len, best_disp))
            end = i + best_len
        else:
            units.append(data[i])
            end = i + 1
        while i < end:
            if i + 3 <= n:
                index.setdefault(data[i:i + 3], []).append(i)
            i += 1

    out = bytearray()
    for g in range(0, len(units), 8):
        group = units[g:g + 8]
        flag = 0
        chunk = bytearray()
        for k, unit in enumerate(group):
            if isinstance(unit, tuple):
                flag |= 0x80 >> k
                length, disp = unit
                chunk += bytes([((length - 3) << 4) | (disp >> 8), disp & 0xFF])
            else:
                chunk.append(unit)
        out.append(flag)
        out += chunk
    return bytes(out)


def lzss_decompress(comp: bytes, size: int) -> bytes:
    out = bytearray()
    p = 0
    while len(out) < size:
        flag, p = comp[p], p + 1
        for k in range(8):
            if len(out) >= size:
                break
            if flag & (0x80 >> k):
                length = (comp[p] >> 4) + 3
                src = len(out) - (((comp[p] & 0xF) << 8) | comp[p + 1]) - 1
                p += 2
                for _ in range(length):
                    out.append(out[src])
                    src += 1
            else:
                out.append(comp[p])
                p += 1
    return bytes(out)


def pack_resource(data: bytes, store: bool = False) -> "tuple[bytes, str]":
    """A v0 resource data block: u32 LE header (size<<8 | type<<4) + body,
    LZSS-compressed unless storing wins. Returns (block, scheme name)."""
    if len(data) >= 1 << 24:
        raise ValueError("resource exceeds 24-bit size limit")
    name, ctype, body = "uncompressed", 0, data
    if not store and data:
        packed = lzss_compress(data)
        if lzss_decompress(packed, len(data)) != data:
            raise AssertionError("LZSS round-trip mismatch")
        if len(packed) < len(data):
            name, ctype, body = "LZSS", 1, packed
    header = (len(data) << 8) | (ctype << 4)
    return header.to_bytes(4, "little") + body, name


def unpack_resource(blob: bytes, offset: int = 0) -> "tuple[bytes, int]":
    """Read one resource block; returns (data, bytes consumed)."""
    header = int.from_bytes(blob[offset:offset + 4], "little")
    size = header >> 8
    ctype = (header >> 4) & 0xF
    if size == 0:
        return b"", 4
    if ctype == 0:
        return blob[offset + 4:offset + 4 + size], 4 + size
    if ctype == 1:
        # scan forward: decompress until `size` bytes produced
        out = bytearray()
        p = offset + 4
        while len(out) < size:
            flag, p = blob[p], p + 1
            for k in range(8):
                if len(out) >= size:
                    break
                if flag & (0x80 >> k):
                    length = (blob[p] >> 4) + 3
                    src = len(out) - (((blob[p] & 0xF) << 8) | blob[p + 1]) - 1
                    p += 2
                    for _ in range(length):
                        out.append(out[src])
                        src += 1
                else:
                    out.append(blob[p])
                    p += 1
        return bytes(out), p - offset
    raise ValueError(f"unsupported compression type {ctype}")


# ------------------------------------------------------- text format

class CardError(Exception):
    pass


class Card:
    def __init__(self, kind: str, title: str):
        self.kind = kind            # one of KINDS keys
        self.title = title
        # source form (parse_cards): [key, scope-or-None, value] in order
        self.fields: list = []
        # decoded form (decode_cards)
        self.attrs: list = []       # (name hash, vtype, int or text)
        self.hooks: list = []       # (name hash, scope byte, code text)
        self.slots: list = []       # (name hash, u32 value)
        self.companion = False
        self.description = ""


def _is_integer(s: str) -> bool:
    t = s[1:] if s.startswith("-") else s
    return t.isdigit()


def parse_cards(text: str, where: str = "card file") -> "list[Card]":
    """Parse a card text file into Card objects (card authoring.md)."""
    cards: list = []
    cur = None
    in_desc = False
    desc_lines: list = []
    # [key, scope, value] in source order; hook keys may repeat (each entry
    # its own callback — a versatile weapon's two listattacks), other keys
    # appear once per card, and only hooks take a scope (pack_cards.c)
    pending: list = []

    def finish():
        nonlocal cur
        if cur is None:
            return
        cur.fields = pending
        cur.description = "\n".join(desc_lines).strip("\n")
        cards.append(cur)

    for raw in text.split("\n"):
        line = raw.rstrip("\r")
        if line.startswith("="):
            finish()
            if len(line) < 2 or line[1] not in KINDS:
                raise CardError(f"{where}: bad title line '{line[:20]}' "
                                f"(expected =S/=F/=I/=E)")
            title = line[2:].strip()
            if not title:
                raise CardError(f"{where}: card with empty title")
            cur = Card(line[1], title)
            in_desc = False
            desc_lines = []
            pending = []
        elif cur is None:
            if line.strip():
                raise CardError(f"{where}: content before first card title")
        elif in_desc:
            desc_lines.append(line)
        elif not line.strip():
            in_desc = True
        elif line[0] in " \t":
            if not pending:
                raise CardError(f"{where}: continuation line with no field "
                                f"in '{cur.title}'")
            pending[-1][2] += "\n" + line.strip()
        elif line.startswith("#"):
            continue
        else:
            m = re.match(r"([^:]+):(.*)$", line)
            if not m:
                raise CardError(f"{where}: bad field line in '{cur.title}': "
                                f"'{line[:40]}'")
            key = m.group(1).strip()
            scope = None
            if "," in key:
                key, scope = (part.strip() for part in key.split(",", 1))
                if scope not in SCOPE_WORDS:
                    raise CardError(f"{where}: unknown scope '{scope}' on "
                                    f"'{key}' in '{cur.title}'")
            if key in HOOK_KEYS:
                if scope is None:
                    scope = SCOPE_WORDS[0]
            elif scope is not None:
                raise CardError(f"{where}: scope on non-hook key '{key}' "
                                f"in '{cur.title}'")
            elif any(k == key for k, _, _ in pending):
                raise CardError(f"{where}: duplicate field '{key}' in "
                                f"'{cur.title}'")
            pending.append([key, scope, m.group(2).strip()])

    finish()
    if not cards:
        raise CardError(f"{where}: no card definitions found")
    return cards


# ----------------------------------------------------- binary format

def _parse_attr_letters(value: str, where: str, card: str) -> int:
    bits = 0
    for ch in value:
        if ch not in ATTR_LETTERS:
            raise CardError(f"{where}: unknown attr '{ch}' in '{card}'")
        bits |= ATTR_LETTERS[ch]
    return bits


def _parse_flags(value: str, where: str, card: str) -> int:
    if _is_integer(value):
        return int(value)
    bits = 0
    for word in value.split():
        if word not in FLAG_WORDS:
            raise CardError(f"{where}: unknown flag '{word}' in '{card}'")
        bits |= FLAG_WORDS[word]
    return bits


def _parse_state(value: str, where: str, card: str) -> list:
    """`{ slot: value, … }` -> [(name hash, u32 value)] (pack_cards.c
    ParseState): each value an integer or a quoted string stored as hash."""
    s = value.lstrip(" \t\n")
    if not s.startswith("{"):
        raise CardError(f"{where}: state must be {{ slot: value, ... }} "
                        f"in '{card}'")
    close = s.rfind("}")
    if close < 0:
        raise CardError(f"{where}: unterminated state list in '{card}'")
    pairs = []
    for item in s[1:close].split(","):
        if not item.strip():
            continue  # trailing comma
        if ":" not in item:
            raise CardError(f"{where}: bad state slot in '{card}'")
        name, val = (part.strip() for part in item.split(":", 1))
        if not name:
            raise CardError(f"{where}: bad state slot in '{card}'")
        if _is_integer(val):
            num = int(val)
        elif len(val) >= 2 and val[0] == '"' and val[-1] == '"':
            num = hash_str(val[1:-1])
        else:
            raise CardError(f"{where}: state value for '{name}' must be an "
                            f"integer or quoted string in '{card}'")
        pairs.append((hash_str(name), num & 0xFFFFFFFF))
    if len(pairs) > 255:
        raise CardError(f"{where}: too many state slots in '{card}'")
    return pairs


def _emit_card(out: bytearray, card: Card, companion: bool, where: str):
    """One card record (card format.md): 16-byte header, attr (12B), hook
    (8B), and slot (8B) tables, pool (title first), then the description
    block. A port of pack_cards.c EmitCard."""
    card_at = len(out)

    attr_fields, hook_fields, slots = [], [], []
    for f in card.fields:
        if f[0] == "state":
            slots = _parse_state(f[2], where, card.title)
        elif f[0] in HOOK_KEYS:
            hook_fields.append(f)
        else:
            attr_fields.append(f)
    if len(attr_fields) > 255 or len(hook_fields) > 255:
        raise CardError(f"{where}: too many attributes in '{card.title}'")

    # countable items: the count is the sole state slot (design.md
    # "Inventory"); reject declared state and inject the implicit slot,
    # exactly as pack_cards.c does
    if card.kind == "I":
        fv = next((f[2] for f in attr_fields if f[0] == "flags"), None)
        countable = bool(fv) and bool(
            int(fv) & 8 if _is_integer(fv) else "countable" in fv)
        if countable:
            if slots:
                raise CardError(f"{where}: countable '{card.title}' must "
                                f"declare no state")
            slots = [(hash_str("count"), 0)]

    def w8(v): out.append(v & 0xFF)
    def w16(v): out.extend((v & 0xFFFF).to_bytes(2, "little"))
    def w32(v): out.extend((v & 0xFFFFFFFF).to_bytes(4, "little"))
    def wstr(s): out.extend(macroman(s) + b"\0")
    def p16(at, v): out[at:at + 2] = (v & 0xFFFF).to_bytes(2, "little")

    def pool_offset():
        off = len(out) - card_at
        if off > 0xFFFF:
            raise CardError(f"{where}: card '{card.title}' too large "
                            f"(64KB offsets)")
        return off

    # the 16-byte header; length and descOffset backpatched
    w32(0)
    w32(hash_str(card.title))
    w8(ord(card.kind))
    w8(1 if companion else 0)  # flags: CARD_COMPANION
    w8(len(attr_fields))
    w8(len(hook_fields))
    w8(len(slots))
    w8(0)
    desc_off_at = len(out)
    w16(0)

    # the tables; pool offsets backpatched as the pool is written
    attrs_at = len(out)
    vtypes = []
    for key, _, value in attr_fields:
        num = 0
        if key in CODE_KEYS:
            vtype = TYPE_CODE
        elif key == "flags":
            vtype = TYPE_INT
            num = (_parse_attr_letters(value, where, card.title)
                   if card.kind == "S"
                   else _parse_flags(value, where, card.title))
        elif key == "attrs":
            raise CardError(f"{where}: 'attrs' is now 'flags' in "
                            f"'{card.title}'")
        elif _is_integer(value):
            vtype, num = TYPE_INT, int(value)
        else:
            vtype, num = TYPE_STRING, hash_str(value)
        vtypes.append(vtype)
        w32(hash_str(key))
        w32(num)
        w16(0)  # pool offset, backpatched for vtypes 1/2
        w8(vtype)
        w8(0)
    hooks_at = len(out)
    for key, scope, _ in hook_fields:
        w32(hash_str(key))
        w16(0)  # code offset, backpatched
        w8(SCOPE_WORDS.index(scope))
        w8(0)
    for name, val in slots:
        w32(name)
        w32(val)

    # the pool: the title first (by convention — the loader's CardTitle),
    # then each attr's string/code, then each hook's code
    wstr(card.title)
    for i, (_, _, value) in enumerate(attr_fields):
        if vtypes[i] == TYPE_INT:
            continue
        p16(attrs_at + i * 12 + 8, pool_offset())
        wstr(value)
    for i, (_, _, value) in enumerate(hook_fields):
        p16(hooks_at + i * 8 + 4, pool_offset())
        wstr(value)

    # pad so the description's header is 4-aligned (the card start is)
    while (len(out) - card_at) % 4:
        w8(0)
    if card.description:
        p16(desc_off_at, pool_offset())
        block, _ = pack_resource(macroman(card.description) + b"\0")
        out.extend(block)
    while (len(out) - card_at) % 4:
        w8(0)

    out[card_at:card_at + 4] = (len(out) - card_at).to_bytes(4, "little")


def compile_cards(cards: "list[Card]", where: str = "card file") -> bytes:
    """Emit the card binary (card format.md, version 0)."""
    if not 1 <= len(cards) <= 255:
        raise CardError(f"payload must hold 1-255 cards, got {len(cards)}")
    out = bytearray([CARD_FORMAT_VERSION, len(cards), 0, 0])
    for i, card in enumerate(cards):
        _emit_card(out, card, i > 0, where)
    return bytes(out)


def decode_cards(blob: bytes) -> "list[Card]":
    """Parse a card binary back into Card objects (verification/tooling)."""
    if blob[0] != CARD_FORMAT_VERSION:
        raise CardError(f"unsupported card format version {blob[0]}")

    def u16(at): return int.from_bytes(blob[at:at + 2], "little")
    def u32(at): return int.from_bytes(blob[at:at + 4], "little")

    def cstr(at):
        nul = blob.index(0, at)
        return blob[at:nul].decode("mac_roman")

    cards = []
    pos = 4
    for _ in range(blob[1]):
        length = u32(pos)
        cid = u32(pos + 4)
        kind = chr(blob[pos + 8])
        if kind not in KINDS:
            raise CardError(f"bad card type byte {kind!r}")
        nattrs, nhooks, nslots = blob[pos + 10], blob[pos + 11], blob[pos + 12]
        desc_off = u16(pos + 14)

        p = pos + 16
        attrs, hooks, slots = [], [], []
        for _ in range(nattrs):
            h, vtype = u32(p), blob[p + 10]
            value = u32(p + 4) if vtype == TYPE_INT else cstr(pos + u16(p + 8))
            attrs.append((h, vtype, value))
            p += 12
        for _ in range(nhooks):
            hooks.append((u32(p), blob[p + 6], cstr(pos + u16(p + 4))))
            p += 8
        for _ in range(nslots):
            slots.append((u32(p), u32(p + 4)))
            p += 8

        title = cstr(p)  # the pool opens with the title
        if hash_str(title) != cid:
            raise CardError(f"'{title}': id {cid:#x} != Hash(title)")
        card = Card(kind, title)
        card.attrs, card.hooks, card.slots = attrs, hooks, slots
        card.companion = bool(blob[pos + 9] & 1)
        if desc_off:
            data, _ = unpack_resource(blob, pos + desc_off)
            card.description = data.rstrip(b"\0").decode("mac_roman")
        cards.append(card)
        if length % 4 or length == 0:
            raise CardError(f"'{title}': bad length {length}")
        pos += length
    return cards


# --------------------------------------------------- text rendering

# Generic attribute keys that don't live in the code/hook vocabularies but
# show up across the res/ sources; the res harvest below extends this.
COMMON_KEYS = [
    "category", "flags", "level", "school", "time", "range", "duration",
    "components", "class", "type", "repeatable", "repeatlevels",
    "viewpriority", "count", "E", "C",
]


def default_res_dir() -> str:
    """The repo's res/ tree relative to this file (hardware/tools/)."""
    here = os.path.dirname(os.path.abspath(__file__))
    return os.path.normpath(os.path.join(here, "..", "..", "res"))


def known_names(res_dir: "str | None" = None) -> dict:
    """hash -> name for identifiers a card binary may carry: the code and
    hook key vocabularies, common attribute keys, and — when a card-source
    tree is reachable — every field key and state slot name it uses."""
    names: dict = {}

    def add(n):
        names.setdefault(hash_str(n), n)

    for n in [*CODE_KEYS, *HOOK_KEYS, *COMMON_KEYS, "state"]:
        add(n)
    if res_dir and os.path.isdir(res_dir):
        for root, _, files in os.walk(res_dir):
            for fn in files:
                if not fn.endswith(".txt"):
                    continue
                try:
                    with open(os.path.join(root, fn), encoding="utf-8") as f:
                        text = f.read()
                except OSError:
                    continue
                for m in re.finditer(r"(?m)^([A-Za-z]\w*)\s*(?:,[^:\n]*)?:",
                                     text):
                    add(m.group(1))
                for m in re.finditer(r"state:\s*{([^}]*)}", text):
                    for mm in re.finditer(r"([A-Za-z_]\w*)\s*:", m.group(1)):
                        add(mm.group(1))
    return names


def _signed(v: int) -> int:
    return v - (1 << 32) if v > 0x7FFFFFFF else v


def card_to_text(card: Card, names: "dict | None" = None) -> str:
    """Render a decoded Card back to the authoring text format. Attribute,
    hook, and slot names travel as hashes; `names` maps them back where
    known, unknowns print as #xxxxxxxx. Multi-line values re-indent as
    continuation lines, so known-name output re-parses."""
    names = names or {}

    def nm(h):
        return names.get(h, f"#{h:08x}")

    def cont(s):
        return str(s).replace("\n", "\n  ")

    lines = [f"={card.kind} {card.title}"]
    countable = False
    for h, vtype, value in card.attrs:
        if h == hash_str("flags") and vtype == TYPE_INT and card.kind == "I":
            countable = bool(value & 8)
        val = _signed(value) if vtype == TYPE_INT else cont(value)
        lines.append(f"{nm(h)}: {val}")
    # a countable item's count slot is packer-injected; rendering it would
    # make the text un-compilable (countable defs declare no state)
    if countable and card.slots == [(hash_str("count"), 0)]:
        pass
    elif card.slots:
        inner = ", ".join(f"{nm(h)}: {_signed(v)}" for h, v in card.slots)
        lines.append(f"state: {{ {inner} }}")
    for h, scope, code in card.hooks:
        word = SCOPE_WORDS[scope] if scope < len(SCOPE_WORDS) else f"?{scope}"
        head = nm(h) if word == SCOPE_WORDS[0] else f"{nm(h)}, {word}"
        lines.append(f"{head}: {cont(code)}")
    if card.description:
        lines += ["", card.description]
    return "\n".join(lines)


def compile_file(path: str) -> bytes:
    with open(path, "r", encoding="utf-8") as f:
        return compile_cards(parse_cards(f.read(), where=path), where=path)


def size_report(cards: "list[Card]", binary: bytes) -> str:
    """Human-readable sizing: per-card and payload-level, vs tag budgets.
    Takes parse_cards output (source-form Cards). Each card's record is
    split exactly: the description block vs everything else (header,
    attr/hook/slot tables, and the title/string/code pool)."""
    lines = []
    total_desc = 0
    for card in cards:
        rec = bytearray()
        _emit_card(rec, card, False, "size report")
        if card.description:
            raw = macroman(card.description) + b"\0"
            block, scheme = pack_resource(raw)
            desc_note = f"desc {len(raw)}B -> {len(block)}B {scheme}"
        else:
            block, desc_note = b"", "no desc"
        total_desc += len(block)
        pct = 100 * len(block) // len(rec)
        lines.append(f"  ={card.kind} {card.title}: {len(rec)}B: "
                     f"{desc_note} ({pct}%), code+meta {len(rec) - len(block)}B")
    outer, scheme = pack_resource(binary)
    lines.append(f"  payload: {len(binary)}B (desc {total_desc}B, code+meta "
                 f"{len(binary) - total_desc}B) -> {len(outer)}B on tag "
                 f"(outer {scheme})")
    for tag, budget in (("NTAG216", NTAG216_BUDGET),
                        ("Classic 4K", CLASSIC4K_BUDGET)):
        fits = "fits" if len(outer) <= budget else "DOES NOT FIT"
        lines.append(f"  {tag:11s} {budget:5d}B  {fits} "
                     f"({100 * len(outer) // budget}% full)")
    return "\n".join(lines)


# ------------------------------------------------------- serial port discovery

# USB vendor IDs worth considering for the reader's serial port: the Pico's
# native CDC, plus the common USB-serial bridges a §4.5 link adapter might use.
# These bridge VIDs are NOT unique to our device (any FTDI cable matches), so
# multiple candidates are disambiguated by the `V` identity handshake below.
SERIAL_VIDS = {
    0x2E8A: "Raspberry Pi Pico (USB CDC)",
    0x0403: "FTDI",
    0x10C4: "Silicon Labs CP210x",
    0x1A86: "WCH CH340",
    0x067B: "Prolific PL2303",
}

IDENTITY_PREFIX = "OK gba-card-reader"  # reply to `V` (DESIGN.md §8.2)


def probe_identity(port: str, timeout: float = 1.5) -> bool:
    """True iff the device on `port` answers `V` with the reader's identity."""
    import serial
    try:
        with serial.Serial(port, 115200, timeout=timeout) as s:
            s.reset_input_buffer()
            s.write(b"V\n")
            deadline = time.monotonic() + timeout
            while time.monotonic() < deadline:
                line = s.readline().decode("ascii", errors="replace").strip()
                if not line or line.startswith("#"):
                    continue
                if line.startswith(("OK", "ERR")):
                    return line.startswith(IDENTITY_PREFIX)
    except Exception:
        return False
    return False


def find_port(explicit: "str | None" = None) -> str:
    """Locate the reader's serial port — the Pico's USB CDC or a §4.5 link
    adapter. Returns `explicit` unchanged if given. With one VID candidate,
    returns it directly (the caller's own `V` check catches a wrong guess);
    with several, probes each with `V` and returns the one that identifies
    itself. Raises SystemExit with guidance when the choice is ambiguous."""
    import serial  # noqa: F401  (fail here, with context, if missing)
    from serial.tools import list_ports
    if explicit:
        return explicit
    cands = [p.device for p in list_ports.comports() if p.vid in SERIAL_VIDS]
    if not cands:
        raise SystemExit("error: no reader serial port found (try --port)")
    if len(cands) == 1:
        return cands[0]
    # Ambiguous — e.g. the link adapter plus other USB-serial gear. Only these
    # VID-matched ports are probed, so unrelated devices are left alone.
    matched = [p for p in cands if probe_identity(p)]
    if len(matched) == 1:
        return matched[0]
    if not matched:
        raise SystemExit(
            f"error: {len(cands)} serial ports {cands}, none identified as the "
            f"reader via `V` (use --port, or check SD is grounded for the "
            f"link adapter)")
    raise SystemExit(f"error: multiple readers found: {matched} (use --port)")

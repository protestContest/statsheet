"""Shared card tooling: text-format parsing, compiling (through the ROM
packer), decoding and disassembly, LZSS, and resource blocks. Used by
pack-card, write-card and read-card.

Formats: bisquik/support/card authoring.md (text), bisquik/support/card
format.md (binary), bisquik/support/res archive.md (resource blocks). Cards
compile with the ROM packer itself (`rmake -c`), against the ROM's symbol
table (res/symbols.txt), so a tag holds exactly the bytes the ROM would. The
key and hook numbers come from inc/cardkeys.h.
"""

import os
import re
import subprocess
import tempfile
import time

CARD_FORMAT_VERSION = 1
KINDS = {"S": "spell", "F": "feature", "I": "item", "E": "effect"}

REPO = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
RMAKE = os.path.join(REPO, "tools", "rmake", "rmake")
SYMBOLS = os.path.join(REPO, "res", "symbols.txt")
CARDKEYS = os.path.join(REPO, "inc", "cardkeys.h")

# index is the packed scope byte (inc/card.h SCOPE_*); the default is
# "prepared" for a spell's hooks, "assigned" for everything else's
SCOPE_WORDS = ["assigned", "equipped", "attuned", "prepared"]


def default_scope(kind: str) -> str:
    return "prepared" if kind == "S" else "assigned"

ATTR_LETTERS = {"V": 1, "S": 2, "C": 4, "R": 8, "E": 16, "M": 32}
FLAG_WORDS = {"wearable": 1, "attunable": 2, "container": 4, "holdable": 16}
POLICY_WORDS = ["unique", "many"]
POOL_RESETS = ["turn", "short", "long", "never"]

# value types (inc/cardkeys.h VALUE_*)
TYPE_INT, TYPE_STRING, TYPE_CODE, TYPE_LIST, TYPE_POOL, TYPE_TEXT = range(6)
SYMBOL_TRAP, SYMBOL_STAT, SYMBOL_STRING = 1, 2, 3
REF_ALPHABET = ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
                "0123456789+/")

NTAG216_BUDGET = 870
CLASSIC4K_BUDGET = 3440


def load_keys(path: str = CARDKEYS) -> "tuple[dict, dict]":
    """(attrs, hooks) from inc/cardkeys.h: number -> (name, type) and
    number -> name."""
    text = open(path, encoding="utf-8").read()
    attrs = {int(n): (name, kind) for n, name, kind in
             re.findall(r'ATTR\((\d+), "([^"]+)", (\w+)\)', text)}
    hooks = {int(n): name for n, name in
             re.findall(r'HOOK\((\d+), "([^"]+)"\)', text)}
    return attrs, hooks


def load_symbols(path: str = SYMBOLS) -> list:
    """The symbol table, in number order: (kind, text) pairs."""
    kinds = {"trap": SYMBOL_TRAP, "stat": SYMBOL_STAT, "string": SYMBOL_STRING}
    entries = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n").rstrip("\r")
            if not line or line.startswith("#"):
                continue
            word, _, text = line.partition(" ")
            entries.append((kinds[word], text))
    return entries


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
            if key in set(load_keys()[1].values()):
                if scope is None:
                    scope = default_scope(cur.kind)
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

def compile_file(path: str) -> bytes:
    """Pack a card text file with the ROM packer (rmake -c)."""
    if not os.path.exists(RMAKE):
        raise CardError(f"{RMAKE} not built: run `make -C tools/rmake rmake`")
    run = subprocess.run([RMAKE, "-c", path, SYMBOLS], capture_output=True)
    if run.returncode != 0:
        raise CardError(run.stderr.decode("utf-8", "replace").strip())
    return run.stdout


def compile_text(text: str) -> bytes:
    with tempfile.NamedTemporaryFile("w", suffix=".txt", encoding="utf-8",
                                     delete=False) as f:
        f.write(text)
        path = f.name
    try:
        return compile_file(path)
    finally:
        os.unlink(path)


def compile_cards(cards: "list[Card]", where: str = "card file") -> bytes:
    """Compile parsed cards (kept for callers that parse first)."""
    return compile_text("\n\n".join(card_source(c) for c in cards))


def card_source(card: "Card") -> str:
    """A parsed (source-form) card back to text."""
    lines = [f"={card.kind} {card.title}"]
    for key, scope, value in card.fields:
        head = key if scope in (None, default_scope(card.kind)) else f"{key}, {scope}"
        lines.append(f"{head}: " + value.replace("\n", "\n  "))
    if card.description:
        lines += ["", card.description]
    return "\n".join(lines)


def disassemble(code: str, symbols: list) -> str:
    """Packed statlang back to source: references become the trap, stat or
    string they name; tokens are spaced so the text reads (and repacks to
    the same bytes)."""
    out, i = [], 0
    while i < len(code):
        c = code[i]
        if c == "'":
            n = REF_ALPHABET.index(code[i + 1]) * 64 + REF_ALPHABET.index(code[i + 2])
            kind, text = symbols[n]
            out.append("^" + text if kind == SYMBOL_TRAP
                       else text if kind == SYMBOL_STAT else f'"{text}"')
            i += 3
        elif c == '"':
            end = code.index('"', i + 1)
            out.append(code[i:end + 1])
            i = end + 1
        elif c.isalnum() or c == "^":
            j = i + 1
            while j < len(code) and code[j].isalnum():
                j += 1
            out.append(code[i:j])
            i = j
        elif c.isspace():
            i += 1
        else:
            out.append(c)
            i += 1
    return " ".join(out)


def decode_cards(blob: bytes, symbols: "list | None" = None,
                 keys: "tuple | None" = None) -> "list[Card]":
    """Parse a card binary (version 1) back into Card objects."""
    if blob[0] != CARD_FORMAT_VERSION:
        raise CardError(f"unsupported card format version {blob[0]}")
    symbols = symbols if symbols is not None else load_symbols()
    attr_keys, hook_keys = keys or load_keys()
    string_of = {hash_str(text): text for kind, text in symbols
                 if kind == SYMBOL_STRING}

    def u16(at): return int.from_bytes(blob[at:at + 2], "little")
    def u32(at): return int.from_bytes(blob[at:at + 4], "little")

    def cstr(at):
        nul = blob.index(0, at)
        return blob[at:nul].decode("mac_roman")

    cards = []
    pos = 4

    def read_list(off, n):
        """a list's elements, then the texts of the strings the table lacks"""
        elems = [u32(pos + off + 4 * i) for i in range(n)]
        texts, nxt = {}, pos + off + 4 * n
        for e in elems:
            if e in string_of:
                continue
            nul = blob.find(0, nxt)
            text = blob[nxt:nul].decode("mac_roman") if nul >= 0 else ""
            if nul >= 0 and hash_str(text) == e:
                texts[e] = text
                nxt = nul + 1
        return [string_of.get(e) or texts.get(e) or _signed(e) for e in elems]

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
            key, vtype, off, value = blob[p], blob[p + 1], u16(p + 2), u32(p + 4)
            name, ktype = attr_keys[key]
            if vtype == TYPE_INT:
                v = value
            elif vtype == TYPE_STRING:
                v = cstr(pos + off) if off else string_of[value]
            elif vtype == TYPE_CODE:
                v = disassemble(cstr(pos + off), symbols)
            elif vtype == TYPE_LIST:
                v = read_list(off, value)
            else:
                v = cstr(pos + off)
            attrs.append((name, vtype, v))
            p += 8
        for _ in range(nhooks):
            at = pos + u16(p + 2)
            name = hook_keys[blob[p]]
            if name == "msg":  # name/code pairs, an empty name ending them
                while blob[at]:
                    msg = cstr(at)
                    at += len(msg.encode("mac_roman")) + 1
                    code = cstr(at)
                    at += len(code.encode("mac_roman")) + 1
                    hooks.append(("msg." + msg, blob[p + 1], disassemble(code, symbols)))
                p += 4
                continue
            code = disassemble(cstr(at), symbols)
            hooks.append((name, blob[p + 1], code))
            p += 4
        for _ in range(nslots):
            name, value, off, vtype = u32(p), u32(p + 4), u16(p + 8), blob[p + 10]
            if vtype == TYPE_STRING:
                value = cstr(pos + off) if off else string_of[value]
            elif vtype == TYPE_LIST:
                value = read_list(off, value) if value else []
            elif vtype == TYPE_POOL:
                value = (disassemble(cstr(pos + off), symbols), POOL_RESETS[blob[p + 11]],
                         disassemble(cstr(pos + value), symbols) if value else None)
            slots.append((name, vtype, value))
            p += 12

        title = cstr(p)  # the pool opens with the title
        if hash_str(title) != cid:
            raise CardError(f"'{title}': id {cid:#x} != Hash(title)")
        card = Card(kind, title)
        card.attrs, card.hooks, card.slots = attrs, hooks, slots
        card.companion = bool(blob[pos + 9] & 1)
        card.length = length
        card.desc_size = 0
        if desc_off:
            data, used = unpack_resource(blob, pos + desc_off)
            card.description = data.rstrip(b"\0").decode("mac_roman")
            card.desc_size = used
        cards.append(card)
        if length % 4 or length == 0:
            raise CardError(f"'{title}': bad length {length}")
        pos += length
    return cards


# --------------------------------------------------- text rendering

def default_res_dir() -> str:
    """The repo's res/ tree."""
    return os.path.join(REPO, "res")


def known_names(res_dir: "str | None" = None) -> dict:
    """hash -> name for state slot names (the one name a card binary carries
    as a bare hash), harvested from the card sources when reachable."""
    names: dict = {}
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
                # the state line runs to its closing brace; list slots
                # (`picks: {}`) nest one level
                for m in re.finditer(r"state:\s*{((?:[^{}]|{[^{}]*})*)}", text):
                    for mm in re.finditer(r"([A-Za-z_]\w*)\s*:", m.group(1)):
                        names.setdefault(hash_str(mm.group(1)), mm.group(1))
    return names


def _signed(v: int) -> int:
    return v - (1 << 32) if v > 0x7FFFFFFF else v


def _flags_text(kind: str, value: int) -> str:
    table = ATTR_LETTERS if kind == "S" else FLAG_WORDS
    # M is never written: the packer sets it from `material`
    parts = [name for name, bit in table.items() if value & bit and name != "M"]
    return ("" if kind == "S" else " ").join(parts)


def _list_text(elems) -> str:
    return "{" + " ".join(f'"{e}"' if isinstance(e, str) else str(e) for e in elems) + "}"


def card_to_text(card: Card, names: "dict | None" = None) -> str:
    """Render a decoded Card back to the authoring text format, which packs
    back to the same bytes. Slot names travel as hashes; `names` maps them
    back where known, unknowns print as #xxxxxxxx."""
    names = names or {}

    def cont(s):
        return str(s).replace("\n", "\n  ")

    lines = [f"={card.kind} {card.title}"]
    for name, vtype, value in card.attrs:
        if name == "flags":
            lines.append(f"flags: {_flags_text(card.kind, value)}")
            continue
        if name == "policy":
            lines.append(f"policy: {POLICY_WORDS[value]}")
            continue
        if vtype == TYPE_LIST:
            lines.append(f"{name}: {_list_text(value)}")
            continue
        val = _signed(value) if vtype == TYPE_INT else cont(value)
        lines.append(f"{name}: {val}")
    if card.slots:
        def slot(h, vtype, v):
            if vtype == TYPE_STRING:
                shown = f'"{v}"'
            elif vtype == TYPE_LIST:
                shown = _list_text(v)
            elif vtype == TYPE_POOL:
                shown = f"pool [{v[0]}] {v[1]}" + (f" [{v[2]}]" if v[2] else "")
            else:
                shown = _signed(v)
            return f"{names.get(h, f'#{h:08x}')}: {shown}"
        lines.append("state: { " + ", ".join(slot(*s) for s in card.slots) + " }")
    for name, scope, code in card.hooks:
        word = SCOPE_WORDS[scope] if scope < len(SCOPE_WORDS) else f"?{scope}"
        plain = word == default_scope(card.kind) or name.startswith("msg.")  # messages take none
        head = name if plain else f"{name}, {word}"
        lines.append(f"{head}: {cont(code)}")
    if card.description:
        lines += ["", card.description]
    return "\n".join(lines)


def size_report(cards: "list[Card]", binary: bytes) -> str:
    """Human-readable sizing: per-card and payload-level, vs tag budgets.
    Each card's record splits into its description block and everything
    else (header, tables, title, strings, code)."""
    lines = []
    total_desc = 0
    for card in decode_cards(binary):
        total_desc += card.desc_size
        pct = 100 * card.desc_size // card.length
        lines.append(f"  ={card.kind} {card.title}: {card.length}B: "
                     f"desc {card.desc_size}B ({pct}%), "
                     f"code+meta {card.length - card.desc_size}B")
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

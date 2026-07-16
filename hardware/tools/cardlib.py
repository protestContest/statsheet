"""Shared card tooling: text-format parsing, binary compilation, LZSS, and
resource blocks. Used by pack-card (compile) and write-card (write to tag).

Formats: bisquik/support/card authoring.md (text, "Card files"),
bisquik/support/card format.md (binary), bisquik/support/res archive.md
(resource blocks). Hashing matches the app's DJB2 HashStr bit-for-bit.
"""

import re
import time

CARD_FORMAT_VERSION = 0
KINDS = {"S": "spell", "F": "feature", "I": "item", "E": "effect"}

# Attribute typing (card format.md). Keys are canonical lowercase; every
# key not listed here is statlang code (lifecycle edges, hook names,
# viewdef, state).
INT_KEYS = {"level", "flags", "attrs"}
STRING_KEYS = {"school", "time", "range", "duration", "subclass"}
ATTR_LETTERS = {"V": 1, "S": 2, "C": 4, "R": 8, "E": 16}
FLAG_WORDS = {"wearable": 1, "attunable": 2}

TYPE_INT, TYPE_STRING, TYPE_CODE = 0, 1, 2

NTAG216_BUDGET = 870
CLASSIC4K_BUDGET = 3440


def hash_str(s: str) -> int:
    """DJB2, identical to the app's HashStr (kit: h = h*33 + byte)."""
    h = 5381
    for b in s.encode("utf-8"):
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
        self.attrs: list = []       # [(key, type, value)] in source order
        self.description = ""


def _parse_int_value(key: str, value: str, where: str) -> int:
    value = value.strip()
    if key == "attrs":
        bits = 0
        for ch in value:
            if ch not in ATTR_LETTERS:
                raise CardError(f"{where}: unknown attr letter '{ch}'")
            bits |= ATTR_LETTERS[ch]
        return bits
    if key == "flags":
        if value.isdigit():
            return int(value)
        bits = 0
        for word in value.split():
            if word not in FLAG_WORDS:
                raise CardError(f"{where}: unknown flag '{word}'")
            bits |= FLAG_WORDS[word]
        return bits
    try:
        return int(value)
    except ValueError:
        raise CardError(f"{where}: '{key}' expects an integer, got '{value}'")


def parse_cards(text: str, where: str = "card file") -> "list[Card]":
    """Parse a card text file into Card objects (card authoring.md)."""
    cards: list = []
    cur = None
    in_desc = False
    desc_lines: list = []
    last_key = None
    pending: dict = {}

    def finish():
        nonlocal cur
        if cur is None:
            return
        for key, value in pending.items():
            if key in INT_KEYS:
                cur.attrs.append((key, TYPE_INT, _parse_int_value(key, value, where)))
            elif key in STRING_KEYS:
                cur.attrs.append((key, TYPE_STRING, value))
            else:
                cur.attrs.append((key, TYPE_CODE, value))
        cur.description = "\n".join(desc_lines).strip()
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
            last_key = None
            pending = {}
        elif cur is None:
            if line.strip():
                raise CardError(f"{where}: content before first card title")
        elif in_desc:
            desc_lines.append(line)
        elif not line.strip():
            in_desc = True
        elif line[0] in " \t":
            if last_key is None:
                raise CardError(f"{where}: continuation line with no field "
                                f"in '{cur.title}'")
            pending[last_key] += "\n" + line.strip()
        elif line.startswith("#"):
            continue
        else:
            m = re.match(r"([^:]+):(.*)$", line)
            if not m:
                raise CardError(f"{where}: bad field line in '{cur.title}': "
                                f"'{line[:40]}'")
            key = m.group(1).strip()
            if key in pending:
                raise CardError(f"{where}: duplicate field '{key}' in "
                                f"'{cur.title}'")
            pending[key] = m.group(2).strip()
            last_key = key

    finish()
    if not cards:
        raise CardError(f"{where}: no card definitions found")
    return cards


# ----------------------------------------------------- binary format

def compile_cards(cards: "list[Card]") -> bytes:
    """Emit the card binary (card format.md, version 0)."""
    if not 1 <= len(cards) <= 255:
        raise CardError(f"payload must hold 1-255 cards, got {len(cards)}")
    out = bytearray([CARD_FORMAT_VERSION, len(cards)])
    for card in cards:
        body = bytearray()
        body.append(ord(card.kind))
        body += card.title.encode("utf-8") + b"\0"
        if len(card.attrs) > 255:
            raise CardError(f"'{card.title}': too many attributes")
        body.append(len(card.attrs))
        seen = set()
        for key, vtype, value in card.attrs:
            h = hash_str(key)
            if h in seen:
                raise CardError(f"'{card.title}': duplicate attribute '{key}'")
            seen.add(h)
            body.append(vtype)
            body += h.to_bytes(4, "little")
            if vtype == TYPE_INT:
                body += (value & 0xFFFFFFFF).to_bytes(4, "little")
            else:
                body += value.encode("utf-8") + b"\0"
        # pad so the description's u32 header is 4-aligned (payload-relative):
        # this card's contents start at len(out) + 3 (after the length field)
        pos = len(out) + 3 + len(body)
        pad = (-pos) % 4
        body += b"\0" * pad
        desc_block, _ = pack_resource(card.description.encode("utf-8"))
        body += desc_block
        total = 3 + len(body)
        if total >= 1 << 24:
            raise CardError(f"'{card.title}': card record exceeds 24-bit length")
        out += total.to_bytes(3, "little")
        out += body
    return bytes(out)


def decode_cards(blob: bytes) -> "list[Card]":
    """Parse a card binary back into Card objects (verification/tooling)."""
    if blob[0] != CARD_FORMAT_VERSION:
        raise CardError(f"unsupported card format version {blob[0]}")
    count = blob[1]
    cards = []
    pos = 2
    for _ in range(count):
        length = int.from_bytes(blob[pos:pos + 3], "little")
        start, p = pos, pos + 3
        kind = chr(blob[p]); p += 1
        if kind not in KINDS:
            raise CardError(f"bad card type byte {kind!r}")
        nul = blob.index(0, p)
        title = blob[p:nul].decode("utf-8"); p = nul + 1
        card = Card(kind, title)
        nattrs = blob[p]; p += 1
        for _ in range(nattrs):
            vtype = blob[p]; p += 1
            h = int.from_bytes(blob[p:p + 4], "little"); p += 4
            if vtype == TYPE_INT:
                value = int.from_bytes(blob[p:p + 4], "little"); p += 4
            else:
                nul = blob.index(0, p)
                value = blob[p:nul].decode("utf-8"); p = nul + 1
            card.attrs.append((h, vtype, value))  # hash, not key: one-way
        p += (-p) % 4
        assert p % 4 == 0
        desc, consumed = unpack_resource(blob, p)
        card.description = desc.decode("utf-8")
        p += consumed
        if p - start != length:
            raise CardError(f"'{title}': length field {length} != actual "
                            f"{p - start}")
        cards.append(card)
        pos += length
    return cards


def compile_file(path: str) -> bytes:
    with open(path, "r", encoding="utf-8") as f:
        return compile_cards(parse_cards(f.read(), where=path))


def size_report(cards: "list[Card]", binary: bytes) -> str:
    """Human-readable sizing: per-card and payload-level, vs tag budgets."""
    lines = []
    for card in cards:
        desc = card.description.encode("utf-8")
        packed, scheme = pack_resource(desc)
        code = sum(len(str(v)) for k, t, v in card.attrs if t != TYPE_INT)
        lines.append(f"  ={card.kind} {card.title}: desc {len(desc)}B -> "
                     f"{len(packed)}B ({scheme}), attrs/code ~{code}B")
    outer, scheme = pack_resource(binary)
    lines.append(f"  payload: {len(binary)}B -> {len(outer)}B on tag "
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

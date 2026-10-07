#!/usr/bin/env python3
"""Append a sideload block to a copy of the ROM (support/card format.md,
"Sideloading"): what Statpack's Test in mGBA writes, for our own checks.

  tools/sideload.py ROM OUT PAYLOAD...

Each PAYLOAD is an rmake -c card payload (a scan's cards, unwrapped); the
block wraps each as a scan delivers it."""
import struct, sys

rom, out, payloads = sys.argv[1], sys.argv[2], sys.argv[3:]
data = bytearray(open(rom, 'rb').read())
size = 1 << 20
while size < len(data):
    size <<= 1
data += b'\xff' * (size - len(data))  # romfix pads already; just in case
block = bytearray(b'SPSIDELD' + struct.pack('<II', 1, len(payloads)))
for p in payloads:
    raw = open(p, 'rb').read()
    wrapped = struct.pack('<I', len(raw) << 8) + raw  # uncompressed
    block += struct.pack('<I', len(wrapped)) + wrapped
    block += b'\0' * (-len(wrapped) % 4)
open(out, 'wb').write(data + block)

#!/usr/bin/env python3
"""Tiles a session's screenshots, in the order they were taken, into one
contact sheet (sheet.png) in the session's directory: three across."""
import os, struct, sys, zlib

def read_png(path):
    data = open(path, 'rb').read()
    i, idat = 8, b''
    while i < len(data):
        n = struct.unpack('>I', data[i:i+4])[0]
        kind, body = data[i+4:i+8], data[i+8:i+8+n]
        if kind == b'IHDR':
            w, h, _, color = struct.unpack('>IIBB', body[:10])
        elif kind == b'IDAT':
            idat += body
        i += 12 + n
    raw, bpp = zlib.decompress(idat), {2: 3, 6: 4}[color]
    stride, rows, prev, p = w * bpp, [], bytearray(w * bpp), 0
    for _ in range(h):
        f = raw[p]; p += 1
        line = bytearray(raw[p:p+stride]); p += stride
        for x in range(stride):
            a = line[x-bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x-bpp] if x >= bpp else 0
            if f == 1: line[x] = (line[x] + a) & 255
            elif f == 2: line[x] = (line[x] + b) & 255
            elif f == 3: line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2*c)
                pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                line[x] = (line[x] + pr) & 255
        rows.append(b''.join(bytes(line[x*bpp:x*bpp+3]) for x in range(w)))
        prev = line
    return w, h, rows

def main(directory):
    log = os.path.join(directory, 'log.txt')
    names = [l.split('shot ', 1)[1].strip() for l in open(log) if 'Scripting: shot ' in l]
    shots = [read_png(os.path.join(directory, n + '.png')) for n in names]
    if not shots:
        return
    w, h = shots[0][0], shots[0][1]
    cols = min(3, len(shots))
    rows_n = (len(shots) + cols - 1) // cols
    W, H = w * cols, h * rows_n
    canvas = [bytearray(b'\xff' * (W * 3)) for _ in range(H)]
    for k, (_, ih, rows) in enumerate(shots):
        ox, oy = (k % cols) * w * 3, (k // cols) * h
        for y in range(ih):
            canvas[oy + y][ox:ox + len(rows[y])] = rows[y]
    raw = b''.join(b'\x00' + bytes(r) for r in canvas)
    chunk = lambda t, d: (struct.pack('>I', len(d)) + t + d
                          + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff))
    png = (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 2, 0, 0, 0))
           + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))
    open(os.path.join(directory, 'sheet.png'), 'wb').write(png)

main(sys.argv[1])

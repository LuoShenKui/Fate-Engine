#!/usr/bin/env python3
"""Generate an original diagnostic threshold/protection PNG, not an authored character mask."""
import struct
from pathlib import Path
import zlib

def chunk(kind, data):
    return struct.pack(">I",len(data)) + kind + data + struct.pack(">I",zlib.crc32(kind+data))

w, h = 64, 64
rows = bytearray()
for y in range(h):
    rows.append(0)
    for x in range(w):
        # An asymmetric UV field makes mirrored lighting testable.
        threshold = round(255*(0.21 + 0.67*x/(w-1)))
        protection = 64 if y < 12 else 0
        rows.extend((threshold,protection,0,255))

image = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,8,6,0,0,0)) +
         chunk(b"IDAT",zlib.compress(rows,9)) + chunk(b"IEND",b""))
Path(__file__).resolve().parent.parent.joinpath("fixtures/shino_face_field_diagnostic.png").write_bytes(image)

#!/usr/bin/env python3
"""Two deterministic linear RGBA PNG fixtures with equal R/G/A and different B."""
import struct,sys,zlib
from pathlib import Path

def chunk(kind,data):
    return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data)&0xffffffff)

def make(p,paint):
    w=h=64;rows=[]
    for y in range(h):
        pixels=bytearray()
        for x in range(w):
            # Matching smooth threshold and detail channels; independent
            # visible upper-face stripe in the blue channel only.
            r=round(40+190*x/(w-1));g=0
            b=255 if paint and 8<=x<56 and 8<=y<32 else 0
            pixels.extend((r,g,b,255))
        rows.append(b"\0"+pixels)
    p.write_bytes(b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,8,6,0,0,0))+
                  chunk(b"IDAT",zlib.compress(b"".join(rows)))+chunk(b"IEND",b""))

if __name__=="__main__":
    out=Path(sys.argv[1]);make(out/"painted-face-zero.png",False);make(out/"painted-face-mask.png",True)

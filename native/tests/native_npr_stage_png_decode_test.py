#!/usr/bin/env python3
"""Pure CPU independent PNG filters/alpha/malformed format regression."""
import struct
import zlib
from native_npr_stage_review_test import decode_png_rgba8, png_difference

WIDTH,HEIGHT=3,5
STRIDE=WIDTH*4
rows=[bytes((17*y+29*k+2)%256 for k in range(STRIDE)) for y in range(HEIGHT)]
prev=bytes(STRIDE)
encoded=bytearray()
for mode,row in enumerate(rows):
    encoded.append(mode)
    for k,x in enumerate(row):
        a=row[k-4] if k>=4 else 0;b=prev[k];c=prev[k-4] if k>=4 else 0
        if mode==0:v=0
        elif mode==1:v=a
        elif mode==2:v=b
        elif mode==3:v=(a+b)//2
        else:
            p=a+b-c
            v=min((a,b,c),key=lambda q:abs(p-q))
        encoded.append((x-v)&255)
    prev=row


def chunk(kind,data):
    return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data)&0xffffffff)


raw=bytes.fromhex("89504e470d0a1a0a")+chunk(b"IHDR",struct.pack(">IIBBBBB",WIDTH,HEIGHT,8,6,0,0,0))
raw+=chunk(b"sRGB",b"\x00")+chunk(b"IDAT",zlib.compress(encoded))+chunk(b"IEND",b"")
decoded=decode_png_rgba8(raw,(WIDTH,HEIGHT))
assert decoded==b"".join(rows)
changed=bytearray(decoded)
changed[3]=255-changed[3]  # alpha only
changed[4]=255-changed[4]
changed[(WIDTH*4*4)+2*4+1]=255-changed[(WIDTH*4*4)+2*4+1]
assert png_difference(decoded,bytes(changed),(WIDTH,HEIGHT))==(2,1,[1,0,2,4])
assert png_difference(decoded,decoded,(WIDTH,HEIGHT))==(0,0,None)
for broken in (raw[:34],raw[:-1],raw[:29]+bytes([raw[29]^1])+raw[30:]):
    try:decode_png_rgba8(broken,(WIDTH,HEIGHT))
    except (AssertionError,zlib.error):pass
    else:raise AssertionError("Malformed PNG accepted")
print("Independent RGBA8 PNG: all five filters, CRC/format negatives, RGB/alpha and inclusive bounds passed.")

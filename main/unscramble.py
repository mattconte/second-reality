#!/usr/bin/env python3
# Unscramble the S3M modules from the Second Reality source release
# (github.com/mtuomi/SecondReality, MAIN/MUSIC0.S3M and MUSIC1.S3M):
#   python3 unscramble.py MUSIC0.S3M demo_music0.s3m
#
# The demo's modules have their pattern data XORed with (j*4 ^ j) & 255,
# j being the byte's offset from the start of the pattern (counting its
# length word). Unlike the released tunes in music0.s3m/music1.s3m, they
# keep the +++ order markers that the parts sync to.
import struct, sys

d = bytearray(open(sys.argv[1], 'rb').read())
ordnum, insnum, patnum = struct.unpack_from('<HHH', d, 0x20)
pats = struct.unpack_from('<%dH' % patnum, d, 0x60 + ordnum + insnum * 2)
for p in pats:
    off = p * 16
    if not off:
        continue
    length = struct.unpack_from('<H', d, off)[0]
    for j in range(2, length):
        d[off + j] ^= ((j * 4) ^ j) & 255
open(sys.argv[2], 'wb').write(d)

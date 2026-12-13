#!/usr/bin/env python3
import sys
import struct

# Adds the header that the Fnirsi bootloader checks to a firmware image, in place.
# Usage: python3 add_header.py <tag> <file.bin>
# <tag> has three characters: bin for HS02A, BIN for HS02B

tag = sys.argv[1].encode('ASCII')
path = sys.argv[2]

with open(path, 'rb') as f:
    data = f.read()

header = bytearray(0x10)
header[0:8] = struct.pack('<3sBI', tag[:3], 0x00, len(data))

with open(path, 'wb') as f:
    f.write(header)
    f.write(data)

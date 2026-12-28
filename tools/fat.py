"""Puts the builds for several kinds of Mac into one file: fat.py out in in ..."""
import struct, sys
parts, at, head = [], 16384, b''
for p in sys.argv[2:]:
    b = open(p, 'rb').read(); magic, cpu, sub = struct.unpack('<III', b[:12]); assert magic == 0xfeedfacf, p
    head += struct.pack('>IIIII', cpu, sub, at, len(b), 14); parts.append((at, b)); at = (at + len(b) + 16383) // 16384 * 16384
with open(sys.argv[1], 'wb') as f:
    f.write(struct.pack('>II', 0xcafebabe, len(parts)) + head)
    for at, b in parts: f.write(b'\0' * (at - f.tell())); f.write(b)

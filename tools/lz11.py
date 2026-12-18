#!/usr/bin/env python3
import argparse
import sys
from pathlib import Path


class Lz11Error(ValueError):
    pass


def decompress(data):
    if not data or data[0] != 0x11:
        raise Lz11Error(f"not LZ11 data: first byte {data[:1].hex() or 'missing'}")
    size = int.from_bytes(data[1:4], "little")
    pos = 4
    if size == 0:
        size = int.from_bytes(data[4:8], "little")
        pos = 8
    out = bytearray()
    while len(out) < size:
        if pos >= len(data):
            raise Lz11Error(f"input ended at {pos:#x} with {len(out):#x} of {size:#x} bytes produced")
        flags = data[pos]
        pos += 1
        for bit in range(7, -1, -1):
            if len(out) >= size:
                break
            if not (flags >> bit) & 1:
                out.append(data[pos])
                pos += 1
                continue
            b0 = data[pos]
            indicator = b0 >> 4
            if indicator == 0:
                b1, b2 = data[pos + 1], data[pos + 2]
                length = (((b0 & 0xF) << 4) | (b1 >> 4)) + 0x11
                disp = (((b1 & 0xF) << 8) | b2) + 1
                pos += 3
            elif indicator == 1:
                b1, b2, b3 = data[pos + 1], data[pos + 2], data[pos + 3]
                length = (((b0 & 0xF) << 12) | (b1 << 4) | (b2 >> 4)) + 0x111
                disp = (((b2 & 0xF) << 8) | b3) + 1
                pos += 4
            else:
                b1 = data[pos + 1]
                length = indicator + 1
                disp = (((b0 & 0xF) << 8) | b1) + 1
                pos += 2
            if disp > len(out):
                raise Lz11Error(f"back-reference {disp:#x} before start at output {len(out):#x}")
            start = len(out) - disp
            for i in range(length):
                out.append(out[start + i])
    return bytes(out[:size]), pos


def main():
    parser = argparse.ArgumentParser(description="Decompress Nintendo LZ77 type 0x11 data.")
    parser.add_argument("source", type=Path)
    parser.add_argument("dest", type=Path)
    args = parser.parse_args()
    try:
        out, consumed = decompress(args.source.read_bytes())
    except Lz11Error as error:
        print(error, file=sys.stderr)
        return 1
    args.dest.write_bytes(out)
    print(f"{args.dest}: {len(out):#x} bytes from {consumed:#x} input bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())

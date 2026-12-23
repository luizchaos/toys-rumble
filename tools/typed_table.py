#!/usr/bin/env python3
"""Turn a byte table extracted by dtk into typed C initializers.

dtk only writes extracted data as bytes. MWCC's output for a function can change with the
number of initializers in the tables before it, so tables need initializers of the right type.

Usage: typed_table.py layout table.inc table.typed.inc

The layout describes one entry with the codes of Python's struct module (big-endian),
such as "H" for u16, "f" for f32 or "6H7Bx7H" for a struct with padding.
"""

import re
import struct
import sys
from pathlib import Path

VALUES_PER_LINE = 12


def literal(value: int | float) -> str:
    return f"{value!r}f" if isinstance(value, float) else f"0x{value & 0xFFFFFFFF:X}"


def main() -> None:
    layout, source, target = ">" + sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
    data = bytes(int(value, 16) for value in re.findall(r"0x[0-9A-Fa-f]+", source.read_text()))
    if len(data) % struct.calcsize(layout):
        sys.exit(f"{source}: {len(data)} bytes is not a whole number of entries")

    values = [f"{literal(value)}," for entry in struct.iter_unpack(layout, data) for value in entry]
    lines = [" ".join(values[i : i + VALUES_PER_LINE]) for i in range(0, len(values), VALUES_PER_LINE)]
    text = "\n".join(lines) + "\n"
    if not target.exists() or target.read_text() != text:
        target.write_text(text)


if __name__ == "__main__":
    main()

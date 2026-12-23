#!/usr/bin/env python3
"""Turn a byte table extracted by dtk into a big-endian u16 table.

dtk only writes extracted data as bytes. MWCC's output for a function can change with the
number of initializers in the tables before it, so u16 tables need u16 initializers.

Usage: u16_table.py table.inc table.u16.inc
"""

import re
import sys
from pathlib import Path

VALUES_PER_LINE = 12


def main() -> None:
    source, target = Path(sys.argv[1]), Path(sys.argv[2])
    data = [int(value, 16) for value in re.findall(r"0x[0-9A-Fa-f]+", source.read_text())]
    if len(data) % 2:
        sys.exit(f"{source}: odd number of bytes")

    values = [f"0x{high:02X}{low:02X}," for high, low in zip(data[::2], data[1::2])]
    lines = [" ".join(values[i : i + VALUES_PER_LINE]) for i in range(0, len(values), VALUES_PER_LINE)]
    text = "\n".join(lines) + "\n"
    if not target.exists() or target.read_text() != text:
        target.write_text(text)


if __name__ == "__main__":
    main()

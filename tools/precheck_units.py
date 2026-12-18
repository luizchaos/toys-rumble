#!/usr/bin/env python3
import argparse
import json
import struct
import sys
from pathlib import Path

IGNORED_PREFIXES = (".rela", ".symtab", ".strtab", ".shstrtab", ".comment", ".note", ".mwcats")
FORCE_ACTIVE = 0x08
SHT_NOBITS = 8
SHT_SYMTAB = 2


class Elf:
    def __init__(self, path):
        self.data = path.read_bytes()
        d = self.data
        shoff = struct.unpack(">I", d[0x20:0x24])[0]
        shentsize, shnum, shstrndx = struct.unpack(">HHH", d[0x2E:0x34])
        self.sections = [struct.unpack(">10I", d[shoff + i * shentsize : shoff + (i + 1) * shentsize]) for i in range(shnum)]
        self.strtab_offset = self.sections[shstrndx][4]

    def name(self, base, offset):
        return self.data[base + offset : self.data.index(0, base + offset)].decode("latin1")

    def section_name(self, section):
        return self.name(self.strtab_offset, section[0])

    def code_and_data(self):
        result = {}
        for section in self.sections:
            name = self.section_name(section)
            if name and not name.startswith(IGNORED_PREFIXES):
                result[name] = {"size": section[5], "align": section[8], "nobits": section[1] == SHT_NOBITS}
        return result

    def symbol_flags(self):
        symtabs = [s for s in self.sections if s[1] == SHT_SYMTAB]
        comments = [s for s in self.sections if self.section_name(s) == ".comment"]
        if not symtabs:
            return {}
        symtab = symtabs[0]
        strings = self.sections[symtab[6]][4]
        comment = self.data[comments[0][4] : comments[0][4] + comments[0][5]] if comments else b""
        flags = {}
        for index in range(symtab[5] // 16):
            entry = self.data[symtab[4] + index * 16 : symtab[4] + (index + 1) * 16]
            st_name, _, _, _, _, st_shndx = struct.unpack(">IIIBBH", entry)
            if st_shndx == 0 or st_shndx >= len(self.sections):
                continue
            name = self.name(strings, st_name)
            record = comment[0x2C + index * 8 : 0x2C + index * 8 + 8]
            flag = record[5] if len(record) == 8 else 0
            flags[name] = (self.section_name(self.sections[st_shndx]), flag)
        return flags


def check_unit(root, unit):
    problems = []
    target = Elf(root / unit["target_path"])
    base = Elf(root / unit["base_path"])
    target_sections = target.code_and_data()
    base_sections = base.code_and_data()

    for name, expected in target_sections.items():
        actual = base_sections.get(name)
        if actual is None:
            problems.append(f"section {name} missing (target size {expected['size']:#x})")
            continue
        slack = expected["size"] - actual["size"]
        exact = name.startswith((".text", ".init", ".ctors", ".dtors"))
        if exact and slack != 0:
            problems.append(f"section {name} size {actual['size']:#x}, target {expected['size']:#x}")
        elif not exact and not (0 <= slack < max(expected["align"], 1)):
            problems.append(f"section {name} size {actual['size']:#x}, target {expected['size']:#x} (beyond alignment padding)")
    for name in base_sections:
        if name not in target_sections:
            problems.append(f"section {name} not in target")

    base_flags = base.symbol_flags()
    for symbol, (section, flag) in target.symbol_flags().items():
        if not section.startswith((".ctors", ".dtors")) or symbol.startswith((".", "gap_")):
            continue
        actual = base_flags.get(symbol)
        if actual is None:
            problems.append(f"symbol {symbol} in {section} missing")
        elif flag & FORCE_ACTIVE and not actual[1] & FORCE_ACTIVE:
            problems.append(f"symbol {symbol} in {section} is not force_active; the linker will strip it")
    return problems


def main():
    parser = argparse.ArgumentParser(description="Check compiled units for layout problems objdiff does not score.")
    parser.add_argument("project", type=Path, help="decomp project root (with objdiff.json)")
    args = parser.parse_args()

    config = json.loads((args.project / "objdiff.json").read_text())
    linked = [u for u in config["units"] if u.get("base_path") and (args.project / u["base_path"]).exists()]
    failures = 0
    for unit in linked:
        if not unit.get("metadata", {}).get("complete", False):
            continue
        problems = check_unit(args.project, unit)
        status = "ok" if not problems else "FAIL"
        print(f"{status:4} {unit['name']}")
        for problem in problems:
            print(f"     - {problem}")
        failures += bool(problems)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
import argparse
import hashlib
import json
import re
import struct
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SHT_NOBITS = 8
IGNORED_PREFIXES = (".rela", ".symtab", ".strtab", ".shstrtab", ".comment", ".note", ".mwcats", ".debug", ".line")
CHUNK_DIR = Path("build/chunks")


def align_up(value, alignment):
    return (value + alignment - 1) & ~(alignment - 1) if alignment > 1 else value


def read_elf_sections(path):
    data = path.read_bytes()
    shoff = struct.unpack(">I", data[0x20:0x24])[0]
    shentsize, shnum, shstrndx = struct.unpack(">HHH", data[0x2E:0x34])
    headers = [struct.unpack(">10I", data[shoff + i * shentsize : shoff + (i + 1) * shentsize]) for i in range(shnum)]
    names = headers[shstrndx][4]
    result = []
    for header in headers:
        name = data[names + header[0] : data.index(0, names + header[0])].decode("latin1")
        if name and not name.startswith(IGNORED_PREFIXES) and header[2] & 0x2:
            result.append((name, header[3], header[5], max(header[8], 1)))
    return result


def output_section(name):
    return name.split("$", 1)[0]


def original_sizes(path):
    """The section sizes of the original object, or None for objects that are not ours. Ours can have larger and extra
    sections: C++ objects have copies of shared functions that the linker merges with the ones of another object."""
    parts = path.parts
    if "src" not in parts:
        return None
    index = parts.index("src")
    original = Path(*parts[:index], "obj", *parts[index + 1 :])
    return {name: size for name, _, size, _ in read_elf_sections(original)} if original.exists() else None


def plan_chunks(root, objects, reference_elf, target_size):
    bases = {name: address for name, address, _, _ in read_elf_sections(reference_elf)}
    fill = dict(bases)
    layouts = []
    for relative in objects:
        placed = {}
        original = original_sizes(root / relative)
        for name, _, size, alignment in read_elf_sections(root / relative):
            if "$" in name:
                continue
            if original is not None:
                if name not in original:
                    continue
                size = original[name]
            section = output_section(name)
            if section not in fill:
                raise ValueError(f"{relative}: section {name} has no base address in {reference_elf}")
            start = align_up(fill[section], alignment)
            fill[section] = start + size
            placed[section] = (start, alignment)
        layouts.append(placed)

    chunks = []
    current = []
    first_start = {}
    max_align = {}
    for index, placed in enumerate(layouts):
        fits = len(current) < target_size
        if fits:
            for section, (start, alignment) in placed.items():
                anchor = first_start.get(section, start)
                # The final link drops the copies of shared data that come before in the chunk, so the padding of a
                # section with a large alignment is only right at the start of a chunk
                is_first_large = alignment > 16 and alignment > max_align.get(section, 1)
                if is_first_large or anchor % max(alignment, max_align.get(section, 1)) != 0:
                    fits = False
                    break
        if not fits and current:
            chunks.append(current)
            current, first_start, max_align = [], {}, {}
        current.append(index)
        for section, (start, alignment) in placed.items():
            first_start.setdefault(section, start)
            max_align[section] = max(alignment, max_align.get(section, 1))
    if current:
        chunks.append(current)
    return chunks


def force_active_symbols(root, objects):
    symbols = set()
    for relative in objects:
        data = (root / relative).read_bytes()
        if b".ctors" not in data and b".dtors" not in data:
            continue
        shoff = struct.unpack(">I", data[0x20:0x24])[0]
        shentsize, shnum, shstrndx = struct.unpack(">HHH", data[0x2E:0x34])
        headers = [struct.unpack(">10I", data[shoff + i * shentsize : shoff + (i + 1) * shentsize]) for i in range(shnum)]
        names = headers[shstrndx][4]
        section_names = [data[names + h[0] : data.index(0, names + h[0])].decode("latin1") for h in headers]
        for header in headers:
            if header[1] != 2:
                continue
            strings = headers[header[6]][4]
            for offset in range(header[4], header[4] + header[5], 16):
                st_name, _, _, st_info, _, st_shndx = struct.unpack(">IIIBBH", data[offset : offset + 16])
                if 0 < st_shndx < len(headers) and section_names[st_shndx].startswith((".ctors", ".dtors")):
                    name = data[strings + st_name : data.index(0, strings + st_name)].decode("latin1")
                    if name and st_info >> 4 != 0 and not name.startswith((".", "_ctors", "_dtors")):
                        symbols.add(name)
    return sorted(symbols)


def write_lcf(source, destination, extra_force_active):
    text = source.read_text()
    match = re.search(r"FORCEACTIVE\s*\{", text)
    addition = "".join(f"    {name}\n" for name in extra_force_active)
    text = text[: match.end()] + "\n" + addition + text[match.end() :] if match else text + "\nFORCEACTIVE\n{\n" + addition + "}\n"
    destination.write_text(text)


def digest(paths):
    hasher = hashlib.sha1()
    for path in paths:
        hasher.update(str(path).encode())
        hasher.update(path.read_bytes())
    return hasher.hexdigest()


def main():
    parser = argparse.ArgumentParser(description="Link a decomp DOL with mwld in cached partial-link chunks.")
    parser.add_argument("--wrapper", help="wibo or wine path; omit to run the linker directly (Windows)")
    parser.add_argument("linker", help="mwldeppc.exe path")
    parser.add_argument("args", nargs=argparse.REMAINDER, help="the original mwld arguments")
    parser.add_argument("--reference-elf", type=Path, default=Path("build/WPSE/main.reference.elf"))
    parser.add_argument("--chunk-size", type=int, default=400)
    parser.add_argument("--jobs", type=int, default=4)
    args = parser.parse_args()

    linker_cmd = [args.wrapper, args.linker] if args.wrapper else [args.linker]
    mw_args = list(args.args)
    response = next(a for a in mw_args if a.startswith("@"))
    output = Path(mw_args[mw_args.index("-o") + 1])
    lcf = Path(mw_args[mw_args.index("-lcf") + 1])
    flags = [a for i, a in enumerate(mw_args) if a != response and a not in ("-o", "-lcf") and mw_args[i - 1] not in ("-o", "-lcf")]
    objects = [line for line in Path(response[1:]).read_text().splitlines() if line.strip()]
    root = Path(".")

    if not args.reference_elf.exists():
        print(f"no reference ELF at {args.reference_elf}; linking all objects directly (slow, once)", file=sys.stderr)
        code = subprocess.call([*linker_cmd, *mw_args])
        if code == 0:
            args.reference_elf.write_bytes(output.read_bytes())
        sys.exit(code)

    started = time.monotonic()
    CHUNK_DIR.mkdir(parents=True, exist_ok=True)
    chunks = plan_chunks(root, objects, args.reference_elf, args.chunk_size)
    planned = time.monotonic()

    jobs = []
    chunk_outputs = []
    for number, members in enumerate(chunks):
        paths = [Path(objects[i]) for i in members]
        key = digest(paths)[:16]
        chunk_output = CHUNK_DIR / f"chunk_{number:03d}_{key}.o"
        chunk_outputs.append(chunk_output)
        if not chunk_output.exists():
            listing = CHUNK_DIR / f"chunk_{number:03d}.rsp"
            listing.write_text("\n".join(str(p) for p in paths) + "\n")
            jobs.append([*linker_cmd, *flags, "-r", "-o", str(chunk_output), f"@{listing}"])
    for stale in CHUNK_DIR.glob("chunk_*.o"):
        if stale not in chunk_outputs:
            stale.unlink()

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        codes = list(pool.map(lambda job: subprocess.call(job), jobs))
    if any(codes):
        print(f"partial link failed ({sum(1 for c in codes if c)} chunks)", file=sys.stderr)
        for chunk_output in chunk_outputs:
            chunk_output.unlink(missing_ok=True)
        sys.exit(1)
    partial = time.monotonic()

    final_lcf = CHUNK_DIR / "final.lcf"
    write_lcf(lcf, final_lcf, force_active_symbols(root, objects))
    final_rsp = CHUNK_DIR / "final.rsp"
    final_rsp.write_text("\n".join(str(p) for p in chunk_outputs) + "\n")
    code = subprocess.call([*linker_cmd, *flags, "-lcf", str(final_lcf), "-o", str(output), f"@{final_rsp}"])
    finished = time.monotonic()
    if code == 0:
        expected = {name: address for name, address, _, _ in read_elf_sections(args.reference_elf)}
        actual = {name: address for name, address, _, _ in read_elf_sections(output)}
        moved = sorted(name for name in expected if name in actual and actual[name] != expected[name])
        if moved:
            print(
                f"warning: section layout differs from {args.reference_elf} ({', '.join(moved)}); "
                "chunk boundaries may add padding a direct link would not. Check with `python3 configure.py --direct-link`.",
                file=sys.stderr,
            )
    print(
        f"chunked link: {len(chunks)} chunks, {len(jobs)} relinked, plan {planned - started:.1f}s, "
        f"partial {partial - planned:.1f}s, final {finished - partial:.1f}s",
        file=sys.stderr,
    )
    sys.exit(code)


if __name__ == "__main__":
    main()

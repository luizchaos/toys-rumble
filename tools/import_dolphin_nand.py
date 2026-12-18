#!/usr/bin/env python3
import argparse
import hashlib
import json
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import wad_extract

SHARED_FLAG = 0x8000
DEFAULT_NAND = Path.home() / "Library/Application Support/Dolphin/Wii"


def read_content_map(path):
    raw = path.read_bytes() if path.exists() else b""
    return {raw[i + 8 : i + 28].hex(): raw[i : i + 8].decode("ascii") for i in range(0, len(raw) - 27, 28)}


def main():
    parser = argparse.ArgumentParser(description="Copy a title's decrypted contents out of a Dolphin NAND.")
    parser.add_argument("wad", type=Path, help="the WAD that was installed; its TMD defines the expected contents")
    parser.add_argument("--nand", type=Path, default=DEFAULT_NAND, help="Dolphin Wii NAND root")
    parser.add_argument("--out", type=Path, help="output directory (default: extracted/<game code> next to the WAD)")
    args = parser.parse_args()

    info = wad_extract.parse_wad(args.wad.read_bytes())
    tid = info["title_id"]
    title_dir = args.nand / "title" / tid[:8] / tid[8:] / "content"
    shared_map = read_content_map(args.nand / "shared1" / "content.map")
    out_dir = args.out or args.wad.parent / "extracted" / info["game_code"]
    out_dir.mkdir(parents=True, exist_ok=True)

    results = []
    for content in info["contents"]:
        name = f"{content['content_id']:08x}.app"
        if content["type"] & SHARED_FLAG:
            shared_name = shared_map.get(content["sha1"])
            source = args.nand / "shared1" / f"{shared_name}.app" if shared_name else None
        else:
            source = title_dir / name
        if source is None or not source.exists():
            results.append({"file": name, "index": content["index"], "status": "missing", "source": str(source)})
            continue
        blob = source.read_bytes()
        sha1_ok = hashlib.sha1(blob).hexdigest() == content["sha1"] and len(blob) == content["size"]
        if sha1_ok:
            shutil.copyfile(source, out_dir / name)
        results.append(
            {
                "file": name,
                "index": content["index"],
                "shared": bool(content["type"] & SHARED_FLAG),
                "size": len(blob),
                "sha1_ok": sha1_ok,
                "kind": wad_extract.classify(blob),
                "source": str(source),
            }
        )

    print(json.dumps({"out": str(out_dir), "boot_index": info["boot_index"], "contents": results}, indent=2))
    return 0 if all(r.get("sha1_ok") for r in results) else 1


if __name__ == "__main__":
    sys.exit(main())

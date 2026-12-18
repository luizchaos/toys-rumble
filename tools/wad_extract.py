#!/usr/bin/env python3
import argparse
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

U8_MAGIC = b"\x55\xaa\x38\x2d"


def align(value, boundary=0x40):
    return (value + boundary - 1) & ~(boundary - 1)


def parse_wad(data):
    header_size, kind, version, cert_size, _, ticket_size, tmd_size, data_size, footer_size = struct.unpack(
        ">I2sHIIIIII", data[:0x20]
    )
    offset = align(header_size)
    cert_offset = offset
    offset = align(offset + cert_size)
    ticket_offset = offset
    offset = align(offset + ticket_size)
    tmd_offset = offset
    offset = align(offset + tmd_size)
    data_offset = offset
    footer_offset = align(data_offset + data_size)

    ticket = data[ticket_offset : ticket_offset + ticket_size]
    tmd = data[tmd_offset : tmd_offset + tmd_size]
    content_count, boot_index = struct.unpack(">HH", tmd[0x1DE:0x1E2])

    contents = []
    cursor = data_offset
    for i in range(content_count):
        entry = tmd[0x1E4 + 36 * i : 0x1E4 + 36 * (i + 1)]
        content_id, index, content_type, size = struct.unpack(">IHHQ", entry[:16])
        contents.append(
            {
                "content_id": content_id,
                "index": index,
                "type": content_type,
                "size": size,
                "sha1": entry[16:36].hex(),
                "offset": cursor,
            }
        )
        cursor = align(cursor + align(size, 16))

    title_id = tmd[0x18C:0x194]
    return {
        "kind": kind.decode("latin1"),
        "version": version,
        "cert": (cert_offset, cert_size),
        "ticket": (ticket_offset, ticket_size),
        "tmd": (tmd_offset, tmd_size),
        "data": (data_offset, data_size),
        "footer": (footer_offset, footer_size),
        "title_id": title_id.hex(),
        "game_code": title_id[4:].decode("latin1"),
        "ios": tmd[0x184:0x18C].hex(),
        "title_version": struct.unpack(">H", tmd[0x1DC:0x1DE])[0],
        "boot_index": boot_index,
        "encrypted_title_key": ticket[0x1BF:0x1CF].hex(),
        "ticket_common_key_index": ticket[0x1F1],
        "contents": contents,
    }


def classify(blob):
    if blob[:4] == U8_MAGIC:
        return "u8-archive"
    if blob[0x40:0x44] == b"IMET" or blob[0x80:0x84] == b"IMET":
        return "imet-banner"
    if blob[:1] == b"\x11":
        return "lz11-compressed"
    if len(blob) >= 0x100 and is_dol(blob):
        return "dol"
    return "unknown"


def is_dol(blob):
    offsets = struct.unpack(">18I", blob[0x00:0x48])
    addresses = struct.unpack(">18I", blob[0x48:0x90])
    sizes = struct.unpack(">18I", blob[0x90:0xD8])
    used = [(o, a, s) for o, a, s in zip(offsets, addresses, sizes) if s]
    if not used or not sizes[0]:
        return False
    in_file = all(0x100 <= o and o + s <= len(blob) for o, _, s in used)
    in_memory = all(0x80000000 <= a and a + s <= 0x81800000 for _, a, s in used)
    return in_file and in_memory


def aes_cbc_decrypt(key, iv, blob):
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

    decryptor = Cipher(algorithms.AES(key), modes.CBC(iv)).decryptor()
    return decryptor.update(blob) + decryptor.finalize()


def load_candidate_keys(path):
    raw = path.read_bytes()
    if len(raw) == 16:
        return [raw]
    text = raw.decode("utf-8", errors="replace")
    return [bytes.fromhex(match) for match in re.findall(r"(?<![0-9A-Fa-f])[0-9A-Fa-f]{32}(?![0-9A-Fa-f])", text)]


def title_key_for(info, common_key):
    title_iv = bytes.fromhex(info["title_id"]) + bytes(8)
    return aes_cbc_decrypt(common_key, title_iv, bytes.fromhex(info["encrypted_title_key"]))


def decrypt_content(data, content, title_key):
    padded = align(content["size"], 16)
    encrypted = data[content["offset"] : content["offset"] + padded]
    iv = struct.pack(">H", content["index"]) + bytes(14)
    return aes_cbc_decrypt(title_key, iv, encrypted)[: content["size"]]


def select_title_key(data, info, candidates):
    probe = min(info["contents"], key=lambda c: c["size"])
    for position, candidate in enumerate(candidates):
        title_key = title_key_for(info, candidate)
        if hashlib.sha1(decrypt_content(data, probe, title_key)).hexdigest() == probe["sha1"]:
            return position, title_key
    return None, None


def decrypt_contents(data, info, title_key, out_dir):
    out_dir.mkdir(parents=True, exist_ok=True)
    results = []
    for content in info["contents"]:
        plain = decrypt_content(data, content, title_key)
        name = f"{content['content_id']:08x}.app"
        (out_dir / name).write_bytes(plain)
        results.append(
            {
                "file": name,
                "index": content["index"],
                "size": content["size"],
                "sha1_ok": hashlib.sha1(plain).hexdigest() == content["sha1"],
                "kind": classify(plain),
            }
        )
    return results


def main():
    parser = argparse.ArgumentParser(description="Inspect and decrypt a Wii WAD.")
    parser.add_argument("wad", type=Path)
    parser.add_argument("--common-key", type=Path, help="16-byte binary key file, or a text file with one or more 32-hex-digit keys")
    parser.add_argument("--out", type=Path, help="output directory for decrypted .app contents")
    args = parser.parse_args()

    data = args.wad.read_bytes()
    info = parse_wad(data)
    if args.common_key is None:
        print(json.dumps(info, indent=2))
        return 0

    candidates = load_candidate_keys(args.common_key)
    if not candidates:
        print("no 16-byte key found in the common key file (binary or 32 hex digits per key)", file=sys.stderr)
        return 2
    position, title_key = select_title_key(data, info, candidates)
    if title_key is None:
        print(f"none of the {len(candidates)} candidate keys decrypts this WAD (SHA-1 mismatch)", file=sys.stderr)
        return 1
    out_dir = args.out or args.wad.parent / "extracted" / info["game_code"]
    results = decrypt_contents(data, info, title_key, out_dir)
    report = {"out": str(out_dir), "matched_key_position": position, "boot_index": info["boot_index"], "contents": results}
    print(json.dumps(report, indent=2))
    return 0 if all(r["sha1_ok"] for r in results) else 1


if __name__ == "__main__":
    sys.exit(main())

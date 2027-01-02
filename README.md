<p align="center">
  <img src="docs/logo.png" alt="Toys Rumble" width="520">
</p>

# Toys Rumble

A work-in-progress **matching decompilation** of *Toys Rumble*, a 2009 WiiWare game (USA, game ID `WPSE`).

The goal is C and C++ source code that compiles, with the original Metrowerks compilers, back into a `main.dol` that is byte-for-byte identical to the original. Every build checks this: the rebuilt `main.dol` must match the SHA-1 in [`config/WPSE/build.sha1`](config/WPSE/build.sha1).

This repository contains **no game code, data or assets**. To build it you need your own copy of the game.

## Progress

![Code progress map](docs/progress-map.svg)

<!-- progress:start -->
**97.5% of the code is decompiled** (3,005,604 of 3,082,236 bytes, 12,790 of 13,926 functions).

| Part | Code | Functions done | Done |
|---|---:|---:|---:|
| Game code | 1,514,296 B | 6,624 / 7,398 | 95.1% |
| Nintendo libraries | 1,480,328 B | 5,842 / 6,202 | 99.8% |
| Metrowerks runtime and C library | 66,764 B | 181 / 183 | 99.98% |
| Debugger (MetroTRK) | 20,848 B | 143 / 143 | 100.0% |

<details>
<summary>By library</summary>

| Library | Range | Code | Functions done | Done |
|---|---|---:|---:|---:|
| Startup | `80004000`–`800066C0` | 9,716 B | 12 / 13 | 99.92% |
| Game: logic and screens | `80052500`–`801770F4` | 1,159,588 B | 5,519 / 6,256 | 94.1% |
| RevoEX, NCD and CNT (approx.) | `801770F4`–`8017B000` | 15,536 B | 111 / 115 | 99.8% |
| HBM (HOME button menu) (approx.) | `8017B000`–`8019DC50` | 139,812 B | 466 / 493 | 99.8% |
| Game: engine | `8019DC50`–`801F6060` | 354,708 B | 1,105 / 1,142 | 98.3% |
| JPEG (RVL_MWM) and FA (SD card FAT) | `801F6060`–`80226DD0` | 197,116 B | 714 / 832 | 99.5% |
| NW4R EF (effects) (approx.) | `80226DD0`–`8023CDF8` | 89,512 B | 136 / 149 | 99.9% |
| NW4R G3D (3D) (approx.) | `8023CDF8`–`80273650` | 218,668 B | 875 / 922 | 99.9% |
| NW4R SND (sound) (approx.) | `80273650`–`80294488` | 130,384 B | 775 / 829 | 99.7% |
| NW4R LYT, UT and math (approx.) | `80294488`–`802B1800` | 116,364 B | 554 / 577 | 99.9% |
| SDK base (PPCArch) | `802B1800`–`802B1A10` | 356 B | 23 / 23 | 100.0% |
| SDK OS | `802B1A10`–`802C0AC0` | 60,040 B | 273 / 284 | 99.9% |
| SDK EXI (approx.) | `802C0AC0`–`802C2BF0` | 8,332 B | 25 / 26 | 99.90% |
| SDK SI (approx.) | `802C2BF0`–`802C3F80` | 4,892 B | 19 / 19 | 100.0% |
| SDK DB | `802C3F80`–`802C4080` | 232 B | 5 / 5 | 100.0% |
| SDK VI | `802C4080`–`802C8A80` | 18,684 B | 43 / 44 | 99.98% |
| SDK MTX | `802C8A80`–`802C9B50` | 4,096 B | 30 / 31 | 99.8% |
| SDK GX | `802C9B50`–`802D1850` | 30,988 B | 174 / 179 | 99.8% |
| SDK DVD (approx.) | `802D1850`–`802D9EE0` | 33,760 B | 118 / 124 | 99.9% |
| SDK AI | `802D9EE0`–`802DA490` | 1,392 B | 11 / 12 | 99.7% |
| SDK AX | `802DA490`–`802DD7E0` | 12,748 B | 76 / 83 | 99.6% |
| SDK AXFX | `802DD7E0`–`802E0A60` | 12,700 B | 40 / 44 | 99.6% |
| SDK MEM | `802E0A60`–`802E1CF0` | 4,668 B | 27 / 27 | 100.0% |
| SDK CX | `802E1CF0`–`802E3AE0` | 7,596 B | 16 / 16 | 100.0% |
| SDK DSP | `802E3AE0`–`802E4630` | 2,840 B | 14 / 15 | 99.7% |
| SDK NAND (approx.) | `802E4630`–`802E7C50` | 13,424 B | 67 / 73 | 99.6% |
| SDK SC (approx.) | `802E7C50`–`802E9FF0` | 8,824 B | 43 / 46 | 99.8% |
| SDK ENC | `802E9FF0`–`802EFCD0` | 23,384 B | 68 / 72 | 99.9% |
| SDK ARC | `802EFCD0`–`802F08E0` | 3,036 B | 13 / 14 | 99.7% |
| SDK ESP, IPC, FS | `802F08E0`–`802F4C40` | 16,748 B | 80 / 84 | 99.9% |
| SDK PAD | `802F4C40`–`802F6BC0` | 7,936 B | 24 / 26 | 99.8% |
| SDK WPAD | `802F6BC0`–`80304650` | 55,176 B | 122 / 125 | 99.96% |
| SDK KPAD | `80304650`–`803086D0` | 16,312 B | 33 / 34 | 99.95% |
| SDK EUART, USB | `803086D0`–`80309FA0` | 6,240 B | 17 / 18 | 99.94% |
| SDK WUD | `80309FA0`–`803109E0` | 26,636 B | 92 / 94 | 99.92% |
| SDK BTE (Bluetooth) (approx.) | `803109E0`–`8033E1B0` | 185,864 B | 731 / 739 | 99.96% |
| SDK TPL and remaining (approx.) | `8033E1B0`–`8033F974` | 6,032 B | 27 / 28 | 99.9% |
| Runtime and MSL (approx.) | `8033F974`–`8034D84C` | 57,048 B | 169 / 170 | 99.99% |
| MetroTRK | `8034D84C`–`803529C0` | 20,848 B | 143 / 143 | 100.0% |

"approx." means the start or end of the range is estimated from the library's version string and decomp-toolkit's object split, not confirmed by a symbol.

</details>
<!-- progress:end -->

Run `python3 tools/progress_map.py` after a build to refresh the map, the table above and an interactive version at `build/WPSE/progress-map.html`.

## The original file

Only `main.dol` is needed. It is the main executable inside the WiiWare WAD (content 1, LZ11-compressed).

| File | Size | SHA-1 | SHA-256 |
|---|---:|---|---|
| WiiWare WAD (title `00010001-57505345`) | 27,330,304 B | `fa02ca7a05596498f5980ce0faf351533a1c1b91` | `3edf8518c33ea03a04a0c519ae586a29e9b40a32327be72623277773ac88f680` |
| `main.dol` (decompressed content 1) | 4,094,880 B | `fd9a2c00c97e420a42355e2c27f3dc0ebbd3d8f9` | `ad1a59896d3ade6b2ac35c24faa578fb3cdf8c2e2d3a9040ba8784cd033053da` |

Never commit the WAD, `main.dol` or any other game file. `.gitignore` already excludes `orig/*/*`, `*.dol` and `build/`.

### Getting `main.dol` from your WAD

Choose one of these:

- **With Dolphin** (no keys needed): install the WAD into Dolphin's NAND (*Tools → Install WAD to the NAND*), then copy the decrypted contents out:

  ```bash
  python3 tools/import_dolphin_nand.py path/to/your.wad --out extracted
  ```

  `--nand` points at another Dolphin user folder. The tool only copies files whose SHA-1 matches the WAD's TMD.

- **With the Wii common key**, which you must supply yourself:

  ```bash
  python3 tools/wad_extract.py path/to/your.wad --common-key path/to/common-key.bin --out extracted
  ```

Then decompress content 1 into place:

```bash
python3 tools/lz11.py extracted/00000001.app orig/WPSE/main.dol
```

## Building

You need Python 3 and [Ninja](https://ninja-build.org/). The first build downloads decomp-toolkit, objdiff, wibo, sjiswrap and the Metrowerks compilers into `build/`. On an Apple Silicon Mac, wibo runs through Rosetta 2 (`softwareupdate --install-rosetta`).

```bash
python3 configure.py
ninja
```

A good build ends with `build/WPSE/main.dol: OK`.

### Fast linking

`mwldeppc.exe` gets slower with the square of the number of objects: linking all ~8,800 objects in one call takes 4 to 13 minutes. So the build links in cached groups with [`tools/chunked_link.py`](tools/chunked_link.py). A cold link takes about 11 seconds, and a build after changing one file about 3 seconds. Groups are cut only where every section is already aligned, and `.ctors`/`.dtors` references stay force-active, so the result is identical to a single link.

The grouped link uses `build/WPSE/main.reference.elf` to plan the groups. If it is missing, the first link runs the slow single link once and saves it. To always link in one call, run `python3 configure.py --direct-link`.

## Decompiling a unit

1. Pick a unit in the progress map or with [objdiff](https://github.com/encounter/objdiff) (`objdiff.json` is generated by `configure.py`).
2. Add its ranges to [`config/WPSE/splits.txt`](config/WPSE/splits.txt) and fix names in [`config/WPSE/symbols.txt`](config/WPSE/symbols.txt).
3. Add the source file to `configure.py` as `NonMatching`, write it under `src/`, and iterate in objdiff until every function is 100%.
4. Run `python3 tools/precheck_units.py .` to catch what objdiff does not score: padding between functions and dead-stripped `.ctors`/`.dtors` references.
5. Switch it to `Matching` and run `ninja` until `main.dol: OK`.

Notes for this game:

- The version strings report compiler 4.3 build 145 for the Revolution SDK (use `Wii/1.0`) and build 151 for NW4R (`Wii/1.1`). The game code also uses `Wii/1.1`, with C++ exceptions and RTTI on; the matching functions confirm it.
- The Metrowerks runtime needs `-func_align 4`.
- Library ranges and how each was found are in [`config/WPSE/regions.json`](config/WPSE/regions.json).

## Project layout

| Path | What it holds |
|---|---|
| `config/WPSE/` | decomp-toolkit configuration, symbols, splits and library ranges |
| `src/`, `include/` | decompiled source and headers |
| `tools/` | build helpers: `project.py` (from dtk-template), `chunked_link.py`, `precheck_units.py`, `progress_map.py`, `wad_extract.py`, `import_dolphin_nand.py`, `lz11.py` |
| `docs/` | dtk-template guides ([getting started](docs/getting_started.md), [splits](docs/splits.md), [symbols](docs/symbols.md)) and README images |

## Credits

- [decomp-toolkit](https://github.com/encounter/decomp-toolkit), [dtk-template](https://github.com/encounter/dtk-template) and [objdiff](https://github.com/encounter/objdiff) by encounter.
- [wibo](https://github.com/decompals/wibo) by decompals.
- The complete matching decompilation of this game by [revvmp](https://github.com/revvmp) (MIT License), used here as a reference for function names, types, unit boundaries and, for the game code, how the source is structured. The sources here are written separately, with their own names and comments. Its license is in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- [veryfat-dungeon](https://github.com/Tanline666/veryfat-dungeon) by Tanline666, whose SDK sources helped confirm which SDK build this game uses.
- The GC/Wii decompilation community at [decomp.dev](https://decomp.dev).

## License

[CC0 1.0 Universal](LICENSE), like dtk-template and most GameCube and Wii decompilation projects. The parts that follow the decompilation by revvmp are also covered by its MIT License, in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

This project is not affiliated with or endorsed by Nintendo or any of the game's rights holders. It contains no original game code or assets.

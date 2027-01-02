#!/usr/bin/env python3

###
# Generates build files for the project.
# This file also includes the project configuration,
# such as compiler flags and the object matching status.
#
# Usage:
#   python3 configure.py
#   ninja
#
# Append --help to see available options.
###

import argparse
import sys
from pathlib import Path
from typing import Any, Dict, List

from tools.project import (
    Object,
    ProgressCategory,
    ProjectConfig,
    calculate_progress,
    generate_build,
    is_windows,
)

# Game versions
DEFAULT_VERSION = 0
VERSIONS = [
    "WPSE",  # 0
]

parser = argparse.ArgumentParser()
parser.add_argument(
    "mode",
    choices=["configure", "progress"],
    default="configure",
    help="script mode (default: configure)",
    nargs="?",
)
parser.add_argument(
    "-v",
    "--version",
    choices=VERSIONS,
    type=str.upper,
    default=VERSIONS[DEFAULT_VERSION],
    help="version to build",
)
parser.add_argument(
    "--build-dir",
    metavar="DIR",
    type=Path,
    default=Path("build"),
    help="base build directory (default: build)",
)
parser.add_argument(
    "--binutils",
    metavar="BINARY",
    type=Path,
    help="path to binutils (optional)",
)
parser.add_argument(
    "--compilers",
    metavar="DIR",
    type=Path,
    help="path to compilers (optional)",
)
parser.add_argument(
    "--map",
    action="store_true",
    help="generate map file(s)",
)
parser.add_argument(
    "--debug",
    action="store_true",
    help="build with debug info (non-matching)",
)
if not is_windows():
    parser.add_argument(
        "--wrapper",
        metavar="BINARY",
        type=Path,
        help="path to wibo or wine (optional)",
    )
parser.add_argument(
    "--dtk",
    metavar="BINARY | DIR",
    type=Path,
    help="path to decomp-toolkit binary or source (optional)",
)
parser.add_argument(
    "--objdiff",
    metavar="BINARY | DIR",
    type=Path,
    help="path to objdiff-cli binary or source (optional)",
)
parser.add_argument(
    "--direct-link",
    action="store_true",
    help="link the DOL in one mwld call instead of cached partial-link chunks",
)
parser.add_argument(
    "--sjiswrap",
    metavar="EXE",
    type=Path,
    help="path to sjiswrap.exe (optional)",
)
parser.add_argument(
    "--ninja",
    metavar="BINARY",
    type=Path,
    help="path to ninja binary (optional)",
)
parser.add_argument(
    "--verbose",
    action="store_true",
    help="print verbose output",
)
parser.add_argument(
    "--non-matching",
    dest="non_matching",
    action="store_true",
    help="builds equivalent (but non-matching) or modded objects",
)
parser.add_argument(
    "--warn",
    dest="warn",
    type=str,
    choices=["all", "off", "error"],
    help="how to handle warnings",
)
parser.add_argument(
    "--no-progress",
    dest="progress",
    action="store_false",
    help="disable progress calculation",
)
args = parser.parse_args()

config = ProjectConfig()
config.version = str(args.version)
version_num = VERSIONS.index(config.version)

# Apply arguments
config.build_dir = args.build_dir
config.dtk_path = args.dtk
config.objdiff_path = args.objdiff
config.binutils_path = args.binutils
config.compilers_path = args.compilers
config.generate_map = args.map
config.non_matching = args.non_matching
config.sjiswrap_path = args.sjiswrap
if not args.direct_link:
    config.chunked_link = Path("tools/chunked_link.py")
config.ninja_path = args.ninja
config.progress = args.progress
if not is_windows():
    config.wrapper = args.wrapper
# Don't build asm unless we're --non-matching
if not config.non_matching:
    config.asm_dir = None

# Tool versions
config.binutils_tag = "2.42-2"
config.compilers_tag = "20251118"
config.dtk_tag = "v1.9.0"
config.objdiff_tag = "v3.8.3"
config.sjiswrap_tag = "v1.2.2"
config.wibo_tag = "1.0.3"

# Project
config.config_path = Path("config") / config.version / "config.yml"
config.check_sha_path = Path("config") / config.version / "build.sha1"
config.asflags = [
    "-mgekko",
    "--strip-local-absolute",
    "-I include",
    f"-I build/{config.version}/include",
    f"--defsym BUILD_VERSION={version_num}",
]
config.ldflags = [
    "-fp hardware",
    "-nodefaults",
]
if args.debug:
    config.ldflags.append("-g")  # Or -gdwarf-2 for Wii linkers
if args.map:
    config.ldflags.append("-mapunused")
    # config.ldflags.append("-listclosure") # For Wii linkers

# Use for any additional files that should cause a re-configure when modified
config.reconfig_deps = []

# Optional numeric ID for decomp.me preset
# Can be overridden in libraries or objects
config.scratch_preset_id = None

# Base flags, common to most GC/Wii games.
# Generally leave untouched, with overrides added below.
cflags_base = [
    "-nodefaults",
    "-proc gekko",
    "-align powerpc",
    "-enum int",
    "-fp hardware",
    "-Cpp_exceptions off",
    "-O4,p",
    "-inline auto",
    '-pragma "cats off"',
    '-pragma "warn_notinlined off"',
    "-maxerrors 1",
    "-nosyspath",
    "-RTTI off",
    "-fp_contract on",
    "-str reuse",
    "-enc SJIS",
    "-i include",
    f"-i build/{config.version}/include",
    f"-DBUILD_VERSION={version_num}",
    f"-DVERSION_{config.version}",
]

# Debug flags
if args.debug:
    # Or -sym dwarf-2 for Wii compilers
    cflags_base.extend(["-sym on", "-DDEBUG=1"])
else:
    cflags_base.append("-DNDEBUG=1")

# Warning flags
if args.warn == "all":
    cflags_base.append("-W all")
elif args.warn == "off":
    cflags_base.append("-W off")
elif args.warn == "error":
    cflags_base.append("-W error")

# The HOME menu is C++, even in its C files
cflags_hbm = [
    *(flag for flag in cflags_base if flag not in ("-RTTI off", "-fp_contract on")),
    "-lang=c++",
    "-ipa file",
    "-fp_contract off",
    "-func_align 16",
    "-sdata 0",
    "-sdata2 0",
    "-RTTI on",
]

cflags_nw4r = [
    *(flag for flag in cflags_base if flag != "-fp_contract on"),
    "-fp_contract off",
    "-ipa file",
]

# The network library reads each file to the end before the inlining
cflags_revoex = [*(flag for flag in cflags_base if flag != "-inline auto"), "-inline auto,deferred"]

cflags_tmcjpeg = [*cflags_base, "-func_align 4", "-use_lmw_stmw on", "-str reuse,readonly"]

# Metrowerks library flags
cflags_runtime = [
    *cflags_base,
    "-use_lmw_stmw on",
    "-str reuse,pool,readonly",
    "-gccinc",
    "-common off",
    "-inline auto",
    "-func_align 4",
]

cflags_msl = [
    *(flag for flag in cflags_runtime if flag != "-fp_contract on"),
    "-fp_contract off",
    "-ipa file",
]

# The debugger. Most of its units have their own flags for the small data.
cflags_trk = [
    *cflags_base,
    "-str reuse,readonly",
    "-use_lmw_stmw on",
    "-sdata 0",
    "-sdata2 0",
    "-func_align 4",
]
trk_small = ["-sdata 8"]
trk_pool = ["-str reuse,pool,noreadonly"]

cflags_rvl_sdk = [
    *(flag for flag in cflags_base if flag not in ("-fp_contract on", "-inline auto")),
    "-inline auto,level=3",
    "-ipa file",
    "-sdata 8",
    "-sdata2 8",
]

# EXIBios was built with a lower optimization level than the rest of the SDK
cflags_rvl_exi = [*("-O3" if flag == "-O4,p" else flag for flag in cflags_rvl_sdk), "-func_align 16"]

cflags_game = [
    *(flag for flag in cflags_base if flag not in ("-Cpp_exceptions off", "-RTTI off", "-fp_contract on")),
    "-Cpp_exceptions on",
    "-RTTI on",
    "-fp_contract off",
    "-ipa file",
]

# REL flags
cflags_rel = [
    *cflags_base,
    "-sdata 0",
    "-sdata2 0",
]

config.linker_version = "Wii/1.1"


# Helper function for Dolphin libraries
def DolphinLib(lib_name: str, objects: List[Object]) -> Dict[str, Any]:
    return {
        "lib": lib_name,
        "mw_version": "GC/1.2.5n",
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": objects,
    }


def RevolutionLib(lib_name: str, objects: List[Object]) -> Dict[str, Any]:
    return {
        "lib": lib_name,
        "mw_version": "Wii/1.0",
        "cflags": cflags_rvl_sdk,
        "progress_category": "sdk",
        "objects": objects,
    }


# Helper function for REL script objects
def Rel(lib_name: str, objects: List[Object]) -> Dict[str, Any]:
    return {
        "lib": lib_name,
        "mw_version": "GC/1.3.2",
        "cflags": cflags_rel,
        "progress_category": "game",
        "objects": objects,
    }


Matching = True                   # Object matches and should be linked
NonMatching = False               # Object does not match and should not be linked
Equivalent = config.non_matching  # Object should be linked when configured with --non-matching


# Object is only matching for specific versions
def MatchingFor(*versions):
    return config.version in versions


config.warn_missing_config = True
config.warn_missing_source = False
# Tables extracted from the DOL that need typed initializers (see tools/typed_table.py)
TYPED_TABLES = {
    "os/HankakuToCode": "H",
    "os/Zenkaku2Code": "H",
    "vi/gammaSet": "6H7Bx7H",
    "vi/timing": "Bx5H4B4HHH4BHBxH",
    "vi/taps": "H",
    "ax/__AXCompressorTable": "H",
    "ax/axDspSlave": "H",
    "axfx/__SinTableFixedPoint": "i",
    "axfx/__SrcTab12khz": "f",
    "enc/enc_tbl_jp_mbtowc": "H",
    "enc/enc_offset_jp": "H",
    "enc/enc_tbl_cn_mbtowc": "H",
    "enc/enc_offset_cn": "H",
    "enc/enc_tbl_cnex_mbtowc": "H",
    "enc/enc_tbl_kr_mbtowc1": "H",
    "enc/enc_tbl_kr_mbtowc2": "H",
    "enc/enc_offset_kr1": "H",
    "enc/enc_offset_kr2": "H",
    "enc/enc_tbl_uhc_mbtowc": "H",
    "enc/enc_offset_uhc": "H",
    "enc/latin1_unicode_array": "H",
    "enc/latin2_unicode_array": "H",
    "enc/latin3_unicode_array": "H",
    "enc/greek_unicode_array": "H",
    "enc/latin6_unicode_array": "H",
    "enc/latin9_unicode_array": "H",
    "enc/win1250_unicode_array": "H",
    "enc/win1253_unicode_array": "H",
    "enc/macroman_unicode_array": "H",
    "enc/macgreek_unicode_array": "H",
    "enc/macce_unicode_array": "H",
    "enc/ibm850_unicode_array": "H",
    "enc/ibm852_unicode_array": "H",
    "enc/unicode_latin1_array": "HBB",
    "enc/unicode_latin2_array": "HBB",
    "enc/unicode_latin3_array": "HBB",
    "enc/unicode_greek_array": "HBB",
    "enc/unicode_latin6_array": "HBB",
    "enc/unicode_latin9_array": "HBB",
    "enc/unicode_win1252_array": "HBB",
}
assets_path = config.out_path() / "include" / "assets" / "revolution"
config.custom_build_rules = [
    {
        "name": "typed_table",
        "command": "$python tools/typed_table.py $layout $table $out",
        "description": "TABLE $out",
        "restat": True,
    }
]
config.custom_build_steps = {
    "pre-compile": [
        {
            "rule": "typed_table",
            "inputs": config.out_path() / "config.json",
            "implicit": Path("tools/typed_table.py"),
            "outputs": assets_path / f"{name}.typed.inc",
            "variables": {"layout": layout, "table": str(assets_path / f"{name}.inc")},
        }
        for name, layout in TYPED_TABLES.items()
    ]
}

config.libs = [
    {
        "lib": "Runtime.PPCEABI.H",
        "mw_version": config.linker_version,
        "cflags": cflags_runtime,
        "progress_category": "sdk",  # str | List[str]
        "objects": [
            Object(Matching, "Runtime.PPCEABI.H/__mem.c"),
            Object(Matching, "Runtime.PPCEABI.H/__va_arg.c"),
            Object(Matching, "Runtime.PPCEABI.H/ptmf.c"),
            Object(Matching, "Runtime.PPCEABI.H/new_handler.cpp"),
            Object(Matching, "Runtime.PPCEABI.H/NMWException.cpp", extra_cflags=["-Cpp_exceptions on"]),
            Object(Matching, "Runtime.PPCEABI.H/MWRTTI.cpp", extra_cflags=["-Cpp_exceptions on", "-RTTI on"]),
            Object(Matching, "Runtime.PPCEABI.H/runtime.c"),
            Object(Matching, "Runtime.PPCEABI.H/Gecko_ExceptionPPC.cpp", extra_cflags=["-Cpp_exceptions on", "-RTTI on"]),
            Object(Matching, "Runtime.PPCEABI.H/global_destructor_chain.c"),
            Object(Matching, "Runtime.PPCEABI.H/__init_cpp_exceptions.cpp"),
        ],
    },
    {
        "lib": "MSL_C.PPCEABI.H",
        "mw_version": "Wii/1.1",
        "cflags": cflags_msl,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "MSL_C/math/e_asin.c"),
            Object(Matching, "MSL_C/math/e_atan2.c"),
            Object(Matching, "MSL_C/math/e_exp.c"),
            Object(Matching, "MSL_C/math/e_fmod.c"),
            Object(Matching, "MSL_C/math/e_log.c"),
            Object(Matching, "MSL_C/math/e_log10.c"),
            Object(Matching, "MSL_C/math/e_pow.c"),
            Object(Matching, "MSL_C/math/e_rem_pio2.c"),
            Object(Matching, "MSL_C/math/e_sqrt.c"),
            Object(Matching, "MSL_C/math/k_cos.c"),
            Object(Matching, "MSL_C/math/k_rem_pio2.c"),
            Object(Matching, "MSL_C/math/k_sin.c"),
            Object(Matching, "MSL_C/math/k_tan.c"),
            Object(Matching, "MSL_C/math/s_atan.c"),
            Object(Matching, "MSL_C/math/s_ceil.c"),
            Object(Matching, "MSL_C/math/s_copysign.c"),
            Object(Matching, "MSL_C/math/s_cos.c"),
            Object(Matching, "MSL_C/math/s_floor.c"),
            Object(Matching, "MSL_C/math/s_frexp.c"),
            Object(Matching, "MSL_C/math/s_ldexp.c"),
            Object(Matching, "MSL_C/math/s_modf.c"),
            Object(Matching, "MSL_C/math/s_sin.c"),
            Object(Matching, "MSL_C/math/s_tan.c"),
            Object(Matching, "MSL_C/math/w_asin.c"),
            Object(Matching, "MSL_C/math/w_atan2.c"),
            Object(Matching, "MSL_C/math/w_exp.c"),
            Object(Matching, "MSL_C/math/w_fmod.c"),
            Object(Matching, "MSL_C/math/w_log.c"),
            Object(Matching, "MSL_C/math/w_log10.c"),
            Object(Matching, "MSL_C/math/w_pow.c"),
            Object(Matching, "MSL_C/math/w_sqrt.c"),
            Object(Matching, "MSL_C/math_api.c"),
            Object(Matching, "MSL_C/math_sun.c"),
            Object(Matching, "MSL_C/arith.c"),
            Object(Matching, "MSL_C/buffer_io.c"),
            Object(Matching, "MSL_C/direct_io.c"),
            Object(Matching, "MSL_C/file_io.c"),
            Object(Matching, "MSL_C/strnicmp.c"),
            Object(Matching, "MSL_C/FILE_POS.c"),
            Object(Matching, "MSL_C/mbstring.c"),
            Object(Matching, "MSL_C/mem.c"),
            Object(Matching, "MSL_C/mem_funcs.c"),
            Object(Matching, "MSL_C/misc_io.c"),
            Object(Matching, "MSL_C/rand.c"),
            Object(Matching, "MSL_C/signal.c"),
            Object(Matching, "MSL_C/string.c"),
            Object(Matching, "MSL_C/wmem.c"),
            Object(Matching, "MSL_C/wstring.c"),
            Object(Matching, "MSL_C/wchar_io.c"),
            Object(Matching, "MSL_C/uart_console_io_gcn.c"),
            Object(Matching, "MSL_C/abort_exit_ppc_eabi.c"),
            Object(Matching, "MSL_C/extras.c"),
            Object(Matching, "MSL_C/wide_decimal.c"),
            Object(Matching, "MSL_C/ansi_files.c"),
            Object(Matching, "MSL_C/scanf.c"),
            Object(Matching, "MSL_C/wscanf.c"),
            Object(Matching, "MSL_C/alloc.c"),
            Object(Matching, "MSL_C/ansi_fp.c"),
            Object(Matching, "MSL_C/strtold.c"),
            Object(Matching, "MSL_C/strtoul.c"),
            Object(Matching, "MSL_C/wstrtold.c"),
            Object(Matching, "MSL_C/wcstoul.c"),
            Object(Matching, "MSL_C/errno.c"),
            Object(Matching, "MSL_C/ctype_data.c"),
            Object(Matching, "MSL_C/locale.c"),
            Object(Matching, "MSL_C/floating_constants.c"),
            Object(Matching, "MSL_C/wide_ctype_data.c"),
            # The units of the C library
        ],
    },
    {
        "lib": "TMC_JPEG",
        "mw_version": "Wii/1.0",
        "cflags": cflags_tmcjpeg,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "revolution/tmcjpeg/TMCJpeg.c"),
            Object(Matching, "revolution/tmcjpeg/JpegBlock.c"),
            Object(Matching, "revolution/tmcjpeg/JpegEncoder.c"),
            Object(Matching, "revolution/tmcjpeg/JpegHuffman.c"),
            Object(Matching, "revolution/tmcjpeg/JpegQuant.c"),
            Object(Matching, "revolution/tmcjpeg/JpegStream.c"),
            Object(Matching, "revolution/tmcjpeg/JpegReadRGBA8.c"),
            Object(Matching, "revolution/tmcjpeg/JpegReadRGB565.c"),
            # The units of the JPEG encoder
        ],
    },
    {
        "lib": "NDEV",
        "mw_version": "GC/3.0a3",
        "cflags": cflags_rvl_sdk,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "revolution/ndev/NdevComm.c"),
            Object(Matching, "revolution/ndev/NdevExi.c"),
            # The units of the development hardware
        ],
    },
    {
        "lib": "MSL_CPP",
        "mw_version": "Wii/1.1",
        "cflags": cflags_msl,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "MSL_CPP/msl_thread.cpp", extra_cflags=["-Cpp_exceptions on"]),
            # The units of the C++ library
        ],
    },
    {
        "lib": "MetroTRK",
        "mw_version": "Wii/1.0",
        "cflags": cflags_trk,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "MetroTRK/trap.c"),
            Object(Matching, "MetroTRK/gdev.c", extra_cflags=trk_small),
            Object(Matching, "MetroTRK/lock.c"),
            Object(Matching, "MetroTRK/ring.c"),
            Object(Matching, "MetroTRK/flush_cache.c"),
            Object(Matching, "MetroTRK/main.c", extra_cflags=trk_small),
            Object(Matching, "MetroTRK/main_loop.c", extra_cflags=trk_small),
            Object(Matching, "MetroTRK/memory.c"),
            Object(Matching, "MetroTRK/dispatch.c"),
            Object(Matching, "MetroTRK/dolphin_trk.c", extra_cflags=[*trk_small, "-sdata2 8"]),
            Object(Matching, "MetroTRK/dolphin_trk_glue.c", extra_cflags=[*trk_small, "-sdata2 8", *trk_pool]),
            Object(Matching, "MetroTRK/notify.c"),
            Object(Matching, "MetroTRK/event.c", extra_cflags=trk_pool),
            Object(Matching, "MetroTRK/init.c", extra_cflags=[*trk_small, *trk_pool]),
            Object(Matching, "MetroTRK/serial.c", extra_cflags=[*trk_small, *trk_pool]),
            Object(Matching, "MetroTRK/text.c", extra_cflags=[*trk_small, *trk_pool]),
            Object(Matching, "MetroTRK/support.c", extra_cflags=[*trk_small, *trk_pool]),
            Object(Matching, "MetroTRK/continue.c", extra_cflags=[*trk_small, *trk_pool]),
            Object(Matching, "MetroTRK/registers.c", extra_cflags=[*trk_small, *trk_pool]),
            Object(Matching, "MetroTRK/send.c", extra_cflags=[*trk_small, *trk_pool]),
            Object(Matching, "MetroTRK/buffer.c", extra_cflags=[*trk_small, *trk_pool]),
            Object(Matching, "MetroTRK/commands.c", extra_cflags=[*trk_small, *trk_pool]),
            Object(Matching, "MetroTRK/console.c", extra_cflags=trk_small),
            Object(Matching, "MetroTRK/target.c", extra_cflags=trk_small, mw_version="Wii/1.0a"),
            Object(Matching, "MetroTRK/options.c", extra_cflags=trk_small),
            Object(Matching, "MetroTRK/vectors.s"),
            # The units of the debugger
        ],
    },
    {
        "lib": "MSL_C.Printf",
        "mw_version": "Wii/1.1",
        "cflags": [*cflags_base, "-fp_contract off", "-ipa file"],
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "MSL_C/printf.c"),
            Object(Matching, "MSL_C/wprintf.c"),
            # The units that format text
        ],
    },
    {
        "lib": "game",
        "mw_version": "Wii/1.1",
        "cflags": cflags_game,
        "progress_category": "game",
        "objects": [
            Object(Matching, "game/input/BController.cpp"),
            Object(NonMatching, "game/world/BModelObj.cpp"),
            Object(Matching, "game/world/BWorld.cpp"),
            Object(Matching, "game/world/BWorldCamera.cpp"),
            Object(Matching, "game/world/BWorldLightSet.cpp"),
            Object(Matching, "game/world/BWorldObj.cpp"),
            Object(NonMatching, "game/session/CBattleRoyalBox.cpp"),
            Object(Matching, "game/ui/CBattleRoyalDisplay.cpp"),
            Object(Matching, "game/toys/CBossPii.cpp"),
            Object(Matching, "game/ui/CColorBtnTagProc.cpp"),
            Object(Matching, "game/ui/CColorConst.cpp"),
            Object(Matching, "game/ui/CComboDisplay.cpp"),
            Object(Matching, "game/input/CControllerClassic.cpp"),
            Object(Matching, "game/input/CControllerComposition.cpp"),
            Object(Matching, "game/input/CControllerGCPad.cpp"),
            Object(Matching, "game/input/CControllerNunchaku.cpp"),
            Object(Matching, "game/input/CControllerWiiRemote.cpp"),
            Object(Matching, "game/ui/CDisconMsg.cpp"),
            Object(Matching, "game/ui/CDisplayPhaseCtrl.cpp"),
            Object(NonMatching, "game/world/CDividedGround.cpp"),
            Object(Matching, "game/ui/CDlgCollection.cpp"),
            Object(NonMatching, "game/ui/CDlgInfo.cpp"),
            Object(NonMatching, "game/ui/CDlgMsgWin.cpp"),
            Object(Matching, "game/ui/CDlgPiiList.cpp"),
            Object(NonMatching, "game/ui/CDlgPiiSelector.cpp"),
            Object(Matching, "game/toys/CDropPii.cpp"),
            Object(NonMatching, "game/graphics/CEffect.cpp"),
            Object(Matching, "game/ui/CEnemyInfo.cpp"),
            Object(Matching, "game/toys/CEnemyPii.cpp"),
            Object(Matching, "game/world/CFacility.cpp"),
            Object(Matching, "game/session/CGameEnding.cpp"),
            Object(Matching, "game/world/CGameMap.cpp"),
            Object(Matching, "game/session/CGameResult.cpp"),
            Object(Matching, "game/session/CGameSession.cpp"),
            Object(Matching, "game/world/CGameStage.cpp"),
            Object(Matching, "game/graphics/CGloballyReusableTexBuf.cpp"),
            Object(Matching, "game/ui/CHPBar.cpp"),
            Object(Matching, "game/ui/CIconCollection.cpp"),
            Object(Matching, "game/world/CItem.cpp"),
            Object(Matching, "game/ui/CLayoutManager.cpp"),
            Object(NonMatching, "game/ui/CMiniMap.cpp"),
            Object(Matching, "game/ui/CMiniMapMarker.cpp"),
            Object(Matching, "game/ui/CMoneyLifeDisplay.cpp"),
            Object(NonMatching, "game/ui/CMsgBalloon.cpp"),
            Object(Matching, "game/ui/CMultiRanking.cpp"),
            Object(Matching, "game/ui/CNoticeDisplay.cpp"),
            Object(Matching, "game/world/CNullObj.cpp"),
            Object(Matching, "game/ui/CNumericInput.cpp"),
            Object(Matching, "game/ui/CPauseMenu.cpp"),
            Object(Matching, "game/toys/CPii.cpp"),
            Object(NonMatching, "game/toys/CPiiBox.cpp"),
            Object(NonMatching, "game/toys/CPiiCollectionBox.cpp"),
            Object(Matching, "game/ui/CPiiInfoWorldObjStat.cpp"),
            Object(Matching, "game/toys/CPiiListFilterSort.cpp"),
            Object(Matching, "game/toys/CPiiPersonalData.cpp"),
            Object(NonMatching, "game/toys/COyaInfo.cpp"),
            Object(NonMatching, "game/toys/PiiPropData.cpp"),
            Object(NonMatching, "game/toys/CPiiTex.cpp"),
            Object(NonMatching, "game/session/CPlayer.cpp"),
            Object(NonMatching, "game/toys/CPlayerPii.cpp"),
            Object(Matching, "game/graphics/CPostEffect.cpp"),
            Object(NonMatching, "game/script/CPpuEngine.cpp"),
            Object(Matching, "game/script/CPpuEnv.cpp"),
            Object(NonMatching, "game/io/CRemoteMemory.cpp"),
            Object(NonMatching, "game/io/CSaveManager.cpp"),
            Object(Matching, "game/world/CShadowCamera.cpp"),
            Object(Matching, "game/world/CSimpleGround.cpp"),
            Object(NonMatching, "game/script/CValueTable.cpp"),
            Object(Matching, "game/script/CPpuRegister.cpp"),
            Object(Matching, "game/world/CStageCamera.cpp"),
            Object(Matching, "game/io/CStatistic.cpp"),
            Object(Matching, "game/ui/CStrapReminder.cpp"),
            Object(Matching, "game/ui/CTextWorldObjStat.cpp"),
            Object(Matching, "game/session/CTitleSession.cpp"),
            Object(NonMatching, "game/ui/CTutorialMsg.cpp"),
            Object(Matching, "game/ui/CUIMenuSoundCallback.cpp"),
            Object(Matching, "game/ui/CUIPiiListItem.cpp"),
            Object(Matching, "game/ui/CUIPiiSpec.cpp"),
            Object(Matching, "game/ui/CUIPlayerID.cpp"),
            Object(Matching, "game/ui/CUIStar.cpp"),
            Object(Matching, "game/ui/CUIType.cpp"),
            Object(Matching, "game/world/CWarpZone.cpp"),
            Object(Matching, "game/toys/CWaza.cpp"),
            Object(Matching, "game/ui/CWorldObjStatDisplay.cpp"),
            Object(Matching, "game/input/Controllers.cpp"),
            Object(Matching, "game/input/RumblePatterns.cpp"),
            Object(Matching, "game/input/pad.cpp"),
            Object(Matching, "game/io/l10n_files.cpp"),
            Object(NonMatching, "game/core/main.cpp"),
            Object(NonMatching, "game/script/ScriptCamera.cpp"),
            Object(Matching, "game/script/ScriptCameraMotion.cpp"),
            Object(Matching, "game/script/ScriptEffect.cpp"),
            Object(Matching, "game/script/ScriptGame.cpp"),
            Object(Matching, "game/script/ScriptItem.cpp"),
            Object(Matching, "game/script/ScriptMessages.cpp"),
            Object(Matching, "game/script/ScriptLayout.cpp", extra_cflags=["-dialect c99"]),
            Object(Matching, "game/script/ScriptLightMotion.cpp"),
            Object(Matching, "game/script/ScriptUtilities.cpp"),
            Object(Matching, "game/script/ScriptModel.cpp"),
            Object(Matching, "game/script/ScriptNullMotion.cpp"),
            Object(NonMatching, "game/script/ScriptWorldObj.cpp"),
            Object(Matching, "game/script/ScriptMotion.cpp"),
            Object(Matching, "game/script/ScriptInput.cpp"),
            Object(NonMatching, "game/script/ScriptPii.cpp"),
            Object(Matching, "game/script/ScriptPiiMotion.cpp"),
            Object(Matching, "game/script/ScriptPiiPropData.cpp"),
            Object(Matching, "game/script/ScriptPiiManagement.cpp"),
            Object(Matching, "game/script/ScriptPiiStats.cpp"),
            Object(Matching, "game/script/ScriptPiiProperties.cpp"),
            Object(Matching, "game/script/ScriptAudio.cpp"),
            Object(Matching, "game/script/ScriptWorld.cpp"),
            Object(NonMatching, "game/io/SaveData.cpp"),
            Object(Matching, "game/io/PhotoSave.cpp"),
            Object(NonMatching, "game/script/NPpuVM.cpp"),
            Object(Matching, "game/script/NPpuLibrary.cpp"),
            Object(Matching, "game/core/luckyhelper.cpp"),
            Object(Matching, "game/core/MainLoop.cpp"),
            Object(Matching, "game/core/Random.cpp"),
            Object(Matching, "game/core/CFiber.cpp"),
            Object(Matching, "game/io/CFileData.cpp"),
            Object(Matching, "game/io/CPath.cpp"),
            Object(Matching, "game/core/VideoClock.cpp"),
            Object(Matching, "game/io/SdCard.cpp"),
            Object(Matching, "game/io/Nand.cpp"),
            Object(Matching, "game/core/Memory.cpp"),
            Object(Matching, "game/core/OperatorNew.cpp"),
            Object(Matching, "game/core/resetmgr.cpp"),
            Object(Matching, "game/core/Easing.cpp"),
            Object(Matching, "game/graphics/RenderUtilities.cpp"),
            Object(Matching, "game/graphics/COffScreenTexture.cpp"),
            Object(Matching, "game/graphics/Draw2D.cpp"),
            Object(Matching, "game/graphics/Display.cpp"),
            Object(Matching, "game/graphics/ScnMdlSimpleData.cpp"),
            Object(Matching, "game/graphics/NodeAim.cpp"),
            Object(Matching, "game/graphics/CModel.cpp"),
            Object(Matching, "game/ui/BUI.cpp"),
            Object(Matching, "game/ui/CUIManager.cpp"),
            Object(Matching, "game/ui/BUILayout.cpp"),
            Object(NonMatching, "game/ui/CLayout.cpp"),
            Object(NonMatching, "game/ui/CUIList.cpp"),
            Object(Matching, "game/ui/CUIMenu.cpp"),
            Object(Matching, "game/ui/PaneRect.cpp"),
            Object(Matching, "game/ui/errmsg.cpp"),
            Object(Matching, "game/ui/homebutton.cpp"),
            Object(Matching, "game/text/TextLayout.cpp"),
            Object(Matching, "game/world/CBSPTree.cpp"),
            Object(Matching, "game/audio/sound.cpp"),
            Object(Matching, "game/audio/BSoundSource.cpp"),
            Object(Matching, "game/text/CMsgRes.cpp"),
            Object(Matching, "game/text/Message.cpp"),
            Object(Matching, "game/text/Locale.cpp"),
            Object(Matching, "game/text/ArgumentFormatter.cpp"),
            Object(Matching, "game/text/Format.cpp"),
            Object(Matching, "game/animation/AnmObjChrGroup.cpp"),
            Object(Matching, "game/animation/AnmObjChrOverride.cpp"),
            Object(Matching, "game/animation/AnmObjChrRootScale.cpp"),
            Object(Matching, "game/text/CArchiveFontWithBuf.cpp"),
            Object(Matching, "game/text/CResFont.cpp"),
            Object(Matching, "game/text/CRomFont.cpp"),
            Object(Matching, "game/text/EncodingConverter.cpp"),
            Object(Matching, "game/toys/PiiSpeciesData.cpp"),
            Object(Matching, "game/core/GameUtil.cpp"),
            Object(Matching, "game/io/DCIM.cpp"),
            Object(Matching, "game/text/Font.cpp"),
        ],
    },
    RevolutionLib(
        "base",
        [
            Object(Matching, "revolution/base/PPCArch.c"),
        ],
    ),
    RevolutionLib(
        "os",
        [
            Object(Matching, "revolution/os/OSAlloc.c"),
            Object(Matching, "revolution/os/OSArena.c"),
            Object(Matching, "revolution/os/OSLink.c"),
            Object(Matching, "revolution/os/OSMessage.c"),
            Object(Matching, "revolution/os/OSMutex.c"),
            Object(Matching, "revolution/os/OSReboot.c"),
            Object(Matching, "revolution/os/OSSemaphore.c"),
            Object(Matching, "revolution/os/OSSync.c"),
            Object(Matching, "revolution/os/OSIpc.c"),
            Object(Matching, "revolution/os/OSCrc.c"),
            Object(Matching, "revolution/os/OSTime.c"),
            Object(Matching, "revolution/os/__ppc_eabi_init.c"),
            Object(Matching, "revolution/os/OSStateFlags.c"),
            Object(Matching, "revolution/os/OSNandbootInfo.c"),
            Object(Matching, "revolution/os/OSInterrupt.c"),
            Object(Matching, "revolution/os/OSAlarm.c"),
            Object(Matching, "revolution/os/OSCache.c"),
            Object(Matching, "revolution/os/OSContext.c"),
            Object(Matching, "revolution/os/OSError.c"),
            Object(Matching, "revolution/os/OSMemory.c"),
            Object(Matching, "revolution/os/OSAudioSystem.c"),
            Object(Matching, "revolution/os/OSThread.c"),
            Object(Matching, "revolution/os/OSReset.c"),
            Object(Matching, "revolution/os/OSRtc.c"),
            Object(Matching, "revolution/os/OSStateTM.c"),
            Object(Matching, "revolution/os/OSUtf.c"),
            Object(Matching, "revolution/os/OSNet.c"),
            Object(Matching, "revolution/os/OSPlayRecord.c"),
            Object(Matching, "revolution/os/OSPlayTime.c"),
            Object(Matching, "revolution/os/__start.c"),
            Object(Matching, "revolution/os/OS.c"),
            Object(Matching, "revolution/os/OSExec.c"),
            Object(Matching, "revolution/os/OSFatal.c"),
            Object(Matching, "revolution/os/OSFont.c"),
            Object(Matching, "revolution/os/OSLaunch.c"),
        ],
    ),
    RevolutionLib(
        "exi",
        [
            Object(Matching, "revolution/exi/EXIBios.c", cflags=cflags_rvl_exi),
            Object(Matching, "revolution/exi/EXIConfig.c", cflags=cflags_rvl_exi),
            Object(Matching, "revolution/exi/EXIUart.c"),
            Object(Matching, "revolution/exi/EXICommon.c"),
        ],
    ),
    RevolutionLib(
        "si",
        [
            Object(Matching, "revolution/si/SIBios.c"),
            Object(Matching, "revolution/si/SISamplingRate.c"),
        ],
    ),
    RevolutionLib(
        "sc",
        [
            Object(Matching, "revolution/sc/scsystem.c"),
            Object(Matching, "revolution/sc/scapi.c"),
            Object(Matching, "revolution/sc/scapi_prdinfo.c"),
        ],
    ),
    RevolutionLib(
        "nand",
        [
            Object(Matching, "revolution/nand/nand.c"),
            Object(Matching, "revolution/nand/NANDOpenClose.c"),
            Object(Matching, "revolution/nand/NANDCore.c"),
            Object(Matching, "revolution/nand/NANDSecret.c"),
            Object(Matching, "revolution/nand/NANDCheck.c"),
            Object(Matching, "revolution/nand/NANDLogging.c"),
        ],
    ),
    RevolutionLib(
        "dvd",
        [
            Object(Matching, "revolution/dvd/dvdfs.c"),
            Object(Matching, "revolution/dvd/dvd.c"),
            Object(Matching, "revolution/dvd/dvdqueue.c"),
            Object(Matching, "revolution/dvd/dvderror.c"),
            Object(Matching, "revolution/dvd/dvdidutils.c"),
            Object(Matching, "revolution/dvd/dvdFatal.c"),
            Object(Matching, "revolution/dvd/dvdDeviceError.c"),
            Object(Matching, "revolution/dvd/dvd_broadway.c"),
        ],
    ),
    RevolutionLib(
        "esp",
        [
            Object(Matching, "revolution/esp/esp.c"),
        ],
    ),
    RevolutionLib(
        "ipc",
        [
            Object(Matching, "revolution/ipc/ipcMain.c"),
            Object(Matching, "revolution/ipc/ipcclt.c"),
            Object(Matching, "revolution/ipc/memory.c"),
            Object(Matching, "revolution/ipc/ipcProfile.c"),
        ],
    ),
    RevolutionLib(
        "fs",
        [
            Object(Matching, "revolution/fs/fs.c"),
        ],
    ),
    RevolutionLib(
        "vi",
        [
            Object(Matching, "revolution/vi/vi.c"),
            Object(Matching, "revolution/vi/i2c.c"),
            Object(Matching, "revolution/vi/vi3in1.c"),
        ],
    ),
    RevolutionLib(
        "mtx",
        [
            Object(Matching, "revolution/mtx/mtx.c"),
            Object(Matching, "revolution/mtx/mtxvec.c"),
            Object(Matching, "revolution/mtx/mtx44.c"),
            Object(Matching, "revolution/mtx/vec.c"),
        ],
    ),
    RevolutionLib(
        "gx",
        [
            Object(Matching, "revolution/gx/GXInit.c"),
            Object(Matching, "revolution/gx/GXFifo.c"),
            Object(Matching, "revolution/gx/GXAttr.c"),
            Object(Matching, "revolution/gx/GXRenderModeData.c"),
            Object(Matching, "revolution/gx/GXMisc.c"),
            Object(Matching, "revolution/gx/GXGeometry.c"),
            Object(Matching, "revolution/gx/GXFrameBuf.c"),
            Object(Matching, "revolution/gx/GXLight.c"),
            Object(Matching, "revolution/gx/GXTexture.c"),
            Object(Matching, "revolution/gx/GXBump.c"),
            Object(Matching, "revolution/gx/GXTev.c"),
            Object(Matching, "revolution/gx/GXPixel.c"),
            Object(Matching, "revolution/gx/GXDisplayList.c"),
            Object(Matching, "revolution/gx/GXTransform.c"),
            Object(Matching, "revolution/gx/GXPerf.c"),
        ],
    ),
    RevolutionLib(
        "ai",
        [
            Object(Matching, "revolution/ai/ai.c"),
        ],
    ),
    RevolutionLib(
        "dsp",
        [
            Object(Matching, "revolution/dsp/dsp.c"),
            Object(Matching, "revolution/dsp/dsp_debug.c"),
            Object(Matching, "revolution/dsp/dsp_task.c"),
        ],
    ),
    RevolutionLib(
        "ax",
        [
            Object(Matching, "revolution/ax/AX.c"),
            Object(Matching, "revolution/ax/AXDSPConfig.c"),
            Object(Matching, "revolution/ax/AXAlloc.c"),
            Object(Matching, "revolution/ax/AXAux.c"),
            Object(Matching, "revolution/ax/AXCL.c"),
            Object(Matching, "revolution/ax/AXOut.c"),
            Object(Matching, "revolution/ax/AXSPB.c"),
            Object(Matching, "revolution/ax/AXVPB.c"),
            Object(Matching, "revolution/ax/AXCompressorTable.c"),
            Object(Matching, "revolution/ax/AXDSPCode.c"),
            Object(Matching, "revolution/ax/AXProf.c"),
        ],
    ),
    RevolutionLib(
        "axfx",
        [
            Object(Matching, "revolution/axfx/AXFXReverbHi.c"),
            Object(Matching, "revolution/axfx/AXFXReverbHiExp.c"),
            Object(Matching, "revolution/axfx/AXFXDelayExp.c"),
            Object(Matching, "revolution/axfx/AXFXReverbStdExp.c"),
            Object(Matching, "revolution/axfx/AXFXChorusExp.c"),
            Object(Matching, "revolution/axfx/AXFXLfoTable.c"),
            Object(Matching, "revolution/axfx/AXFXSrcCoef.c"),
            Object(Matching, "revolution/axfx/AXFXHooks.c"),
        ],
    ),
    RevolutionLib(
        "mem",
        [
            Object(Matching, "revolution/mem/mem_heapCommon.c"),
            Object(Matching, "revolution/mem/mem_expHeap.c"),
            Object(Matching, "revolution/mem/mem_frameHeap.c"),
            Object(Matching, "revolution/mem/mem_allocator.c"),
            Object(Matching, "revolution/mem/mem_list.c"),
        ],
    ),
    RevolutionLib(
        "cx",
        [
            Object(Matching, "revolution/cx/CXStreamingUncompression.c"),
            Object(Matching, "revolution/cx/CXUncompression.c"),
            Object(Matching, "revolution/cx/CXSecureUncompression.c"),
        ],
    ),
    RevolutionLib(
        "enc",
        [
            Object(Matching, "revolution/enc/encutility.c"),
            Object(Matching, "revolution/enc/encunicode.c"),
            Object(Matching, "revolution/enc/encjapanese.c"),
            Object(Matching, "revolution/enc/enclatin.c"),
            Object(Matching, "revolution/enc/encconvert.c"),
            Object(Matching, "revolution/enc/encchinese.c"),
            Object(Matching, "revolution/enc/enckorean.c"),
        ],
    ),
    RevolutionLib(
        "wenc",
        [
            Object(Matching, "revolution/wenc/wenc.c", mw_version="GC/3.0a5.2", extra_cflags=["-func_align 4"]),
        ],
    ),
    {
        "lib": "hbm",
        "mw_version": "Wii/1.0a",
        "cflags": cflags_hbm,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "revolution/hbm/HBMFrameController.cpp"),
            Object(Matching, "revolution/hbm/HBMAnmController.cpp"),
            Object(Matching, "revolution/hbm/HBMGUIManager.cpp"),
            Object(Matching, "revolution/hbm/HBMController.cpp"),
            Object(Matching, "revolution/hbm/HBMRemoteSpk.cpp"),
            Object(Matching, "revolution/hbm/HBMAxSound.cpp"),
            Object(Matching, "revolution/hbm/HBMCommon.cpp"),
            Object(Matching, "revolution/hbm/HBMBase.cpp"),
            Object(Matching, "nw4hbm/lyt/Animation.cpp"),
            Object(Matching, "nw4hbm/lyt/ArcResourceAccessor.cpp"),
            Object(Matching, "nw4hbm/lyt/Bounding.cpp"),
            Object(Matching, "nw4hbm/lyt/Common.cpp"),
            Object(Matching, "nw4hbm/lyt/DrawInfo.cpp"),
            Object(Matching, "nw4hbm/lyt/Group.cpp"),
            Object(Matching, "nw4hbm/lyt/Layout.cpp"),
            Object(Matching, "nw4hbm/lyt/Material.cpp"),
            Object(Matching, "nw4hbm/lyt/Pane.cpp"),
            Object(Matching, "nw4hbm/lyt/Picture.cpp"),
            Object(Matching, "nw4hbm/lyt/ResourceAccessor.cpp"),
            Object(Matching, "nw4hbm/lyt/TextBox.cpp"),
            Object(Matching, "nw4hbm/lyt/Window.cpp"),
            Object(Matching, "nw4hbm/math/Triangular.cpp"),
            Object(Matching, "nw4hbm/ut/BinaryFile.cpp"),
            Object(Matching, "nw4hbm/ut/CharStrmReader.cpp"),
            Object(Matching, "nw4hbm/ut/CharWriter.cpp"),
            Object(Matching, "nw4hbm/ut/Font.cpp"),
            Object(Matching, "nw4hbm/ut/LinkList.cpp"),
            Object(Matching, "nw4hbm/ut/List.cpp"),
            Object(Matching, "nw4hbm/ut/ResFont.cpp"),
            Object(Matching, "nw4hbm/ut/ResFontBase.cpp"),
            Object(Matching, "nw4hbm/ut/TagProcessorBase.cpp"),
            Object(Matching, "nw4hbm/ut/TextWriterBase.cpp"),
            Object(Matching, "revolution/hbm/mix.c"),
            Object(Matching, "revolution/hbm/syn.c"),
            Object(Matching, "revolution/hbm/synctrl.c"),
            Object(Matching, "revolution/hbm/synenv.c"),
            Object(Matching, "revolution/hbm/synmix.c"),
            Object(Matching, "revolution/hbm/synpitch.c"),
            Object(Matching, "revolution/hbm/synsample.c"),
            Object(Matching, "revolution/hbm/synvoice.c"),
            Object(Matching, "revolution/hbm/seq.c"),
        ],
    },
    RevolutionLib(
        "cnt",
        [
            Object(Matching, "revolution/cnt/cnt.c"),
        ],
    ),
    {
        "lib": "nw4r",
        "mw_version": "Wii/1.1",
        "cflags": cflags_nw4r,
        "progress_category": "sdk",
        "objects": [
            Object(Matching, "nw4r/ut/List.cpp"),
            Object(Matching, "nw4r/ut/LinkList.cpp"),
            Object(Matching, "nw4r/ut/BinaryFile.cpp"),
            Object(Matching, "nw4r/ut/CharStrmReader.cpp"),
            Object(Matching, "nw4r/ut/Font.cpp"),
            Object(Matching, "nw4r/ut/RomFont.cpp"),
            Object(Matching, "nw4r/ut/ResFontBase.cpp"),
            Object(Matching, "nw4r/ut/ResFont.cpp"),
            Object(Matching, "nw4r/ut/ArchiveFontBase.cpp"),
            Object(Matching, "nw4r/ut/ArchiveFont.cpp"),
            Object(Matching, "nw4r/ut/PairFont.cpp"),
            Object(Matching, "nw4r/ut/IOStream.cpp"),
            Object(Matching, "nw4r/ut/FileStream.cpp"),
            Object(Matching, "nw4r/ut/DvdFileStream.cpp"),
            Object(Matching, "nw4r/ut/NandFileStream.cpp"),
            Object(Matching, "nw4r/ut/TagProcessorBase.cpp"),
            Object(Matching, "nw4r/ut/CharWriter.cpp"),
            Object(Matching, "nw4r/ut/TextWriterBase.cpp"),
            Object(Matching, "nw4r/db/DbgPrintBase.cpp"),
            Object(Matching, "nw4r/lyt/Init.cpp"),
            Object(Matching, "nw4r/lyt/TexMap.cpp"),
            Object(Matching, "nw4r/lyt/DrawInfo.cpp"),
            Object(Matching, "nw4r/lyt/ResourceAccessor.cpp"),
            Object(Matching, "nw4r/lyt/ArcResourceAccessor.cpp"),
            Object(Matching, "nw4r/lyt/Pane.cpp"),
            Object(Matching, "nw4r/lyt/Group.cpp"),
            Object(Matching, "nw4r/lyt/Layout.cpp"),
            Object(Matching, "nw4r/lyt/Picture.cpp"),
            Object(Matching, "nw4r/lyt/TextBox.cpp"),
            Object(Matching, "nw4r/lyt/Window.cpp"),
            Object(Matching, "nw4r/lyt/Bounding.cpp"),
            Object(Matching, "nw4r/lyt/Material.cpp"),
            Object(Matching, "nw4r/lyt/Animation.cpp"),
            Object(Matching, "nw4r/lyt/Common.cpp"),
            Object(Matching, "nw4r/lyt/Util.cpp"),
            Object(Matching, "nw4r/math/Arithmetic.cpp"),
            Object(Matching, "nw4r/math/Triangular.cpp"),
            Object(Matching, "nw4r/math/Types.cpp"),
            Object(Matching, "nw4r/math/Geometry.cpp"),
            Object(Matching, "nw4r/ef/draworder.cpp"),
            Object(Matching, "nw4r/ef/emitterform.cpp"),
            Object(Matching, "nw4r/ef/emform.cpp"),
            Object(Matching, "nw4r/ef/point.cpp"),
            Object(Matching, "nw4r/ef/line.cpp"),
            Object(Matching, "nw4r/ef/disc.cpp"),
            Object(Matching, "nw4r/ef/sphere.cpp"),
            Object(Matching, "nw4r/ef/cylinder.cpp"),
            Object(Matching, "nw4r/ef/torus.cpp"),
            Object(Matching, "nw4r/ef/handle.cpp"),
            Object(Matching, "nw4r/ef/cube.cpp"),
            Object(Matching, "nw4r/ef/effect.cpp"),
            Object(Matching, "nw4r/ef/effectsystem.cpp"),
            Object(Matching, "nw4r/ef/creationqueue.cpp"),
            Object(Matching, "nw4r/ef/resource.cpp"),
            Object(Matching, "nw4r/ef/util.cpp"),
            Object(Matching, "nw4r/ef/particle.cpp"),
            Object(Matching, "nw4r/ef/particlemanager.cpp"),
            Object(Matching, "nw4r/ef/emitter.cpp"),
            Object(Matching, "nw4r/ef/drawstrategyimpl.cpp"),
            Object(Matching, "nw4r/ef/drawbillboardstrategy.cpp"),
            Object(Matching, "nw4r/ef/drawdirectionalstrategy.cpp"),
            Object(Matching, "nw4r/ef/drawfreestrategy.cpp"),
            Object(Matching, "nw4r/ef/drawlinestrategy.cpp"),
            Object(Matching, "nw4r/ef/drawpointstrategy.cpp"),
            Object(Matching, "nw4r/ef/drawstripestrategy.cpp"),
            Object(Matching, "nw4r/ef/drawsmoothstripestrategy.cpp"),
            Object(Matching, "nw4r/ef/drawstrategybuilder.cpp"),
            Object(Matching, "nw4r/ef/postfield.cpp"),
            Object(Matching, "nw4r/ef/animcurve.cpp"),
            Object(Matching, "nw4r/g3d/rescommon.cpp"),
            Object(Matching, "nw4r/g3d/resdict.cpp"),
            Object(Matching, "nw4r/g3d/resfile.cpp"),
            Object(Matching, "nw4r/g3d/resmdl.cpp"),
            Object(Matching, "nw4r/g3d/resshp.cpp"),
            Object(Matching, "nw4r/g3d/resvtx.cpp"),
            Object(Matching, "nw4r/g3d/obj.cpp"),
            Object(Matching, "nw4r/g3d/restev.cpp"),
            Object(Matching, "nw4r/g3d/resmat.cpp"),
            Object(Matching, "nw4r/g3d/restex.cpp"),
            Object(Matching, "nw4r/g3d/resnode.cpp"),
            Object(Matching, "nw4r/g3d/resanm.cpp"),
            Object(Matching, "nw4r/g3d/resanmvis.cpp"),
            Object(Matching, "nw4r/g3d/resanmclr.cpp"),
            Object(Matching, "nw4r/g3d/resanmtexpat.cpp"),
            Object(Matching, "nw4r/g3d/resanmtexsrt.cpp"),
            Object(Matching, "nw4r/g3d/resanmchr.cpp"),
            Object(Matching, "nw4r/g3d/reslightset.cpp"),
            Object(Matching, "nw4r/g3d/resanmamblight.cpp"),
            Object(Matching, "nw4r/g3d/resanmlight.cpp"),
            Object(Matching, "nw4r/g3d/resanmfog.cpp"),
            Object(Matching, "nw4r/g3d/resanmcamera.cpp"),
            Object(Matching, "nw4r/g3d/resanmscn.cpp"),
            Object(Matching, "nw4r/g3d/resanmshp.cpp"),
            Object(Matching, "nw4r/g3d/cpu.cpp"),
            Object(Matching, "nw4r/g3d/anmobj.cpp"),
            Object(Matching, "nw4r/g3d/anmvis.cpp"),
            Object(Matching, "nw4r/g3d/anmclr.cpp"),
            Object(Matching, "nw4r/g3d/anmtexpat.cpp"),
            Object(Matching, "nw4r/g3d/anmtexsrt.cpp"),
            Object(Matching, "nw4r/g3d/anmshp.cpp"),
            Object(Matching, "nw4r/g3d/anmchr.cpp"),
            Object(Matching, "nw4r/g3d/light.cpp"),
            Object(Matching, "nw4r/g3d/fog.cpp"),
            Object(Matching, "nw4r/g3d/camera.cpp"),
            Object(Matching, "nw4r/g3d/anmscn.cpp"),
            Object(Matching, "nw4r/g3d/dcc.cpp"),
            Object(Matching, "nw4r/g3d/scnobj.cpp"),
            Object(Matching, "nw4r/g3d/transform.cpp"),
            Object(Matching, "nw4r/g3d/workmem.cpp"),
            Object(Matching, "nw4r/g3d/basic.cpp"),
            Object(Matching, "nw4r/g3d/init.cpp"),
            Object(Matching, "nw4r/ut/LockedCache.cpp"),
            Object(Matching, "nw4r/g3d/maya.cpp"),
            Object(Matching, "nw4r/g3d/xsi.cpp"),
            Object(Matching, "nw4r/g3d/3dsmax.cpp"),
            Object(Matching, "nw4r/g3d/gpu.cpp"),
            Object(Matching, "nw4r/g3d/scnroot.cpp"),
            Object(Matching, "nw4r/g3d/scnmdlsmpl.cpp"),
            Object(Matching, "nw4r/g3d/scnmdl.cpp"),
            Object(Matching, "nw4r/g3d/scngroupex.cpp"),
            Object(Matching, "nw4r/g3d/state.cpp"),
            Object(Matching, "nw4r/g3d/draw1mat1shp.cpp"),
            Object(Matching, "nw4r/g3d/draw.cpp"),
            Object(Matching, "nw4r/g3d/calcview.cpp"),
            Object(Matching, "nw4r/g3d/calcvtx.cpp"),
            Object(Matching, "nw4r/g3d/calcmaterial.cpp"),
            Object(Matching, "nw4r/g3d/calcworld.cpp"),
            Object(Matching, "nw4r/snd/AxfxImpl.cpp"),
            Object(Matching, "nw4r/snd/BiquadFilterPreset.cpp"),
            Object(Matching, "nw4r/snd/debug.cpp"),
            Object(Matching, "nw4r/snd/EnvGenerator.cpp"),
            Object(Matching, "nw4r/snd/FxBase.cpp"),
            Object(Matching, "nw4r/snd/FxChorus.cpp"),
            Object(Matching, "nw4r/snd/FxDelay.cpp"),
            Object(Matching, "nw4r/snd/FxReverbStd.cpp"),
            Object(Matching, "nw4r/snd/InstancePool.cpp"),
            Object(Matching, "nw4r/snd/Lfo.cpp"),
            Object(Matching, "nw4r/snd/adpcm.cpp", extra_cflags=["-func_align 4"]),
            Object(Matching, "nw4r/snd/AxManager.cpp"),
            Object(Matching, "nw4r/snd/AxVoice.cpp"),
            Object(Matching, "nw4r/snd/AxVoiceManager.cpp"),
            Object(Matching, "nw4r/snd/DisposeCallbackManager.cpp"),
            Object(Matching, "nw4r/snd/SoundThread.cpp"),
            Object(Matching, "nw4r/snd/Task.cpp"),
            Object(Matching, "nw4r/snd/TaskManager.cpp"),
            Object(Matching, "nw4r/snd/TaskThread.cpp"),
            Object(Matching, "nw4r/snd/Voice.cpp"),
            Object(Matching, "nw4r/snd/VoiceManager.cpp"),
            Object(Matching, "nw4r/snd/Channel.cpp"),
            Object(Matching, "nw4r/snd/Util.cpp"),
            Object(Matching, "nw4r/snd/BankFile.cpp"),
            Object(Matching, "nw4r/snd/Bank.cpp"),
            Object(
                Matching,
                "nw4r/snd/WaveFile.cpp",
                cflags=[*(flag for flag in cflags_nw4r if flag != "-ipa file"), "-ipa off"],
            ),
            Object(Matching, "nw4r/snd/WaveArchive.cpp"),
            Object(Matching, "nw4r/snd/SeqFile.cpp"),
            Object(Matching, "nw4r/snd/WsdFile.cpp"),
            Object(Matching, "nw4r/snd/BasicPlayer.cpp"),
            Object(Matching, "nw4r/snd/BasicSound.cpp"),
            Object(Matching, "nw4r/snd/PlayerHeap.cpp"),
            Object(Matching, "nw4r/snd/SoundPlayer.cpp"),
            Object(Matching, "nw4r/snd/ExternalSoundPlayer.cpp"),
            Object(Matching, "nw4r/snd/SoundHandle.cpp"),
            Object(Matching, "nw4r/snd/SoundStartable.cpp"),
            Object(Matching, "nw4r/snd/MidiSeqPlayer.cpp"),
            Object(Matching, "nw4r/snd/MmlParser.cpp"),
            Object(Matching, "nw4r/snd/MmlSeqTrack.cpp"),
            Object(Matching, "nw4r/snd/MmlSeqTrackAllocator.cpp"),
            Object(Matching, "nw4r/snd/SeqPlayer.cpp"),
            Object(Matching, "nw4r/snd/SeqSound.cpp"),
            Object(Matching, "nw4r/snd/SeqSoundHandle.cpp"),
            Object(Matching, "nw4r/snd/SeqTrack.cpp"),
            Object(Matching, "nw4r/snd/WsdPlayer.cpp"),
            Object(Matching, "nw4r/snd/WaveSound.cpp"),
            Object(Matching, "nw4r/snd/WaveSoundHandle.cpp"),
            Object(Matching, "nw4r/snd/StrmChannel.cpp"),
            Object(Matching, "nw4r/snd/StrmFile.cpp"),
            Object(Matching, "nw4r/snd/StrmPlayer.cpp"),
            Object(Matching, "nw4r/snd/StrmSound.cpp"),
            Object(Matching, "nw4r/snd/StrmSoundHandle.cpp"),
            Object(Matching, "nw4r/snd/SoundArchive.cpp"),
            Object(Matching, "nw4r/snd/SoundArchiveFile.cpp"),
            Object(Matching, "nw4r/snd/MemorySoundArchive.cpp"),
            Object(Matching, "nw4r/snd/Sound3DManager.cpp"),
            Object(Matching, "nw4r/snd/Sound3DListener.cpp"),
            Object(Matching, "nw4r/snd/Sound3DCalculator.cpp"),
            Object(Matching, "nw4r/snd/Sound3DEngine.cpp"),
            Object(Matching, "nw4r/snd/SoundActor.cpp"),
            Object(Matching, "nw4r/snd/Sound3DActor.cpp"),
            Object(Matching, "nw4r/snd/SoundArchivePlayer.cpp"),
            Object(Matching, "nw4r/snd/RemoteSpeaker.cpp"),
            Object(Matching, "nw4r/snd/RemoteSpeakerManager.cpp"),
            Object(Matching, "nw4r/snd/SoundSystem.cpp"),
            Object(Matching, "nw4r/snd/NandSoundArchive.cpp"),
            # With the options of the game
            Object(Matching, "nw4r/ut/CntFileStream.cpp", cflags=cflags_game),
        ],
    },
    RevolutionLib(
        "net",
        [
            Object(Matching, "revolution/net/NETVersion.c", mw_version="GC/3.0a5.2", cflags=cflags_revoex),
            Object(Matching, "revolution/net/wireless_macaddr.c", mw_version="GC/3.0a5.2", cflags=cflags_revoex),
            Object(Matching, "revolution/net/sha1.c", mw_version="GC/3.0a5.2", cflags=cflags_revoex),
            Object(Matching, "revolution/net/ncdsystem.c", mw_version="GC/3.0a5.2", cflags=cflags_revoex),
        ],
    ),
    RevolutionLib(
        "euart",
        [
            Object(Matching, "revolution/euart/euart.c"),
        ],
    ),
    RevolutionLib(
        "usb",
        [
            Object(Matching, "revolution/usb/usb.c"),
        ],
    ),
    RevolutionLib(
        "wud",
        [
            Object(Matching, "revolution/wud/WUD.c"),
            Object(Matching, "revolution/wud/WUDHidHost.c"),
            Object(Matching, "revolution/wud/debug_msg.c"),
        ],
    ),
    RevolutionLib(
        "wpad",
        [
            Object(Matching, "revolution/wpad/WPAD.c"),
            Object(Matching, "revolution/wpad/WPADHIDParser.c"),
            Object(Matching, "revolution/wpad/WPADEncrypt.c"),
            Object(Matching, "revolution/wpad/WPADMem.c"),
            Object(Matching, "revolution/wpad/debug_msg.c"),
        ],
    ),
    RevolutionLib(
        "kpad",
        [
            Object(Matching, "revolution/kpad/KPAD.c"),
        ],
    ),
    RevolutionLib(
        "tpl",
        [
            Object(Matching, "revolution/tpl/TPL.c"),
        ],
    ),
    RevolutionLib(
        "gd",
        [
            Object(Matching, "revolution/gd/GDBase.c"),
            Object(Matching, "revolution/gd/GDTexture.c"),
        ],
    ),
    RevolutionLib(
        "arc",
        [
            Object(Matching, "revolution/arc/arc.c"),
        ],
    ),
    RevolutionLib(
        "pad",
        [
            Object(Matching, "revolution/pad/Padclamp.c"),
            Object(Matching, "revolution/pad/Pad.c"),
        ],
    ),
    RevolutionLib(
        "bte",
        [
            Object(Matching, "revolution/bte/gki_buffer.c", cflags=[*cflags_base, "-ipa file"]),
            Object(Matching, "revolution/bte/gki_time.c", cflags=[*cflags_base, "-ipa file"]),
            Object(Matching, "revolution/bte/gki_ppc.c", cflags=[*cflags_base, "-ipa file"]),
            Object(Matching, "revolution/bte/hcisu_h2.c", cflags=cflags_base),
            Object(Matching, "revolution/bte/uusb_ppc.c", cflags=cflags_base),
            Object(Matching, "revolution/bte/bta_dm_cfg.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/bta_hh_cfg.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/bta_sys_cfg.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/bte_hcisu.c", cflags=cflags_base),
            Object(Matching, "revolution/bte/bte_init.c", cflags=cflags_base),
            Object(Matching, "revolution/bte/bte_logmsg.c", cflags=cflags_base),
            Object(Matching, "revolution/bte/bte_main.c", cflags=cflags_base),
            Object(Matching, "revolution/bte/btu_task1.c", cflags=cflags_base),
            Object(Matching, "revolution/bte/bd.c", cflags=[*cflags_base, "-func_align 4"]),
            Object(Matching, "revolution/bte/bta_sys_conn.c", cflags=[*cflags_base, "-func_align 4"]),
            Object(Matching, "revolution/bte/bta_sys_main.c", cflags=[*cflags_base, "-func_align 4"]),
            Object(Matching, "revolution/bte/ptim.c", cflags=[*cflags_base, "-func_align 4"]),
            Object(Matching, "revolution/bte/utl.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/bta_dm_act.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/bta_dm_api.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/bta_dm_main.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/bta_dm_pm.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/bta_hh_act.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/bta_hh_api.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/bta_hh_main.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/bta_hh_utils.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/btm_acl.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/btm_dev.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/btm_devctl.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/btm_discovery.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/btm_inq.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/btm_main.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/btm_pm.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/btm_sco.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/btm_sec.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/btu_hcif.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/btu_init.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/wbt_ext.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/gap_api.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/gap_conn.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/gap_utils.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/hcicmds.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/hidd_api.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/hidd_conn.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/hidd_mgmt.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/hidd_pm.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/hidh_api.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/hidh_conn.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/l2c_api.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/l2c_csm.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/l2c_link.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/l2c_main.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/l2c_utils.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/port_api.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/port_rfc.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/port_utils.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/rfc_l2cap_if.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/rfc_mx_fsm.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/rfc_port_fsm.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/rfc_port_if.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/rfc_ts_frames.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/rfc_utils.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/sdp_api.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/sdp_db.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/sdp_discovery.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/sdp_main.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/sdp_server.c", mw_version="GC/3.0a3"),
            Object(Matching, "revolution/bte/sdp_utils.c", mw_version="GC/3.0a3"),
        ],
    ),
    RevolutionLib(
        "fa",
        [
            Object(Matching, "revolution/fa/pf_clib.c"),
            Object(Matching, "revolution/fa/pf_code.c"),
            Object(Matching, "revolution/fa/pf_service.c"),
            Object(Matching, "revolution/fa/pf_str.c"),
            Object(Matching, "revolution/fa/pf_driver.c"),
            Object(Matching, "revolution/fa/pdm_dskmng.c"),
            Object(Matching, "revolution/fa/pdm_bpb.c"),
            Object(Matching, "revolution/fa/pdm_disk.c"),
            Object(Matching, "revolution/fa/pdm_mbr.c"),
            Object(Matching, "revolution/fa/pdm_partition.c"),
            Object(Matching, "revolution/fa/pf_cache.c"),
            Object(Matching, "revolution/fa/pf_sector.c"),
            Object(Matching, "revolution/fa/pf_fat12.c"),
            Object(Matching, "revolution/fa/pf_fat16.c"),
            Object(Matching, "revolution/fa/pf_fat32.c"),
            Object(Matching, "revolution/fa/pf_fatfs.c"),
            Object(Matching, "revolution/fa/pf_fat.c"),
            Object(Matching, "revolution/fa/pf_cluster.c"),
            Object(Matching, "revolution/fa/pf_entry.c"),
            Object(Matching, "revolution/fa/pf_entry_iterator.c"),
            Object(Matching, "revolution/fa/pf_path.c"),
            Object(Matching, "revolution/fa/pf_dir.c"),
            Object(Matching, "revolution/fa/pf_file.c"),
            Object(Matching, "revolution/fa/pf_volume.c"),
            Object(Matching, "revolution/fa/fa_api.c"),
            Object(Matching, "revolution/fa/pf_api_util.c"),
            Object(Matching, "revolution/fa/pf_attach.c"),
            Object(Matching, "revolution/fa/pf_cdelete.c"),
            Object(Matching, "revolution/fa/pf_chdir.c"),
            Object(Matching, "revolution/fa/pf_chdmod.c"),
            Object(Matching, "revolution/fa/pf_chmod.c"),
            Object(Matching, "revolution/fa/pf_cinsert.c"),
            Object(Matching, "revolution/fa/pf_combine.c"),
            Object(Matching, "revolution/fa/pf_cp932.c"),
            Object(Matching, "revolution/fa/pf_create.c"),
            Object(Matching, "revolution/fa/pf_createdir.c"),
            Object(Matching, "revolution/fa/pf_cut.c"),
            Object(Matching, "revolution/fa/pf_divide.c"),
            Object(Matching, "revolution/fa/pf_fconcat.c"),
            Object(Matching, "revolution/fa/pf_filelock.c"),
            Object(Matching, "revolution/fa/pf_fopen.c"),
            Object(Matching, "revolution/fa/pf_fsfirst.c"),
            Object(Matching, "revolution/fa/pf_fstat.c"),
            Object(Matching, "revolution/fa/pf_init_prfile2.c"),
            Object(Matching, "revolution/fa/pf_insert.c"),
            Object(Matching, "revolution/fa/pf_iswriteprotected.c"),
            Object(Matching, "revolution/fa/pf_kernel.c"),
            Object(Matching, "revolution/fa/pf_mkdir.c"),
            Object(Matching, "revolution/fa/pf_move.c"),
            Object(Matching, "revolution/fa/pf_opendir.c"),
            Object(Matching, "revolution/fa/pf_remove.c"),
            Object(Matching, "revolution/fa/pf_rename.c"),
            Object(Matching, "revolution/fa/pf_rmdir.c"),
            Object(Matching, "revolution/fa/pf_setvol.c"),
            Object(Matching, "revolution/fa/pf_stub.c", extra_cflags=["-inline noauto", "-opt nocse"]),
            Object(Matching, "revolution/fa/pf_stub_std.c"),
            Object(Matching, "revolution/fa/pf_stub_unicode.c"),
            Object(Matching, "revolution/fa/pf_system.c"),
            Object(Matching, "revolution/fa/pf_volume_apiadd.c"),
            Object(Matching, "revolution/fa/pf_w_api_util.c"),
            Object(Matching, "revolution/fa/pf_w_cdelete.c"),
            Object(Matching, "revolution/fa/pf_w_chdir.c"),
            Object(Matching, "revolution/fa/pf_w_chdmod.c"),
            Object(Matching, "revolution/fa/pf_w_chmod.c"),
            Object(Matching, "revolution/fa/pf_w_cinsert.c"),
            Object(Matching, "revolution/fa/pf_w_combine.c"),
            Object(Matching, "revolution/fa/pf_w_create.c"),
            Object(Matching, "revolution/fa/pf_w_createdir.c"),
            Object(Matching, "revolution/fa/pf_w_cut.c"),
            Object(Matching, "revolution/fa/pf_w_divide.c"),
            Object(Matching, "revolution/fa/pf_w_fconcat.c"),
            Object(Matching, "revolution/fa/pf_w_fopen.c"),
            Object(Matching, "revolution/fa/pf_w_fsfirst.c"),
            Object(Matching, "revolution/fa/pf_w_fstat.c"),
            Object(Matching, "revolution/fa/pf_w_insert.c"),
            Object(Matching, "revolution/fa/pf_w_mkdir.c"),
            Object(Matching, "revolution/fa/pf_w_move.c"),
            Object(Matching, "revolution/fa/pf_w_opendir.c"),
            Object(Matching, "revolution/fa/pf_w_remove.c"),
            Object(Matching, "revolution/fa/pf_w_rename.c"),
            Object(Matching, "revolution/fa/pf_w_rmdir.c"),
            Object(Matching, "revolution/fa/pf_w_xdivide.c"),
            Object(Matching, "revolution/fa/pf_xdivide.c"),
            Object(Matching, "revolution/fa/pfd_cmn.c"),
            Object(Matching, "revolution/fa/pfs_attach.c"),
            Object(Matching, "revolution/fa/pfs_buffering.c"),
            Object(Matching, "revolution/fa/pfs_chdir.c"),
            Object(Matching, "revolution/fa/pfs_create.c"),
            Object(Matching, "revolution/fa/pfs_detach.c"),
            Object(Matching, "revolution/fa/pfs_errnum.c"),
            Object(Matching, "revolution/fa/pfs_fclose.c"),
            Object(Matching, "revolution/fa/pfs_fsfirst.c"),
            Object(Matching, "revolution/fa/pfs_fsnext.c"),
            Object(Matching, "revolution/fa/pfs_fwrite.c"),
            Object(Matching, "revolution/fa/pfs_getdev.c"),
            Object(Matching, "revolution/fa/pfs_init_prfile2.c"),
            Object(Matching, "revolution/fa/pfs_iswriteprotected.c"),
            Object(Matching, "revolution/fa/pfs_mkdir.c"),
            Object(Matching, "revolution/fa/pfs_mount.c"),
            Object(Matching, "revolution/fa/pfs_remove.c"),
            Object(Matching, "revolution/fa/pfs_rmdir.c"),
            Object(Matching, "revolution/fa/pfs_setupfsi.c"),
            Object(Matching, "revolution/fa/pfs_unmount.c"),
            Object(Matching, "revolution/fa/nand_drv.c"),
            Object(Matching, "revolution/fa/msc_drv.c"),
            Object(Matching, "revolution/fa/puh_msc.c"),
            Object(Matching, "revolution/fa/puh_msc_cmd.c"),
            Object(Matching, "revolution/fa/puh_msc_blk.c"),
            Object(Matching, "revolution/fa/puh_ker_mem.c"),
            Object(Matching, "revolution/fa/puh_ker_msg.c"),
            Object(Matching, "revolution/fa/puh_ker_sem.c"),
            Object(Matching, "revolution/fa/sd_drv.c"),
            Object(Matching, "revolution/fa/sdi_api.c"),
            Object(Matching, "revolution/fa/pf_buffering.c"),
            Object(Matching, "revolution/fa/pf_closedir.c"),
            Object(Matching, "revolution/fa/pf_derrnum.c"),
            Object(Matching, "revolution/fa/pf_detach.c"),
            Object(Matching, "revolution/fa/pf_errnum.c"),
            Object(Matching, "revolution/fa/pf_fadjust.c"),
            Object(Matching, "revolution/fa/pf_fappend.c"),
            Object(Matching, "revolution/fa/pf_fchdir.c"),
            Object(Matching, "revolution/fa/pf_fclose.c"),
            Object(Matching, "revolution/fa/pf_feof.c"),
            Object(Matching, "revolution/fa/pf_ferror.c"),
            Object(Matching, "revolution/fa/pf_finfo.c"),
            Object(Matching, "revolution/fa/pf_flock.c"),
            Object(Matching, "revolution/fa/pf_format.c"),
            Object(Matching, "revolution/fa/pf_fread.c"),
            Object(Matching, "revolution/fa/pf_fseek.c"),
            Object(Matching, "revolution/fa/pf_fsetclstlink.c"),
            Object(Matching, "revolution/fa/pf_fsexec.c"),
            Object(Matching, "revolution/fa/pf_fsnext.c"),
            Object(Matching, "revolution/fa/pf_fsync.c"),
            Object(Matching, "revolution/fa/pf_fwrite.c"),
            Object(Matching, "revolution/fa/pf_getdev.c"),
            Object(Matching, "revolution/fa/pf_getvol.c"),
            Object(Matching, "revolution/fa/pf_getvolcfg.c"),
            Object(Matching, "revolution/fa/pf_mount.c"),
            Object(Matching, "revolution/fa/pf_readdir.c"),
            Object(Matching, "revolution/fa/pf_regctx.c"),
            Object(Matching, "revolution/fa/pf_rewinddir.c"),
            Object(Matching, "revolution/fa/pf_rmvvol.c"),
            Object(Matching, "revolution/fa/pf_seekdir.c"),
            Object(Matching, "revolution/fa/pf_setclstlink.c"),
            Object(Matching, "revolution/fa/pf_setcode.c"),
            Object(Matching, "revolution/fa/pf_setencode.c"),
            Object(Matching, "revolution/fa/pf_settailbuf.c"),
            Object(Matching, "revolution/fa/pf_setupfsi.c"),
            Object(Matching, "revolution/fa/pf_setvolcfg.c"),
            Object(Matching, "revolution/fa/pf_sync.c"),
            Object(Matching, "revolution/fa/pf_telldir.c"),
            Object(Matching, "revolution/fa/pf_unmount.c"),
            Object(Matching, "revolution/fa/pf_unregctx.c"),
            Object(Matching, "revolution/fa/pf_w_fsexec.c"),
            Object(Matching, "revolution/fa/pf_w_fsnext.c"),
        ],
    ),
    RevolutionLib(
        "db",
        [
            Object(Matching, "revolution/db/db.c"),
        ],
    ),
]


# Optional callback to adjust link order. This can be used to add, remove, or reorder objects.
# This is called once per module, with the module ID and the current link order.
#
# For example, this adds "dummy.c" to the end of the DOL link order if configured with --non-matching.
# "dummy.c" *must* be configured as a Matching (or Equivalent) object in order to be linked.
def link_order_callback(module_id: int, objects: List[str]) -> List[str]:
    # Don't modify the link order for matching builds
    if not config.non_matching:
        return objects
    if module_id == 0:  # DOL
        return objects + ["dummy.c"]
    return objects


# Uncomment to enable the link order callback.
# config.link_order_callback = link_order_callback


# Optional extra categories for progress tracking
# Adjust as desired for your project
config.progress_categories = [
    ProgressCategory("game", "Game Code"),
    ProgressCategory("sdk", "SDK Code"),
]
config.progress_each_module = args.verbose
# Optional extra arguments to `objdiff-cli report generate`
config.progress_report_args = [
    # Marks relocations as mismatching if the target value is different
    # Default is "functionRelocDiffs=none", which is most lenient
    # "--config functionRelocDiffs=data_value",
]

if args.mode == "configure":
    # Write build.ninja and objdiff.json
    generate_build(config)
elif args.mode == "progress":
    # Print progress information
    calculate_progress(config)
else:
    sys.exit("Unknown mode: " + args.mode)

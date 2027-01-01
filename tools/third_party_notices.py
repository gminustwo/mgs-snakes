#!/usr/bin/env python3
# Writes THIRD_PARTY_NOTICES.txt for a package: Twin Snakes Decomp's own license, then the license of
# everything a build links - Aurora, rcheevos, meshoptimizer and stb_image (extern/), and what CMake fetched into
# <build>/_deps (SDL, Dawn, ImGui, FreeType, libpng, zlib, zstd, xxHash, fmt, abseil, ...).
# Prebuilt packages that ship no license file get the text from tools/licenses/.
#   python3 tools/third_party_notices.py <build dir> <output file>
import pathlib
import sys

root = pathlib.Path(__file__).resolve().parent.parent
build = pathlib.Path(sys.argv[1]).resolve()
out = pathlib.Path(sys.argv[2])

NAMES = ("LICENSE", "LICENSE.txt", "LICENSE.TXT", "LICENSE.md", "LICENSE.MIT", "LICENCE", "COPYING", "COPYING.txt")
# fetched directory (without -src) -> fallback text in tools/licenses/
FALLBACK = {"dawn_prebuilt": "dawn.txt", "sdl3_prebuilt": "sdl.txt", "sqlite3": "sqlite.txt"}
SKIP = {"googletest", "corrosion"}  # build tools, not linked

def texts(directory):
    # the first license file found (zstd's COPYING is its GPLv2 alternative: LICENSE wins)
    for n in NAMES:
        f = directory / n
        if f.is_file():
            yield f.read_text(encoding="utf-8", errors="replace").strip()
            break
    # FreeType's LICENSE.TXT offers a choice; the FreeType License (FTL) is the one taken
    ftl = directory / "docs" / "FTL.TXT"
    if ftl.is_file():
        yield ftl.read_text(encoding="utf-8", errors="replace").strip()

parts = [
    "Twin Snakes Decomp\n" + (root / "LICENSE").read_text(encoding="utf-8").strip(),
    "Twin Snakes Decomp includes the following software. Their licenses follow.",
]
entries = [("Aurora", root / "extern" / "aurora"), ("rcheevos", root / "extern" / "rcheevos"),
           ("meshoptimizer", root / "extern" / "meshoptimizer"), ("stb_image", root / "extern" / "stb")]
deps = build / "_deps"
if deps.is_dir():
    for d in sorted(deps.glob("*-src")):
        name = d.name[: -len("-src")]
        if name not in SKIP:
            entries.append((name, d))
for name, d in entries:
    found = list(texts(d))
    if not found and name in FALLBACK:
        found = [(root / "tools" / "licenses" / FALLBACK[name]).read_text(encoding="utf-8").strip()]
    if not found:
        print(f"note: no license text for {name} ({d})", file=sys.stderr)
        continue
    for t in found:
        parts.append(f"{'=' * 78}\n{name}\n{'=' * 78}\n{t}")
# Windows: Dawn's Direct3D 12 backend brings the DirectX Shader Compiler DLLs
if (build / "dxcompiler.dll").is_file():
    t = (root / "tools" / "licenses" / "dxc.txt").read_text(encoding="utf-8").strip()
    parts.append(f"{'=' * 78}\nDirectXShaderCompiler\n{'=' * 78}\n{t}")
# Windows: NVIDIA DLSS (tools/fetch_dlss.ps1 fetched it with its license)
if (build / "nvngx_dlss.dll").is_file():
    t = (root / "build" / "deps_src" / "dlss_sdk" / "LICENSE.txt").read_text(encoding="utf-8", errors="replace").strip()
    parts.append(f"{'=' * 78}\nNVIDIA DLSS (nvngx_dlss.dll)\n{'=' * 78}\n"
                 "This software uses NVIDIA DLSS. (c) NVIDIA Corporation. NVIDIA, the NVIDIA logo, GeForce RTX and DLSS\n"
                 "are trademarks and/or registered trademarks of NVIDIA Corporation in the U.S. and other countries.\n"
                 f"nvngx_dlss.dll is NVIDIA's and distributed under its license:\n\n{t}")
# Online co-op's libraries (tools/build_netdeps.*), if this build has them
cache = build / "CMakeCache.txt"
net = None
if cache.is_file():
    for line in cache.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith("R2_NETDEPS:"):
            net = pathlib.Path(line.split("=", 1)[1])
if net and (net / "include" / "rtc" / "rtc.hpp").is_file():
    for name, f, where in (
        ("libdatachannel 0.24.9 (MPL-2.0)", "libdatachannel-LICENSE.txt", "github.com/paullouisageneau/libdatachannel, tag v0.24.9"),
        ("libjuice (MPL-2.0)", "libjuice-LICENSE.txt", "github.com/paullouisageneau/libjuice, commit 9924b454"),
        ("usrsctp", "usrsctp-LICENSE.md", "github.com/paullouisageneau/usrsctp, commit 6a768c46"),
        ("plog", "plog-LICENSE.txt", "github.com/SergiusTheBest/plog, commit 94899e0b"),
        ("Mbed TLS 3.6.8 (Apache-2.0)", "mbedtls-LICENSE.txt", "github.com/Mbed-TLS/mbedtls, release 3.6.8"),
    ):
        t = (net / "licenses" / f).read_text(encoding="utf-8", errors="replace").strip()
        parts.append(f"{'=' * 78}\n{name}\nSource: {where}; built and changed as in Twin Snakes Decomp's tools/build_netdeps.*\n{'=' * 78}\n{t}")
# (open() rather than write_text(newline=...), which needs Python 3.10: macOS's own python3 is 3.9)
with open(out, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n\n".join(parts) + "\n")
print(f"{out}: {len(entries)} components")

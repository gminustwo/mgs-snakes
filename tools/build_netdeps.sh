#!/bin/bash
# Online co-op's transport for the Linux, macOS and Android builds (src/runtime/netrelay.cpp); Windows: build_netdeps.ps1.
# WebRTC data channels and the WebSocket to the room service, from libdatachannel with libjuice (ICE), usrsctp (SCTP)
# and plog, over Mbed TLS (DTLS, and TLS for wss://). Static libraries from pinned sources (SHA-256 checked) into
# <prefix>/lib and <prefix>/include, their license texts into <prefix>/licenses for the packages. Licenses:
# libdatachannel and libjuice MPL-2.0 (the packages point at these sources), usrsctp BSD-3-Clause, plog MIT, Mbed TLS
# Apache-2.0.
#   tools/build_netdeps.sh [<prefix>]             (build/netdeps-linux, build/netdeps-macos)
#   tools/build_netdeps.sh --android [<prefix>]   (build/netdeps-android; needs the Android SDK with an NDK and its CMake;
#                                                 on Windows from Git Bash)
# CMake finds them there (R2_NETDEPS); without them online co-op is left out of the build. The sources are fetched once
# into build/netdeps-src. Skipped when <prefix>/lib/libdatachannel.a exists.
set -euo pipefail
cd "$(dirname "$0")/.."
case "$(uname -s)" in Darwin) OS=macos ;; *) OS=linux ;; esac
if [ "${1:-}" = --android ]; then OS=android; shift; fi
P=${1:-build/netdeps-$OS}
mkdir -p "$P" && P=$(cd "$P" && pwd)
SRC=$PWD/build/netdeps-src
mkdir -p "$SRC"
JOBS=${JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu)}

LDC=0.24.9
JUICE=9924b454794e00237192c799b7d07d9c7b00af2e  # (the commits libdatachannel v0.24.9 pins as submodules)
SCTP=6a768c4618ca2442cfda21064075f84ff94c1863
PLOG=94899e0b926ac1b0f4750bfbd495167b4a6ae9ef
MBED=3.6.8
fetch() {  # url sha256 file
    [ -f "$SRC/$3" ] || { curl -fsSL --proto '=https' -o "$SRC/$3.part" "$1" && mv "$SRC/$3.part" "$SRC/$3"; }
    if sha256sum --version 2>/dev/null | grep -q GNU; then echo "$2  $SRC/$3" | sha256sum -c --quiet; else echo "$2  $SRC/$3" | shasum -a 256 -c --quiet; fi  # (GNU; else macOS's shasum)
}
fetch https://github.com/paullouisageneau/libdatachannel/archive/refs/tags/v$LDC.tar.gz \
      8ac109b6b490942d9b4852885f6269fd4718332069acf8b5c0339d935fa7f0fe libdatachannel-$LDC.tar.gz
fetch https://github.com/paullouisageneau/libjuice/archive/$JUICE.tar.gz \
      fae77ffe265e7d0634d70b19fe4d1b19de7268a2f89b48691a49768095f00338 libjuice-${JUICE:0:7}.tar.gz
fetch https://github.com/paullouisageneau/usrsctp/archive/$SCTP.tar.gz \
      ffa7076ee8b93d10a7048af9a45be38bf45f3b05cecfa4334c087120898be1ed usrsctp-${SCTP:0:7}.tar.gz
fetch https://github.com/SergiusTheBest/plog/archive/$PLOG.tar.gz \
      92a08bce559b5f28aa88d3fd9071567414b9f43a83fe2a05a6dd14f1da536072 plog-${PLOG:0:7}.tar.gz
fetch https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-$MBED/mbedtls-$MBED.tar.bz2 \
      bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b mbedtls-$MBED.tar.bz2

if [ -f "$P/lib/libdatachannel.a" ]; then echo "netdeps: built ($P)"; exit 0; fi

CM=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON)
CMAKE=cmake
W() { cygpath -m "$1" 2>/dev/null || echo "$1"; }  # (Windows' CMake wants Windows paths)
case "$OS" in
macos) CM+=(-DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=${MACOS_MIN:-13.0}) ;;
android)  # (as tools/build_android.ps1: arm64, Android 10, the static C++ library)
    SDK=${ANDROID_HOME:-${ANDROID_SDK_ROOT:-${LOCALAPPDATA:+$LOCALAPPDATA/Android/Sdk}}}
    SDK=$(cygpath -u "${SDK:-$HOME/Android/Sdk}" 2>/dev/null || echo "${SDK:-$HOME/Android/Sdk}")
    NDK=${ANDROID_NDK_HOME:-$(ls -d "$SDK"/ndk/*/ | sort -V | tail -1)}
    CMAKE=$( (ls "$SDK"/cmake/*/bin/cmake "$SDK"/cmake/*/bin/cmake.exe 2>/dev/null || true) | sort -V | tail -1); CMAKE=${CMAKE:-cmake}
    NINJA=$( (ls "$(dirname "$CMAKE")"/ninja "$(dirname "$CMAKE")"/ninja.exe 2>/dev/null || true) | head -1)
    CM+=(-DCMAKE_TOOLCHAIN_FILE="$(W "${NDK%/}/build/cmake/android.toolchain.cmake")" -DANDROID_ABI=arm64-v8a
         -DANDROID_PLATFORM=android-29 -DANDROID_STL=c++_static ${NINJA:+-DCMAKE_MAKE_PROGRAM="$(W "$NINJA")"}) ;;
esac
unpack() {  # (no bzip2 on some build machines: Python's bz2 then)
    mkdir -p "$2"
    if [[ "$1" == *.bz2 ]] && ! command -v bzip2 >/dev/null; then
        python3 -c 'import bz2, shutil, sys; shutil.copyfileobj(bz2.open(sys.argv[1]), sys.stdout.buffer)' "$SRC/$1" |
            tar -x -C "$2" --strip-components 1
    else tar -xf "$SRC/$1" -C "$2" --strip-components 1; fi
}
B=$P/netdeps-build
rm -rf "$B" && mkdir -p "$B" "$P/lib" "$P/include" "$P/licenses"
# the build folder out of the libraries' file names (libjuice logs with __FILE__: a builder's home folder would ship)
MAP="-ffile-prefix-map=$(W "$B")=netdeps"
CM+=(-DCMAKE_C_FLAGS="$MAP" -DCMAKE_CXX_FLAGS="$MAP")

# Mbed TLS: static, no programs or tests; DTLS-SRTP on (libdatachannel's DTLS transport sets its profiles even without
# media), in the header itself so the library and everything including it agree
unpack mbedtls-$MBED.tar.bz2 "$B/mbedtls"
perl -pi -e 's|^//#define MBEDTLS_SSL_DTLS_SRTP$|#define MBEDTLS_SSL_DTLS_SRTP|' "$B/mbedtls/include/mbedtls/mbedtls_config.h"
grep -q '^#define MBEDTLS_SSL_DTLS_SRTP$' "$B/mbedtls/include/mbedtls/mbedtls_config.h"
"$CMAKE" -S "$(W "$B/mbedtls")" -B "$(W "$B/mbedtls/out")" "${CM[@]}" -DENABLE_PROGRAMS=OFF -DENABLE_TESTING=OFF \
    -DUSE_SHARED_MBEDTLS_LIBRARY=OFF -DUSE_STATIC_MBEDTLS_LIBRARY=ON -DMBEDTLS_FATAL_WARNINGS=OFF \
    -DCMAKE_INSTALL_PREFIX="$(W "$B/mbedtls-inst")"
"$CMAKE" --build "$(W "$B/mbedtls/out")" -j "$JOBS"
"$CMAKE" --install "$(W "$B/mbedtls/out")"

# libdatachannel: data channels and WebSocket only (no media), its submodules from the pinned archives
unpack libdatachannel-$LDC.tar.gz "$B/ldc"
for d in libjuice:libjuice-${JUICE:0:7} usrsctp:usrsctp-${SCTP:0:7} plog:plog-${PLOG:0:7}; do
    rm -rf "$B/ldc/deps/${d%%:*}"; unpack "${d#*:}.tar.gz" "$B/ldc/deps/${d%%:*}"
done
# One change: on Windows libdatachannel turns a wss:// socket's certificate check off (its OpenSSL build can't read
# the system's roots there); over Mbed TLS with the roots handed in (netrelay.cpp) the check works, so it stays on.
perl -0pi -e 's/#ifdef _WIN32\n(\s*if \(std::exchange\(verify, false\)\))/#if defined(_WIN32) && !USE_MBEDTLS  \/\/ (this port: Mbed TLS checks with the roots given)\n$1/' \
    "$B/ldc/src/impl/websocket.cpp"
[ "$(grep -c 'defined(_WIN32) && !USE_MBEDTLS' "$B/ldc/src/impl/websocket.cpp")" = 1 ]
I=$(W "$B/mbedtls-inst")
CROSS=(); [ "$OS" = android ] && CROSS=(-DCMAKE_FIND_ROOT_PATH="$I")  # (the NDK's CMake finds packages only under its roots)
"$CMAKE" -S "$(W "$B/ldc")" -B "$(W "$B/ldc/out")" "${CM[@]}" ${CROSS[@]+"${CROSS[@]}"} -DUSE_MBEDTLS=ON -DNO_MEDIA=ON \
    -DNO_EXAMPLES=ON -DNO_TESTS=ON -DBUILD_SHARED_LIBS=OFF -DCMAKE_PREFIX_PATH="$I" -DMbedTLS_ROOT="$I"
"$CMAKE" --build "$(W "$B/ldc/out")" -j "$JOBS" --target datachannel-static

# into the prefix: the libraries under fixed names, the C++ API's headers, the licenses
cp "$B/mbedtls-inst/lib/libmbedtls.a" "$B/mbedtls-inst/lib/libmbedx509.a" "$B/mbedtls-inst/lib/libmbedcrypto.a" "$P/lib/"
rm -rf "$P/include/mbedtls" "$P/include/psa" && cp -r "$B/mbedtls/include/mbedtls" "$B/mbedtls/include/psa" "$P/include/"
cp "$(find "$B/ldc/out" -name 'libjuice*.a' | head -1)" "$P/lib/libjuice.a"
cp "$(find "$B/ldc/out" -name 'libusrsctp*.a' | head -1)" "$P/lib/libusrsctp.a"
rm -rf "$P/include/rtc" && cp -r "$B/ldc/include/rtc" "$P/include/rtc"
[ -f "$P/include/rtc/version.h" ] || cp "$(find "$B/ldc/out" -name version.h | head -1)" "$P/include/rtc/"
L=$P/licenses
cp "$B/ldc/LICENSE" "$L/libdatachannel-LICENSE.txt"
cp "$B/ldc/deps/libjuice/LICENSE" "$L/libjuice-LICENSE.txt"
cp "$B/ldc/deps/usrsctp/LICENSE.md" "$L/usrsctp-LICENSE.md"
cp "$B/ldc/deps/plog/LICENSE" "$L/plog-LICENSE.txt"
cp "$B/mbedtls/LICENSE" "$L/mbedtls-LICENSE.txt"
cat > "$L/SOURCES.txt" <<EOF
Online rooms link these libraries statically, built from these sources:
  libdatachannel $LDC (MPL-2.0)  https://github.com/paullouisageneau/libdatachannel/archive/refs/tags/v$LDC.tar.gz
  libjuice (MPL-2.0)             https://github.com/paullouisageneau/libjuice/archive/$JUICE.tar.gz
  usrsctp (BSD-3-Clause)         https://github.com/paullouisageneau/usrsctp/archive/$SCTP.tar.gz
  plog (MIT)                     https://github.com/SergiusTheBest/plog/archive/$PLOG.tar.gz
  Mbed TLS $MBED (Apache-2.0)    https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-$MBED/mbedtls-$MBED.tar.bz2
The build: tools/build_netdeps.sh in the port's repository. Changed there: libdatachannel's src/impl/websocket.cpp
keeps the certificate check on Windows (Mbed TLS checks it with the system's roots); Mbed TLS's config turns on
MBEDTLS_SSL_DTLS_SRTP.
EOF
cp "$(find "$B/ldc/out" -maxdepth 2 -name 'libdatachannel*.a' | head -1)" "$P/lib/libdatachannel.a"
rm -rf "$B"
echo "netdeps: $(ls "$P/lib" | grep -E 'datachannel|juice|usrsctp|mbed' | tr '\n' ' ')"

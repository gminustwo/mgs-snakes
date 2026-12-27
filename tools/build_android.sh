#!/usr/bin/env bash
# Builds Twin Snakes Recomp for Android (arm64-v8a) on Linux and packs a signed APK, without Gradle,
# as tools/build_android.ps1 does on Windows: the NDK's CMake toolchain compiles libmain.so (the
# program with SDL and Dawn linked in), the SDK's build tools do the rest (javac + d8 for SDL's,
# Aurora's and the port's Java classes, aapt2 for the manifest and icons, zipalign, apksigner).
#   tools/build_android.sh [--disc <rvz|iso>] [--host-recomp <mgsrecomp>] [--version-name 1.0.0]
#       [--version-code 1] [--out <apk>] [--keystore <jks>] [--build-dir <dir>] [--config RelWithDebInfo]
#       [--env "R2_WATCHDOG=5;R2_IRQ_LOG=1"] [--package-suffix .dev] [--label "Twin Snakes Dev"]
#       [--gen-jobs 2] [--jobs 4] [--configure] [--debuggable]
# Needs: the Android SDK (ANDROID_HOME / ANDROID_SDK_ROOT, else ~/Android/Sdk) with an NDK,
# build-tools and platforms;android-35; CMake 3.25+ and Ninja (the SDK's or the system's); a JDK
# 17+ (JAVA_HOME, else the one on PATH); Python 3; clang++ with the zstd and zlib headers (for the
# recompiler, built here when --host-recomp is not given).
# --package-suffix: test builds installed next to the release (another application id, their own
# data folder); --label names them on the launcher.
# Signing: --keystore, its password in <keystore without .jks>.password.txt; by default
# ~/.android/mgssnakes-release.jks, created on first use. Keep that file: Android installs an
# update only when it is signed with the same key.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
build="$root/build/android"
disc=""; host_recomp=""; version_name="1.0.0"; version_code=1; out=""; keystore=""
config="RelWithDebInfo"; app_env=""; configure=0; debuggable=0; suffix=""; label=""
gen_jobs=2; jobs=""
while [ $# -gt 0 ]; do
    case "$1" in
    --disc) disc="$(realpath "$2")"; configure=1; shift 2 ;;
    --host-recomp) host_recomp="$(realpath "$2")"; shift 2 ;;
    --version-name) version_name="$2"; shift 2 ;;
    --version-code) version_code="$2"; shift 2 ;;
    --out) out="$(realpath -m "$2")"; shift 2 ;;
    --keystore) keystore="$(realpath -m "$2")"; shift 2 ;;
    --build-dir) build="$(realpath -m "$2")"; shift 2 ;;
    --config) config="$2"; shift 2 ;;
    --env) app_env="$2"; shift 2 ;;
    --package-suffix) suffix="$2"; shift 2 ;;
    --label) label="$2"; shift 2 ;;
    --gen-jobs) gen_jobs="$2"; shift 2 ;;
    --jobs) jobs="$2"; shift 2 ;;
    --configure) configure=1; shift ;;
    --debuggable) debuggable=1; shift ;;
    *) echo "unknown argument $1" >&2; exit 2 ;;
    esac
done
[ -n "$out" ] || out="$root/build/TwinSnakesRecomp-android-arm64.apk"
min_sdk=29      # Android 10
target_sdk=35
die() { echo "error: $*" >&2; exit 1; }
newest() { ls -1 "$1" 2>/dev/null | grep -E '^[0-9]+(\.[0-9]+)*$' | sort -V | tail -1; }

# --- tools ------------------------------------------------------------------------------------
sdk=""
for c in "${ANDROID_HOME:-}" "${ANDROID_SDK_ROOT:-}" "$HOME/Android/Sdk"; do
    if [ -n "$c" ] && [ -d "$c" ]; then sdk="$c"; break; fi
done
[ -n "$sdk" ] || die "Android SDK not found (set ANDROID_HOME)"
if [ -n "${ANDROID_NDK_HOME:-}" ] && [ -d "$ANDROID_NDK_HOME" ]; then ndk="$ANDROID_NDK_HOME"
else n="$(newest "$sdk/ndk")"; [ -n "$n" ] || die "no NDK in $sdk/ndk (sdkmanager \"ndk;27.3.13750724\")"; ndk="$sdk/ndk/$n"; fi
bt_v="$(newest "$sdk/build-tools")"; [ -n "$bt_v" ] || die "no build-tools in $sdk"
bt="$sdk/build-tools/$bt_v"
android_jar="$sdk/platforms/android-$target_sdk/android.jar"
[ -f "$android_jar" ] || die "missing $android_jar (sdkmanager \"platforms;android-$target_sdk\")"
# CMake 3.25+: the SDK's if it is new enough, else the system's
cmake=""; ninja=""
cm_v="$(newest "$sdk/cmake")"
if [ -n "$cm_v" ] && [ -x "$sdk/cmake/$cm_v/bin/cmake" ] && printf '3.25\n%s\n' "$cm_v" | sort -V -C; then
    cmake="$sdk/cmake/$cm_v/bin/cmake"; [ -x "$sdk/cmake/$cm_v/bin/ninja" ] && ninja="$sdk/cmake/$cm_v/bin/ninja"
fi
[ -n "$cmake" ] || cmake="$(command -v cmake)" || die "no cmake"
[ -n "$ninja" ] || ninja="$(command -v ninja)" || die "no ninja"
if [ -n "${JAVA_HOME:-}" ] && [ -x "$JAVA_HOME/bin/javac" ]; then jbin="$JAVA_HOME/bin"
else jbin="$(dirname "$(readlink -f "$(command -v javac)")")" || die "no JDK (set JAVA_HOME)"; fi
python="$(command -v python3)" || die "python3 not found"
host_tag="linux-x86_64"
[ -d "$ndk/toolchains/llvm/prebuilt/$host_tag" ] || die "the NDK has no $host_tag toolchain"
echo "NDK $ndk; build-tools $bt; JDK $jbin; cmake $cmake"

# --- the recompiler for this machine ----------------------------------------------------------
if [ -z "$host_recomp" ]; then
    host_recomp="$root/build/host/mgsrecomp"
    srcs=("$root"/src/recompiler/{main,analysis,flow,emit,ppc}.cpp "$root/src/common/disc_image.cpp")
    stale=0
    [ -x "$host_recomp" ] || stale=1
    for s in "${srcs[@]}" "$root"/src/recompiler/*.h "$root"/src/common/*.h; do
        [ "$s" -nt "$host_recomp" ] && stale=1
    done
    if [ $stale -eq 1 ]; then
        echo "building the recompiler ($host_recomp)"
        mkdir -p "$(dirname "$host_recomp")"
        clang++ -std=c++20 -O2 -D_CRT_SECURE_NO_WARNINGS -DNOMINMAX "${srcs[@]}" -lzstd -lz -o "$host_recomp"
    fi
fi
[ -x "$host_recomp" ] || die "no recompiler $host_recomp"

# --- submodules and Aurora's patches (as tools/build_linux.sh) --------------------------------
if [ ! -f "$root/extern/aurora/CMakeLists.txt" ] || [ ! -f "$root/extern/rcheevos/include/rc_client.h" ]; then
    git -C "$root" submodule update --init --recursive
fi
aurora="$root/extern/aurora"
clean=0
[ -z "$(git -C "$aurora" status --porcelain --untracked-files=no)" ] && clean=1
for patch in $(ls "$root"/patches/aurora/*.patch 2>/dev/null | sort); do
    if [ $clean -eq 0 ] && git -C "$aurora" apply --reverse --check "$patch" 2>/dev/null; then continue; fi
    if git -C "$aurora" apply "$patch" 2>/dev/null; then echo "applied $(basename "$patch")"; continue; fi
    [ $clean -eq 1 ] && die "could not apply $(basename "$patch") to extern/aurora"
    echo "note: $(basename "$patch") neither applies nor reverses on the modified extern/aurora (assumed applied)"
done

# --- libmain.so -------------------------------------------------------------------------------
if [ $configure -eq 1 ] || [ ! -f "$build/build.ninja" ]; then
    args=(-S "$root" -B "$build" -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_BUILD_TYPE=$config"
        "-DCMAKE_TOOLCHAIN_FILE=$ndk/build/cmake/android.toolchain.cmake" -DANDROID_ABI=arm64-v8a
        "-DANDROID_PLATFORM=android-$min_sdk" -DANDROID_STL=c++_static -DCMAKE_DISABLE_FIND_PACKAGE_PkgConfig=ON
        # NDK r27's libc++ has std::jthread / std::stop_token, which Aurora uses, only as
        # experimental, and no std::atomic_ref (android/compat/libcxx_compat.h)
        "-DCMAKE_CXX_FLAGS=-fexperimental-library -include $root/android/compat/libcxx_compat.h"
        "-DR2_HOST_RECOMP=$host_recomp" "-DR2_GEN_JOBS=$gen_jobs"
        -DAURORA_SDL3_PROVIDER=vendor -DAURORA_SDL3_LINKAGE=static
        -DAURORA_DAWN_PROVIDER=auto -DAURORA_DAWN_LINKAGE=static)
    [ -n "$disc" ] && args+=("-DR2_DOL=$disc")
    "$cmake" "${args[@]}"
else
    cached="$(sed -n 's/^R2_HOST_RECOMP:FILEPATH=//p' "$build/CMakeCache.txt")"
    if [ "$cached" != "$host_recomp" ] || ! grep -q "^R2_GEN_JOBS:STRING=$gen_jobs\$" "$build/CMakeCache.txt"; then
        "$cmake" -S "$root" -B "$build" "-DR2_HOST_RECOMP=$host_recomp" "-DR2_GEN_JOBS=$gen_jobs"
    fi
fi
"$cmake" --build "$build" --target mgs_snakes ${jobs:+-j "$jobs"}
so="$build/libmain.so"
[ -f "$so" ] || die "no $so"

# --- APK ----------------------------------------------------------------------------------------
stage="$build/apk"
rm -rf "$stage"
mkdir -p "$stage/classes" "$stage/dex" "$stage/lib/arm64-v8a" "$stage/assets"

# native code: debug info stripped (the dynamic symbols stay for crash call stacks; the
# unstripped $so is the one to symbolize with)
"$ndk/toolchains/llvm/prebuilt/$host_tag/bin/llvm-strip" --strip-debug -o "$stage/lib/arm64-v8a/libmain.so" "$so"

# Java: SDL's activity (the copy matching the SDL built in), Aurora's surface, the port's activity
sdl_java="$(sed -n 's/^AURORA_SDL3_JAVA_SOURCE_DIR:INTERNAL=//p' "$build/CMakeCache.txt")"
aurora_java="$(sed -n 's/^AURORA_ANDROID_JAVA_SOURCE_DIR:INTERNAL=//p' "$build/CMakeCache.txt")"
find "$sdl_java" "$aurora_java" "$root/android/java" -name '*.java' > "$stage/sources.txt"
"$jbin/javac" -source 11 -target 11 -Xlint:-options -nowarn -encoding UTF-8 \
    -classpath "$android_jar" -d "$stage/classes" "@$stage/sources.txt"
"$jbin/jar" cf "$stage/classes.jar" -C "$stage/classes" .
"$bt/d8" --release --min-api "$min_sdk" --lib "$android_jar" --output "$stage/dex" "$stage/classes.jar"

# assets: the licenses
cp "$root/LICENSE" "$stage/assets/LICENSE.txt"
"$python" "$root/tools/third_party_notices.py" "$build" "$stage/assets/THIRD_PARTY_NOTICES.txt"

# manifest (--env: environment variables SDL sets before the program starts), resources, assets
manifest="$root/android/AndroidManifest.xml"
if [ -n "$app_env" ] || [ $debuggable -eq 1 ] || [ -n "$label" ] || [ -n "$suffix" ]; then
    APP_ENV="$app_env" DEBUGGABLE="$debuggable" LABEL="$label" SUFFIX="$suffix" "$python" -I - "$manifest" "$stage/AndroidManifest.xml" <<'EOF'
import html, os, re, sys
text = open(sys.argv[1], encoding="utf-8").read()
env = [kv.split("=", 1) for kv in os.environ["APP_ENV"].split(";") if "=" in kv]
if env:
    meta = "\n".join(f'        <meta-data android:name="SDL_ENV.{k}" android:value="{html.escape(v)}" />' for k, v in env)
    text = text.replace("    </application>", meta + "\n    </application>")
    print("app environment:", os.environ["APP_ENV"])
if os.environ["DEBUGGABLE"] == "1":
    text, n = re.subn(r"<application(\r?\n)", r'<application\1        android:debuggable="true"\1', text, count=1)
    if not n: sys.exit("could not mark the manifest debuggable")
    print("debuggable test build")
if os.environ["SUFFIX"]:  # (the provider's authority follows the package: two installs can't share one)
    text = text.replace('android:authorities="io.github.gminustwo.mgssnakes.', 'android:authorities="io.github.gminustwo.mgssnakes' + os.environ["SUFFIX"] + '.')
if os.environ["LABEL"]:
    text = text.replace('android:label="@string/app_name"', f'android:label="{html.escape(os.environ["LABEL"])}"')
open(sys.argv[2], "w", encoding="utf-8").write(text)
EOF
    manifest="$stage/AndroidManifest.xml"
fi
link_extra=()
if [ -n "$suffix" ]; then
    pkg="$(sed -n 's/.*package="\([^"]*\)".*/\1/p' "$root/android/AndroidManifest.xml" | head -1)"
    # the classes keep their package (the native code finds them by name); only the application id changes
    link_extra+=(--rename-manifest-package "$pkg$suffix")
    echo "application id $pkg$suffix"
fi
"$bt/aapt2" compile --dir "$root/android/res" -o "$stage/res.zip"
"$bt/aapt2" link -o "$stage/base.apk" -I "$android_jar" --manifest "$manifest" \
    --min-sdk-version "$min_sdk" --target-sdk-version "$target_sdk" --version-code "$version_code" \
    --version-name "$version_name" -A "$stage/assets" "${link_extra[@]}" "$stage/res.zip"

# classes.dex and the library into it (Python's zipfile appends without touching aapt2's entries)
"$python" -I - "$stage/base.apk" "$stage/dex/classes.dex" "$stage/lib/arm64-v8a/libmain.so" <<'EOF'
import sys, zipfile
apk, dex, so = sys.argv[1:4]
with zipfile.ZipFile(apk, "a", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    z.write(dex, "classes.dex")
    z.write(so, "lib/arm64-v8a/libmain.so")
EOF
"$bt/zipalign" -f -p 4 "$stage/base.apk" "$stage/aligned.apk"

# signing
[ -n "$keystore" ] || keystore="$HOME/.android/mgssnakes-release.jks"
pw_file="${keystore%.jks}.password.txt"
if [ ! -f "$keystore" ]; then
    mkdir -p "$(dirname "$keystore")"
    if [ ! -f "$pw_file" ]; then
        (umask 077; "$python" -I -c "import secrets; print(secrets.token_urlsafe(24), end='')" > "$pw_file")
    fi
    echo "creating the signing key $keystore (password in $pw_file; keep both)"
    "$jbin/keytool" -genkeypair -keystore "$keystore" -alias mgssnakes -keyalg RSA -keysize 4096 \
        -validity 36500 -dname "CN=Twin Snakes Recomp" -storepass:file "$pw_file" -keypass:file "$pw_file"
fi
[ -f "$pw_file" ] || die "no password file $pw_file for $keystore"
# (the key's password is the store's: PKCS12, as keytool makes it)
mkdir -p "$(dirname "$out")"
"$bt/apksigner" sign --ks "$keystore" --ks-key-alias mgssnakes --ks-pass "file:$pw_file" --out "$out" "$stage/aligned.apk"
"$bt/apksigner" verify "$out"
printf '%s: %s MB (version %s, code %s)\n' "$out" "$(( $(stat -c %s "$out") / 1048576 ))" "$version_name" "$version_code"

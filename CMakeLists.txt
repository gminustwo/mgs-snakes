cmake_minimum_required(VERSION 3.25)
project(mgs_snakes LANGUAGES C CXX)
if(WIN32)
    enable_language(RC)
endif()
# macOS: Apple Silicon only (memory.cpp's fault handler reads AArch64's exception state)
if(APPLE AND NOT IOS)
    if(CMAKE_OSX_ARCHITECTURES)
        set(_r2_mac_arch "${CMAKE_OSX_ARCHITECTURES}")
    else()
        set(_r2_mac_arch "${CMAKE_SYSTEM_PROCESSOR}")
    endif()
    if(NOT _r2_mac_arch STREQUAL "arm64")
        message(FATAL_ERROR "macOS builds are for Apple Silicon (arm64) only, not ${_r2_mac_arch}")
    endif()
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(R2_DEFS _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
# CMake's RelWithDebInfo for MSVC-style compilers inlines only functions marked inline (/Ob1):
# the bridge's small helpers (vertexSize, isPalette, cmdLength, ...) and Aurora's stayed calls
# on paths taken for every draw. Full inlining, as in Release.
string(REPLACE "/Ob1" "/Ob2" CMAKE_C_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO}")
string(REPLACE "/Ob1" "/Ob2" CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO}")

# --- Aurora (renderer, window, input): extern/aurora, MIT ---------------------------------
# The game's own SDK code runs recompiled, so only Aurora's renderer and platform layer are
# used: no DVD (we read the disc), no THP, no memory card (EXI is ours).
set(AURORA_ENABLE_DVD OFF CACHE BOOL "" FORCE)
set(AURORA_ENABLE_THP OFF CACHE BOOL "" FORCE)
set(AURORA_ENABLE_CARD OFF CACHE BOOL "" FORCE)
set(AURORA_ENABLE_RMLUI OFF CACHE BOOL "" FORCE)
set(AURORA_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(AURORA_ENABLE_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/aurora EXCLUDE_FROM_ALL)

# The game's own main.dol, or the user's disc image (ISO/GCM/RVZ/WIA) it is read from; never
# committed. Defaults to the first that exists of the usual places.
set(_r2_dol_default "${CMAKE_SOURCE_DIR}/orig/GGSEA4/sys/main.dol")
foreach(_c orig/GGSEA4/sys/main.dol orig/GGSEA4.iso orig/GGSEA4.rvz)
    if(EXISTS "${CMAKE_SOURCE_DIR}/${_c}")
        set(_r2_dol_default "${CMAKE_SOURCE_DIR}/${_c}")
        break()
    endif()
endforeach()
set(R2_DOL "${_r2_dol_default}" CACHE FILEPATH "main.dol or disc image of Metal Gear Solid: The Twin Snakes (GGSEA4)")
set(R2_GEN_FILES 96 CACHE STRING "number of generated code files")
# Generated files are large: cap how many compile at once (memory).
set(R2_GEN_JOBS 12 CACHE STRING "parallel compiles of generated code")
set_property(GLOBAL APPEND PROPERTY JOB_POOLS r2gen=${R2_GEN_JOBS})

# Android: the program is a shared library (libmain.so) SDL's Java activity loads; everything
# in it position-independent. The recompiler has to run on the build machine: R2_HOST_RECOMP
# names one built there (tools/build_android.ps1 passes build/windows/mgsrecomp.exe).
if(ANDROID)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()
set(R2_HOST_RECOMP "" CACHE FILEPATH "a recompiler built for the build machine (cross builds: Android)")

# --- recompiler -------------------------------------------------------------------------
add_executable(mgsrecomp
    src/recompiler/main.cpp
    src/recompiler/analysis.cpp
    src/recompiler/flow.cpp
    src/recompiler/emit.cpp
    src/recompiler/ppc.cpp
    src/common/disc_image.cpp)
target_compile_definitions(mgsrecomp PRIVATE ${R2_DEFS})
target_link_libraries(mgsrecomp PRIVATE zstd::libzstd ZLIB::ZLIB)

# disc_compare <a> <b>: check the disc image reader (not built by default)
add_executable(disc_compare EXCLUDE_FROM_ALL src/common/disc_compare.cpp src/common/disc_image.cpp)
target_link_libraries(disc_compare PRIVATE zstd::libzstd ZLIB::ZLIB)

# --- generated code ---------------------------------------------------------------------
# One program holds every release of the game it is built with: USA (GGSEA4, R2_DOL) and, when
# their main.dol and module are found (orig/<ID>: tools/disc_extract.py) or R2_DOL_<ID> names a
# disc image, Europe (GGSPA4) and Japan (GGSJA4). Each is recompiled from its own disc with its own
# config/<ID> (symbols.txt in its own addresses: tools/region_match.py; layout.txt) and the shared
# hook list into gen/<ID> (namespace rt::<ID>); gen/regions.cpp lists them, and the disc the player
# starts decides which one runs (src/runtime/region.cpp). A release not built in is refused.
set(R2_REGIONS_OTHER GGSPA4 GGSJA4)
foreach(_id ${R2_REGIONS_OTHER})
    set(_r2_def "")
    foreach(_c orig/${_id}/main.dol orig/${_id}/sys/main.dol orig/${_id}.iso orig/${_id}.rvz)
        if(EXISTS "${CMAKE_SOURCE_DIR}/${_c}")
            set(_r2_def "${CMAKE_SOURCE_DIR}/${_c}")
            break()
        endif()
    endforeach()
    set(R2_DOL_${_id} "${_r2_def}" CACHE FILEPATH "main.dol (its module next to it) or disc image of The Twin Snakes (${_id}); empty: not built in")
    if(NOT R2_DOL_${_id} AND _r2_def)  # (found since the cache was made)
        set(R2_DOL_${_id} "${_r2_def}" CACHE FILEPATH "main.dol (its module next to it) or disc image of The Twin Snakes (${_id}); empty: not built in" FORCE)
    endif()
endforeach()
set(GEN_DIR "${CMAKE_BINARY_DIR}/gen")
# The USA release's functions come from the decompiled source in decomp/ (tools/decomp.py), if there is a Python and a recent
# clang that knows PowerPC to turn it into the port's code; what it lacks is recompiled, as the other releases are.
set(R2_DECOMP "auto" CACHE STRING "auto: decomp/ if this machine can; OFF: only recompiled code; or a folder: another decompilation, or what tools/decomp.py made on another machine")
set(_r2_decomp "${R2_DECOMP}")
if(R2_DECOMP STREQUAL "auto")
    set(_r2_decomp "${CMAKE_SOURCE_DIR}/decomp")
    if(NOT EXISTS "${_r2_decomp}/src")
        set(_r2_decomp "")
    endif()
elseif(NOT R2_DECOMP)
    set(_r2_decomp "")
endif()
if(_r2_decomp AND NOT EXISTS "${_r2_decomp}/decomp.h")
    find_package(Python3 COMPONENTS Interpreter)
    set(R2_DECOMP_PYTHON "${Python3_EXECUTABLE}" CACHE FILEPATH "the Python that runs tools/decomp.py")
    set(R2_DECOMP_CLANG "" CACHE FILEPATH "a clang that knows PowerPC, for tools/decomp.py (empty: looked for)")
    find_program(_r2_clang clang)
    mark_as_advanced(_r2_clang)
    set(_r2_decomp_clang "")
    file(WRITE "${CMAKE_BINARY_DIR}/decomp_probe.c" "int f(int a) { return a; }\n")
    foreach(_c "${R2_DECOMP_CLANG}" "${_r2_clang}" C:/msys64/ucrt64/bin/clang.exe C:/msys64/clang64/bin/clang.exe
            /opt/homebrew/opt/llvm/bin/clang /usr/local/opt/llvm/bin/clang)
        if(_c AND EXISTS "${_c}")
            # (the options decomp/ is compiled with, and older clangs lack)
            execute_process(COMMAND "${_c}" --target=powerpc-none-eabi -mcpu=750 -mllvm -opt-disable=function-attrs
                    -S -o "${CMAKE_BINARY_DIR}/decomp_probe.s" "${CMAKE_BINARY_DIR}/decomp_probe.c"
                RESULT_VARIABLE _failed OUTPUT_QUIET ERROR_QUIET)
            if(NOT _failed)
                set(_r2_decomp_clang "${_c}")
                break()
            endif()
        endif()
    endforeach()
    if(NOT R2_DECOMP_PYTHON OR NOT _r2_decomp_clang)
        set(_why "decomp/ needs Python 3 and a recent clang that knows PowerPC (R2_DECOMP_PYTHON, R2_DECOMP_CLANG)")
        if(NOT R2_DECOMP STREQUAL "auto")
            message(FATAL_ERROR "${_why}")
        endif()
        message(STATUS "${_why}: the USA release is recompiled too")
        set(_r2_decomp "")
    endif()
endif()
if(_r2_decomp)
    message(STATUS "The USA release's game code: ${_r2_decomp}")
endif()
if(R2_HOST_RECOMP)
    set(_r2_recomp "${R2_HOST_RECOMP}")
    set(_r2_recomp_dep "${R2_HOST_RECOMP}")
elseif(CMAKE_CROSSCOMPILING)
    message(FATAL_ERROR "cross build: set R2_HOST_RECOMP to an mgsrecomp built for this machine")
else()
    set(_r2_recomp mgsrecomp)
    set(_r2_recomp_dep mgsrecomp)
endif()
file(GLOB R2_CONFIG "${CMAKE_SOURCE_DIR}/config/GGSEA4/*.txt")
set(R2_REGIONS GGSEA4)
option(R2_USA_ONLY "Development: only the USA release (a third of the generated code to compile)" OFF)
foreach(_id ${R2_REGIONS_OTHER})
    if(R2_DOL_${_id} AND NOT R2_USA_ONLY)
        list(APPEND R2_REGIONS ${_id})
    endif()
endforeach()
set(GEN_SOURCES "")
math(EXPR _last "${R2_GEN_FILES} - 1")
foreach(_id ${R2_REGIONS})
    set(_dir "${GEN_DIR}/${_id}")
    set(_src "${_dir}/table.cpp")
    foreach(i RANGE ${_last})
        string(LENGTH "${i}" _len)
        if(_len EQUAL 1)
            set(_n "00${i}")
        elseif(_len EQUAL 2)
            set(_n "0${i}")
        else()
            set(_n "${i}")
        endif()
        list(APPEND _src "${_dir}/code_${_n}.cpp")
    endforeach()
    if(_id STREQUAL "GGSEA4")
        set(_dol "${R2_DOL}")
    else()
        set(_dol "${R2_DOL_${_id}}")
    endif()
    file(GLOB _deps "${CMAKE_SOURCE_DIR}/config/${_id}/*.txt")
    list(APPEND _deps ${R2_CONFIG})
    add_custom_command(
        OUTPUT ${_src} "${_dir}/funcs.h"
        COMMAND ${_r2_recomp} "${_dol}" "${CMAKE_SOURCE_DIR}/config/${_id}" "${_dir}" --files ${R2_GEN_FILES} --region ${_id}
                --hooks "${CMAKE_SOURCE_DIR}/config/GGSEA4/hooks.txt"
        DEPENDS ${_r2_recomp_dep} "${_dol}" ${_deps}
        COMMENT "Recompiling the game (${_id})"
        VERBATIM)
    list(APPEND GEN_SOURCES ${_src})
    # The USA release's functions from the decompilation instead of recompiled ones: tools/decomp.py
    if(_r2_decomp AND _id STREQUAL "GGSEA4")
        set(_dsrc "${_dir}/decomp_data.cpp")
        foreach(i RANGE 47)
            if(i LESS 10)
                list(APPEND _dsrc "${_dir}/decomp_0${i}.cpp")
            else()
                list(APPEND _dsrc "${_dir}/decomp_${i}.cpp")
            endif()
        endforeach()
        if(EXISTS "${_r2_decomp}/decomp.h")
            # made already (its decomp*.cpp, decomp.h and interface.txt): only for the same interface
            string(REPLACE "${_dir}/" "${_r2_decomp}/" _dgot "${_dsrc}")
            list(APPEND _dgot "${_r2_decomp}/decomp.h")
            add_custom_command(
                OUTPUT ${_dsrc} "${_dir}/decomp.h"
                COMMAND "${CMAKE_COMMAND}" -E compare_files --ignore-eol "${_r2_decomp}/interface.txt" "${_dir}/interface.txt"
                COMMAND "${CMAKE_COMMAND}" -E copy ${_dgot} "${_dir}"
                DEPENDS "${_dir}/funcs.h" ${_dgot} "${_r2_decomp}/interface.txt"
                COMMENT "Taking the functions made from the decompilation"
                VERBATIM)
        else()
            file(GLOB_RECURSE _ddeps CONFIGURE_DEPENDS "${_r2_decomp}/src/*" "${_r2_decomp}/include/*" "${_r2_decomp}/config/*" "${_r2_decomp}/tools/*.py")
            add_custom_command(
                OUTPUT ${_dsrc} "${_dir}/decomp.h"
                COMMAND "${R2_DECOMP_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/decomp.py" "${_r2_decomp}" "${_dir}"
                    --keep "${CMAKE_SOURCE_DIR}/config/GGSEA4/decomp_keep.txt" --clang "${_r2_decomp_clang}" ${R2_DECOMP_ARGS}
                DEPENDS "${_dir}/funcs.h" tools/decomp.py ${_ddeps}
                COMMENT "Building the game's functions from the decompilation"
                VERBATIM)
        endif()
        list(APPEND GEN_SOURCES ${_dsrc})
        # (funcs.h includes decomp.h when it is there: the recompiled files wait for it)
        set_source_files_properties(${_src} PROPERTIES OBJECT_DEPENDS "${_dir}/decomp.h")
    endif()
endforeach()
message(STATUS "Releases built in: ${R2_REGIONS}")
list(LENGTH R2_REGIONS _r2_nregions)
set(_r2_regions_cpp "// Generated by CMake: the releases of the game built into this program (USA first).\n#include \"table.h\"\n\nnamespace rt {\n")
foreach(_id ${R2_REGIONS})
    string(APPEND _r2_regions_cpp "extern const RegionCode g_region_${_id};\n")
endforeach()
string(APPEND _r2_regions_cpp "const RegionCode* const g_regions[] = {")
foreach(_id ${R2_REGIONS})
    string(APPEND _r2_regions_cpp "&g_region_${_id}, ")
endforeach()
string(APPEND _r2_regions_cpp "};\nconst u32 g_regionCount = ${_r2_nregions};\n}  // namespace rt\n")
file(WRITE "${GEN_DIR}/regions.cpp.new" "${_r2_regions_cpp}")
configure_file("${GEN_DIR}/regions.cpp.new" "${GEN_DIR}/regions.cpp" COPYONLY)  # (rewritten only when it changes)
list(APPEND GEN_SOURCES "${GEN_DIR}/regions.cpp")

add_library(r2game STATIC ${GEN_SOURCES})
set_target_properties(r2game PROPERTIES JOB_POOL_COMPILE r2gen)
target_compile_definitions(r2game PRIVATE ${R2_DEFS})
target_include_directories(r2game PUBLIC src/runtime "${GEN_DIR}")
if(MSVC)
    # clang-cl: generated code is huge and full of labels. Its debug information holds function names
    # and line numbers only (all the stall and crash reports read), lines of inlined helpers counted
    # to the generated line that uses them: with everything the PDB in the download grew by ~150 MB
    # a release of the game, now by ~10.
    target_compile_options(r2game PRIVATE /O2 -Wno-unused-label -Wno-unused-variable -Wno-unused-but-set-variable
        -fno-strict-aliasing /GS- /clang:-gline-tables-only /clang:-gno-inline-line-tables)
elseif(ANDROID OR APPLE)
    # Android and macOS (AArch64, position-independent): no stack protector either (as below)
    target_compile_options(r2game PRIVATE -O2 -Wno-unused-label -Wno-unused-variable -Wno-unused-but-set-variable
        -fno-strict-aliasing -fno-stack-protector)
else()
    # Linux (clang): as for Windows - no stack protector (save states keep host stacks, whose
    # canaries differ per process), no CET (rt_longjmp jumps without the shadow stack), not
    # position-independent (the exe sits at a fixed address)
    target_compile_options(r2game PRIVATE -O2 -Wno-unused-label -Wno-unused-variable -Wno-unused-but-set-variable
        -fno-strict-aliasing -fno-stack-protector -fcf-protection=none -fno-pie)
endif()
# R2_ARCH: the x86-64 level the game and runtime code are compiled for. x86-64-v3 (Haswell /
# Zen and later: AVX2, FMA, MOVBE, BMI2, LZCNT) makes the PowerPC's fused multiply-adds one
# instruction instead of a call into the C library and big-endian loads/stores one MOVBE.
# Floating-point contraction stays off: the game's separate multiplies and adds round as on
# the GameCube. Empty: the compiler's baseline (any x86-64; ARM builds: always the baseline).
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    set(R2_ARCH "x86-64-v3" CACHE STRING "x86-64 level for the game and runtime code (empty: baseline)")
else()
    set(R2_ARCH "" CACHE STRING "x86-64 level for the game and runtime code (empty: baseline)")
endif()
if(R2_ARCH)
    if(MSVC)
        set(_r2_arch "/clang:-march=${R2_ARCH}")
    else()
        set(_r2_arch "-march=${R2_ARCH}")
    endif()
endif()
# (clang-cl takes clang's own options behind /clang:; without it the option was ignored)
if(MSVC)
    set(_r2_fp "/clang:-ffp-contract=off")
else()
    set(_r2_fp "-ffp-contract=off")
endif()
target_compile_options(r2game PRIVATE ${_r2_arch} ${_r2_fp})
# (square roots inline, not through the C library for errno's sake)
if(MSVC)
    target_compile_options(r2game PRIVATE /clang:-fno-math-errno)
else()
    target_compile_options(r2game PRIVATE -fno-math-errno)
endif()
# Guest memory mapped directly on Linux x86-64 (src/runtime/ctx.h R2_FASTMEM, vm.cpp); OFF: the
# software TLB of the other platforms there too (R2_RWATCH needs it).
option(R2_FASTMEM "Linux x86-64: map the game's virtual memory directly" ON)
# R2_WATCH / R2_WATCH_VALUE in the recompiled code: a check at every store, so only in builds for it
option(R2_DEBUG_STORES "recompiled code reports its stores to R2_WATCH" OFF)
set(_r2_mem_defs "")
if(NOT R2_FASTMEM)
    list(APPEND _r2_mem_defs R2_NO_FASTMEM=1)
endif()
if(R2_DEBUG_STORES)
    list(APPEND _r2_mem_defs R2_STORE_WATCH=1)
endif()
if(_r2_decomp)
    list(APPEND _r2_mem_defs R2_DECOMP=1)
endif()
target_compile_definitions(r2game PUBLIC ${_r2_mem_defs})

# --- rcheevos (RetroAchievements client): extern/rcheevos, MIT ------------------------------
file(GLOB R2_RCHEEVOS_SOURCES
    extern/rcheevos/src/rapi/*.c
    extern/rcheevos/src/rcheevos/*.c
    extern/rcheevos/src/rhash/*.c)
add_library(rcheevos STATIC ${R2_RCHEEVOS_SOURCES}
    extern/rcheevos/src/rc_client.c
    extern/rcheevos/src/rc_compat.c
    extern/rcheevos/src/rc_util.c
    extern/rcheevos/src/rc_version.c)
target_include_directories(rcheevos PUBLIC extern/rcheevos/include)
target_compile_definitions(rcheevos PUBLIC RC_CLIENT_SUPPORTS_HASH PRIVATE _CRT_SECURE_NO_WARNINGS)

# --- runtime ----------------------------------------------------------------------------
set(R2_RUNTIME_SOURCES
    src/runtime/main.cpp
    src/runtime/boot.cpp
    src/runtime/memory.cpp
    src/runtime/cpu.cpp
    src/runtime/events.cpp
    src/runtime/threads.cpp
    src/runtime/sjlj.cpp
    src/runtime/vm.cpp
    src/runtime/interp.cpp
    src/runtime/profiler.cpp
    src/runtime/audio.cpp
    src/runtime/hle_musyx.cpp
    src/runtime/region.cpp
    src/common/disc_image.cpp
    src/common/disc_merge.cpp
    src/common/cast_model.cpp
    src/common/cast_files.cpp
    src/common/cast_mgs2.cpp src/common/cast_mgs3.cpp
    src/common/cast_draw.cpp
    src/common/cast_gltf.cpp extern/meshoptimizer/simplifier.cpp
    src/runtime/hw/musyx_dsp.cpp
    src/runtime/hw/ax_dsp.cpp
    src/runtime/log_writer.cpp
    src/runtime/sysinfo.cpp
    src/runtime/hle_os.cpp
    src/runtime/hle_zlib.cpp
    src/runtime/hw/hw.cpp
    src/runtime/hw/gx_fifo.cpp
    src/runtime/gfx/gx_bridge.cpp
    src/runtime/gfx/tex_dump.cpp
    src/runtime/gfx/button_icons.cpp
    src/runtime/gfx/prompt_text.cpp
    src/runtime/gfx/hdr_layer.cpp
    src/runtime/gfx/dlss.cpp
    src/runtime/input.cpp
    src/runtime/gyro.cpp
    src/runtime/settings.cpp
    src/runtime/hle_game.cpp
    src/runtime/game_text.cpp
    src/runtime/character_swap.cpp
    src/runtime/characters.cpp
    src/runtime/fps_mode.cpp
    src/runtime/coop.cpp
    src/runtime/coop_net.cpp
    src/runtime/netrelay.cpp
    src/runtime/mods.cpp
    src/runtime/codes.cpp
    src/runtime/code_patch.cpp
    src/runtime/file_mods.cpp
    src/runtime/mod_store.cpp
    src/runtime/mod_features.cpp
    src/runtime/card_image.cpp
    src/runtime/dolphin_import.cpp
    src/runtime/gfx/menu.cpp
    src/runtime/gfx/touch.cpp
    src/runtime/savestate.cpp
    src/runtime/hotkeys.cpp
    src/runtime/achievements.cpp
    src/runtime/cpu_speed.cpp
    src/runtime/discord.cpp
    src/runtime/ra_web_login.cpp
    src/runtime/http.cpp
    src/runtime/update.cpp
    src/runtime/save_sync.cpp
    src/runtime/recomp_saves_client.cpp
    src/runtime/recomp_saves_sync.cpp)
# The save sync's client (recomp_saves_client.cpp, copied unchanged from the recomp-saves project)
# is C++17: as C++20 it does not compile with clang and libstdc++ (Linux)
if(MSVC)
    set(_r2_cxx17 /std:c++17)
else()
    set(_r2_cxx17 -std=c++17)
endif()
set_source_files_properties(src/runtime/recomp_saves_client.cpp PROPERTIES COMPILE_OPTIONS "${_r2_cxx17}")
if(ANDROID)
    add_library(mgs_snakes SHARED ${R2_RUNTIME_SOURCES})
    set_target_properties(mgs_snakes PROPERTIES OUTPUT_NAME main)  # libmain.so, what SDLActivity loads
else()
    add_executable(mgs_snakes ${R2_RUNTIME_SOURCES})
endif()
target_include_directories(mgs_snakes PRIVATE src/runtime "${GEN_DIR}" extern/aurora/lib)
# NVIDIA DLSS (src/runtime/gfx/dlss.cpp; Windows, Direct3D 12): NVIDIA's DLSS SDK (NVIDIA RTX SDKs
# license: never committed) from R2_DLSS_SDK - include/, lib/nvsdk_ngx_d.lib, bin/nvngx_dlss.dll,
# LICENSE.txt (tools/fetch_dlss.ps1 puts them in build/deps_src/dlss_sdk). nvngx_dlss.dll goes next to
# the program. Without the SDK the build has no DLSS.
if(WIN32)
    set(R2_DLSS_SDK "${CMAKE_SOURCE_DIR}/build/deps_src/dlss_sdk" CACHE PATH "NVIDIA DLSS SDK files (include, lib, bin)")
    if(EXISTS "${R2_DLSS_SDK}/include/nvsdk_ngx.h" AND EXISTS "${R2_DLSS_SDK}/lib/nvsdk_ngx_d.lib"
       AND EXISTS "${R2_DLSS_SDK}/bin/nvngx_dlss.dll")
        target_compile_definitions(mgs_snakes PRIVATE R2_DLSS=1)
        target_include_directories(mgs_snakes PRIVATE "${R2_DLSS_SDK}/include")
        target_link_libraries(mgs_snakes PRIVATE "${R2_DLSS_SDK}/lib/nvsdk_ngx_d.lib" d3d12 dxgi)
        configure_file("${R2_DLSS_SDK}/bin/nvngx_dlss.dll" "${CMAKE_BINARY_DIR}/nvngx_dlss.dll" COPYONLY)
        message(STATUS "DLSS: on (${R2_DLSS_SDK})")
    else()
        message(STATUS "DLSS: off (no NVIDIA DLSS SDK in ${R2_DLSS_SDK}: tools/fetch_dlss.ps1)")
    endif()
endif()
# HDR on Vulkan (src/vk_hdr_layer): the port's own Vulkan layer, next to the program with its manifest
# (main.cpp points the Vulkan loader at it). Linux (the Steam Deck too) and Windows (when Vulkan is
# used); headers only: the Vulkan SDK on Windows, libvulkan-dev on Linux.
if(WIN32 OR (UNIX AND NOT APPLE AND NOT ANDROID))
    find_path(R2_VULKAN_INCLUDE vulkan/vk_layer.h
        HINTS "$ENV{VULKAN_SDK}/Include" "$ENV{VULKAN_SDK}/include" /usr/include /usr/local/include)
    if(R2_VULKAN_INCLUDE)
        add_library(tsr_hdr_layer SHARED src/vk_hdr_layer/vk_hdr_layer.cpp)
        target_include_directories(tsr_hdr_layer PRIVATE "${R2_VULKAN_INCLUDE}")
        target_compile_features(tsr_hdr_layer PRIVATE cxx_std_17)
        set_target_properties(tsr_hdr_layer PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}" LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
            CXX_VISIBILITY_PRESET hidden)
        if(WIN32)
            set(R2_HDR_LAYER_LIB ".\\\\tsr_hdr_layer.dll")
        else()
            set(R2_HDR_LAYER_LIB "./libtsr_hdr_layer.so")
        endif()
        configure_file(src/vk_hdr_layer/tsr_hdr_layer.json.in "${CMAKE_BINARY_DIR}/tsr_hdr_layer.json" @ONLY)
        add_dependencies(mgs_snakes tsr_hdr_layer)
    else()
        message(STATUS "No Vulkan headers (vulkan/vk_layer.h): no HDR on Vulkan")
    endif()
endif()
# The build's git commit for the session log (tools/build_info.cmake, every build; rewritten only
# when it changed)
set(R2_BUILD_INFO_DIR "${CMAKE_BINARY_DIR}/build_info")
add_custom_target(r2_build_info ALL
    COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR} -DOUT=${R2_BUILD_INFO_DIR}/build_info.h
            -P ${CMAKE_SOURCE_DIR}/tools/build_info.cmake
    BYPRODUCTS ${R2_BUILD_INFO_DIR}/build_info.h)
add_dependencies(mgs_snakes r2_build_info)
target_include_directories(mgs_snakes PRIVATE "${R2_BUILD_INFO_DIR}")
# The version (VERSION: bumped for each release) and whether this is a release build (the
# downloads: -DR2_RELEASE=ON): only those replace themselves with a newer release (update.cpp).
file(STRINGS "${CMAKE_SOURCE_DIR}/VERSION" R2_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/VERSION")
option(R2_RELEASE "a release build: installs newer releases itself" OFF)
set(_r2_update_defs "R2_VERSION=\"${R2_VERSION}\"")
if(R2_RELEASE)
    list(APPEND _r2_update_defs R2_RELEASE_BUILD=1)
endif()
# An x86-64 build for the baseline (-DR2_ARCH=; issue #9: CPUs without AVX2): its downloads are the
# "compat" ones (-windows-x64-compat.zip, -x86_64-compat.AppImage), and it updates from those
if(NOT R2_ARCH AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    list(APPEND _r2_update_defs R2_COMPAT_BUILD=1)
endif()
set_source_files_properties(src/runtime/update.cpp PROPERTIES COMPILE_DEFINITIONS "${_r2_update_defs}")
# Discord (discord.cpp): Twin Snakes Decomp's application on Discord's developer portal, for Rich
# Presence; the project's page (a "Get Twin Snakes Decomp" button) and a server's invite (a "Join
# the Discord" button)
set(R2_DISCORD_APP_ID "1576039299974045806" CACHE STRING "Discord application ID for Rich Presence (empty: no Rich Presence)")
set(R2_DISCORD_PROJECT_URL "https://github.com/gminustwo/mgs-snakes" CACHE STRING "Twin Snakes Decomp's page for the presence's button (empty: no button)")
set(R2_DISCORD_INVITE "https://discord.gg/8ZPcu2gJpM" CACHE STRING "a Discord server's invite for the presence's button (empty: no button)")
set_source_files_properties(src/runtime/discord.cpp PROPERTIES COMPILE_DEFINITIONS
                            "R2_DISCORD_APP_ID=\"${R2_DISCORD_APP_ID}\";R2_DISCORD_PROJECT_URL=\"${R2_DISCORD_PROJECT_URL}\";R2_DISCORD_INVITE=\"${R2_DISCORD_INVITE}\"")
# Program icon: your own res/icon.ico (not in the repository) when it exists, else Twin Snakes Decomp's
# own res/mgs_snakes.ico (no game artwork; what public builds use: -DR2_ICON=res/mgs_snakes.ico).
if(EXISTS "${CMAKE_SOURCE_DIR}/res/icon.ico")
    set(_r2_icon_default "${CMAKE_SOURCE_DIR}/res/icon.ico")
else()
    set(_r2_icon_default "${CMAKE_SOURCE_DIR}/res/mgs_snakes.ico")
endif()
set(R2_ICON "${_r2_icon_default}" CACHE FILEPATH "program icon (.ico, Windows)")
if(WIN32 AND R2_ICON)
    get_filename_component(_r2_icon "${R2_ICON}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
    if(EXISTS "${_r2_icon}")
        configure_file(res/mgs_snakes.rc.in "${CMAKE_BINARY_DIR}/mgs_snakes.rc" @ONLY)
        target_sources(mgs_snakes PRIVATE "${CMAKE_BINARY_DIR}/mgs_snakes.rc")
        set_source_files_properties("${CMAKE_BINARY_DIR}/mgs_snakes.rc" PROPERTIES OBJECT_DEPENDS "${_r2_icon}")
        target_compile_definitions(mgs_snakes PRIVATE R2_HAS_ICON=1)
    endif()
endif()
target_compile_definitions(mgs_snakes PRIVATE ${R2_DEFS})
target_compile_options(mgs_snakes PRIVATE ${_r2_arch} ${_r2_fp})
target_link_libraries(mgs_snakes PRIVATE r2game aurora::core aurora::gx aurora::vi aurora::pad xxHash::xxhash zstd::libzstd
    ZLIB::ZLIB rcheevos PNG::PNG nlohmann_json::nlohmann_json)
# Online co-op's transport (netrelay.cpp): libdatachannel over Mbed TLS, built once by
# tools/build_netdeps.ps1 (Windows) / tools/build_netdeps.sh. Not there: the build has no online co-op.
if(WIN32)
    set(_r2_netdeps_default "${CMAKE_SOURCE_DIR}/build/netdeps-win")
elseif(ANDROID)
    set(_r2_netdeps_default "${CMAKE_SOURCE_DIR}/build/netdeps-android")
elseif(APPLE)
    set(_r2_netdeps_default "${CMAKE_SOURCE_DIR}/build/netdeps-macos")
else()
    set(_r2_netdeps_default "${CMAKE_SOURCE_DIR}/build/netdeps-linux")
endif()
set(R2_NETDEPS "${_r2_netdeps_default}" CACHE PATH "online co-op's libraries (tools/build_netdeps.*)")
if(EXISTS "${R2_NETDEPS}/include/rtc/rtc.hpp")
    set_source_files_properties(src/runtime/netrelay.cpp PROPERTIES
        COMPILE_DEFINITIONS "NET_WEBRTC;RTC_STATIC" INCLUDE_DIRECTORIES "${R2_NETDEPS}/include")
    set(_r2_net_libs "")
    foreach(_l datachannel juice usrsctp mbedtls mbedx509 mbedcrypto)
        if(WIN32)
            list(APPEND _r2_net_libs "${R2_NETDEPS}/lib/${_l}.lib")
        else()
            list(APPEND _r2_net_libs "${R2_NETDEPS}/lib/lib${_l}.a")
        endif()
    endforeach()
    target_link_libraries(mgs_snakes PRIVATE ${_r2_net_libs})
    if(WIN32)
        target_link_libraries(mgs_snakes PRIVATE bcrypt crypt32)
    endif()
    message(STATUS "Online co-op: ${R2_NETDEPS}")
else()
    message(STATUS "Online co-op: left out (no ${R2_NETDEPS}: tools/build_netdeps.ps1 / .sh)")
endif()
if(WIN32)
    target_link_libraries(mgs_snakes PRIVATE winmm dbghelp winhttp ws2_32 iphlpapi dxgi)
elseif(ANDROID)
    # Android: position-independent (the system puts the library anywhere: a save state from an
    # earlier session has its addresses moved, savestate.h), no stack protector (as the generated code), segments aligned
    # for devices with 16 KiB pages. The C++ runtime is linked in (ANDROID_STL=c++_static).
    target_compile_options(mgs_snakes PRIVATE -fno-strict-aliasing -fno-stack-protector)
    # -Bsymbolic: the program's calls to its own functions go straight there. Without it a shared
    # library calls each one through a stub that loads its address (another library could replace it) -
    # 42,000 game functions, in 380 MB of code where the stubs themselves are out of a branch's reach.
    target_link_options(mgs_snakes PRIVATE -Wl,-z,max-page-size=16384 -Wl,--no-undefined -Wl,-Bsymbolic)
    target_link_libraries(mgs_snakes PRIVATE android log dl)
elseif(APPLE)
    # macOS: position-independent (the arm64 loader requires it; save states then load only
    # within a session), no stack protector (as the generated code), a 16 MiB
    # main-thread stack as on Windows. Built as Twin Snakes Decomp.app (tools/build_macos.sh).
    target_compile_options(mgs_snakes PRIVATE -fno-strict-aliasing -fno-stack-protector)
    target_link_options(mgs_snakes PRIVATE -Wl,-stack_size,0x1000000)
    set_target_properties(mgs_snakes PROPERTIES
        MACOSX_BUNDLE TRUE
        OUTPUT_NAME "Twin Snakes Decomp"
        MACOSX_BUNDLE_BUNDLE_NAME "Twin Snakes Decomp"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.gminustwo.mgssnakes"
        MACOSX_BUNDLE_BUNDLE_VERSION "${R2_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${R2_VERSION}"
        MACOSX_BUNDLE_ICON_FILE "mgs_snakes.icns"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/res/Info.plist.in")
    if(EXISTS "${CMAKE_SOURCE_DIR}/res/mgs_snakes.icns")
        target_sources(mgs_snakes PRIVATE res/mgs_snakes.icns)
        set_source_files_properties(res/mgs_snakes.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    endif()
else()
    # Not a position-independent executable (save states hold return addresses into it, as
    # /DYNAMICBASE:NO on Windows); names in the dynamic symbol table for crash call stacks; the
    # C++ runtime linked in (the Steam Deck's own libstdc++ may be older than the build's);
    # libraries found next to it (an AppImage's usr/lib, or the build tree's).
    target_compile_options(mgs_snakes PRIVATE -fno-strict-aliasing -fno-stack-protector -fcf-protection=none -fno-pie)
    target_link_options(mgs_snakes PRIVATE -no-pie -rdynamic -static-libstdc++ -static-libgcc)
    set_target_properties(mgs_snakes PROPERTIES INSTALL_RPATH "$ORIGIN/../lib" BUILD_RPATH_USE_ORIGIN ON)
    target_link_libraries(mgs_snakes PRIVATE dl pthread)
endif()
if(MSVC)
    # /GS-: save states keep the guest threads' host stacks, also into a later session, whose
    # stack cookies differ (the generated code is built without them too)
    target_compile_options(mgs_snakes PRIVATE -fno-strict-aliasing /GS-)
    # GUI subsystem (no console window), still entering through main(). No ASLR: those stacks
    # hold return addresses into the exe (savestate.h).
    target_link_options(mgs_snakes PRIVATE /STACK:16777216 /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /DYNAMICBASE:NO)
    # UTF-8 as the process code page (Windows 10 1903+): fopen and the A functions take the
    # UTF-8 paths SDL gives (the program's folder, which may be anywhere: portable user folder)
    target_sources(mgs_snakes PRIVATE res/mgs_snakes.manifest)
    # A CPU without R2_ARCH's instructions gets a message box instead of a silent crash: the check
    # is compiled for the baseline and runs before anything else (cpu_check.cpp)
    if(R2_ARCH AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
        target_sources(mgs_snakes PRIVATE src/runtime/cpu_check.cpp)
        set_source_files_properties(src/runtime/cpu_check.cpp PROPERTIES
            COMPILE_OPTIONS "/clang:-march=x86-64" COMPILE_DEFINITIONS R2_CPU_CHECK=1)
        target_link_options(mgs_snakes PRIVATE /INCLUDE:r2CpuCheck)
    endif()
endif()

# Dawn and SDL3 are DLLs on Windows: copy them next to the executable.
if(WIN32)
    include(extern/aurora/cmake/AuroraCopyRuntimeDLLs.cmake)
    aurora_copy_runtime_dlls(mgs_snakes)
endif()

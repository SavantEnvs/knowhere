#!/usr/bin/env bash
# mayhem/build.sh — build knowhere (sanitized, via conan+cmake) and the fuzz harnesses + selftest.
# Offline: every conan dependency is pre-built into $CONAN_HOME (/opt/toolchains/conan) and milvus-common
# (which knowhere's CMake would FetchContent) is pre-cloned under /opt/toolchains/deps (see mayhem/Dockerfile).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${CONAN_HOME:=/opt/toolchains/conan}"
: "${MILVUS_COMMON_REV:=2d0a6d5bf253add848bb41282f2f4dd8e834d6c9}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS SRC STANDALONE_FUZZ_MAIN CONAN_HOME
export PATH=/opt/toolchains/conan-venv/bin:$PATH
export MILVUS_COMMON_SRC=/opt/toolchains/deps/milvus-common-${MILVUS_COMMON_REV}/src
# UBSan `vptr` relaxed (only that check; ASan and every other UBSan check stay halting): knowhere's flat.cc
# downcasts faiss::IndexFlatL2 to its vendored faiss::cppcontrib::knowhere::IndexFlat on every FLAT
# Deserialize, so the check fires on a valid index and would hide everything behind it.
[ -z "$SANITIZER_FLAGS" ] || SANITIZER_FLAGS="$SANITIZER_FLAGS -fno-sanitize=vptr"
export SANITIZER_FLAGS
cd "$SRC"

# conan conf lists, e.g. ["-fsanitize=address", "-g"]
flag_list() { local out="" f; for f in "$@"; do out+="\"$f\", "; done; echo "[${out%, }]"; }
FL=$(flag_list $SANITIZER_FLAGS $DEBUG_FLAGS)
LFL=$(flag_list $SANITIZER_FLAGS)
CONAN_ARGS=(-of build -s compiler.libcxx=libstdc++11 -s build_type=Release -s compiler.cppstd=20 -s:b compiler.cppstd=20
            -o '&:with_diskann=False' -c tools.build:jobs="$MAYHEM_JOBS"
            -c "tools.build:cflags=$FL" -c "tools.build:cxxflags=$FL"
            -c "tools.build:sharedlinkflags=$LFL" -c "tools.build:exelinkflags=$LFL")

conan install . "${CONAN_ARGS[@]}" --no-remote
# Configure + build knowhere straight with cmake and conan's generated toolchain (`conan build` would
# regenerate the toolchain and could not take the FetchContent overrides below). knowhere FetchContent's
# milvus-common: point it at the pre-cloned pinned source and stay disconnected.
cmake -S . -B build/Release -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE="$SRC/build/Release/generators/conan_toolchain.cmake" \
      -DWITH_CCACHE=OFF -DCMAKE_C_COMPILER_LAUNCHER= -DCMAKE_CXX_COMPILER_LAUNCHER= -DFETCHCONTENT_SOURCE_DIR_MILVUS-COMMON="$MILVUS_COMMON_SRC" \
      -DFETCHCONTENT_FULLY_DISCONNECTED=ON
cmake --build build/Release -j"$MAYHEM_JOBS"

# Harnesses, standalone reproducers and the selftest, against the built libknowhere.so.
cmake -S mayhem/cmake -B build/mayhem -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE="$SRC/build/Release/generators/conan_toolchain.cmake" \
      -DLSAN_OFF_SRC="$SRC/mayhem/lsan_off.cc" -DCMAKE_POLICY_DEFAULT_CMP0091=NEW -DCMAKE_C_COMPILER_LAUNCHER= -DCMAKE_CXX_COMPILER_LAUNCHER=
cmake --build build/mayhem -j"$MAYHEM_JOBS"

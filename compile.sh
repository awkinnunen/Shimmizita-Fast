#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
if [[ -n ${TC:-} ]]; then export PATH="$TC/bin:$PATH"; fi
cxx=${CXX:-aarch64-linux-gnu-g++}
strip=${STRIP:-${cxx%g++}strip}
flags=(-std=c++14 -mcpu=cortex-a35 -Iinclude -O3 -fno-math-errno -ffp-contract=fast -fvisibility=hidden -fvisibility-inlines-hidden -fPIC -g -Wall -Wextra)
if [[ -n ${ZIG:-} ]]; then
    # Release toolchain. Use the same headers and runtime as the target linker.
    sys="${TC:?Set TC to the Bootlin AArch64 GCC 6.4 toolchain root}/aarch64-buildroot-linux-gnu"
    inc="$sys/include/c++/6.4.0"
    "$ZIG" clang --target=aarch64-linux-gnu --sysroot="$sys/sysroot" -nostdinc++ \
        -isystem "$(dirname "$ZIG")/lib/include" -isystem "$inc" -isystem "$inc/aarch64-buildroot-linux-gnu" \
        -isystem "$inc/backward" "${flags[@]}" -c src/shimmizita.cpp -o build/fast.o
else
    "$cxx" "${flags[@]}" -c src/shimmizita.cpp -o build/fast.o
fi
"$cxx" -mcpu=cortex-a35 -shared -Wl,--no-undefined,-z,now,-z,relro -o build/fast.dbg build/fast.o -lm
"$strip" -s -o build/fast.so build/fast.dbg
readelf -h build/fast.so | grep AArch64
readelf -Ws build/fast.so | grep -w lv2_descriptor
readelf -V build/fast.so | grep -oE 'GLIBC_[0-9.]+' | sort -Vu | awk -F. '{print} $1!="GLIBC_2" || $2>27{exit 1}'
"$cxx" -std=c++14 -mcpu=cortex-a35 -O2 -Iinclude tests/bench.cpp -ldl -o build/bench
python3 lv2/metadata.py
sha256sum build/fast.so

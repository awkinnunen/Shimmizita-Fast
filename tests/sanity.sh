#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
"${HOST_CXX:-g++}" -std=c++14 -Iinclude -O1 -g -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all tests/sanity.cpp -o build/sanity
build/sanity

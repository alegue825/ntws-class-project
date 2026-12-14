#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"

CXX="${CXX:-g++}"
CXXFLAGS="-std=c++17 -Wall -Wextra -Wpedantic -O2 -Isrc"

mkdir -p build build/tests

mapfile -t SRCS < <(find src -name '*.cpp' | sort)

if [ "${#SRCS[@]}" -eq 0 ]; then
    echo "[compile] Error: no .cpp files found in src/" >&2
    exit 1
fi

echo "[compile] Compiling ${#SRCS[@]} source file(s) with $CXX..."
"$CXX" $CXXFLAGS "${SRCS[@]}" -o build/ntws
echo "[compile] Built build/ntws successfully."

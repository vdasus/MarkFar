#!/usr/bin/env bash
# Builds MarkFar (x64) with llvm-mingw and, under WSL, installs it into the
# Far user profile. Usage: ./build.sh [noinstall|test]
# test: builds out/tests.exe and, under WSL, runs it; installs nothing.
# Compiler: x86_64-w64-mingw32-clang++ on PATH, or llvm-mingw in ~/.local/opt.
set -euo pipefail
cd "$(dirname "$0")"

CXX=x86_64-w64-mingw32-clang++
if ! command -v "$CXX" >/dev/null; then
  for d in "$HOME"/.local/opt/llvm-mingw-*/bin; do PATH="$d:$PATH"; done
fi
command -v "$CXX" >/dev/null || { echo "llvm-mingw not found (see docs/dev-install.md)"; exit 1; }

OUT=out/MarkFar
mkdir -p "$OUT" out/obj
CC=${CXX%++}
"$CC" -std=c11 -O2 -DMD4C_USE_UTF16 -c third_party/md4c/md4c.c -o out/obj/md4c.o
"$CXX" -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -municode -DUNICODE -D_UNICODE -Isdk \
  -shared -static -s -o "$OUT/MarkFar.dll" src/*.cpp src/markfar.def out/obj/md4c.o
mkdir -p "$OUT/hrc" && cp hrc/markfar.hrc "$OUT/hrc/"
VERSION=$(awk '/MARKFAR_VERSION_(MAJOR|MINOR|PATCH)/ {v = v (v == "" ? "" : ".") $3} END {print v}' src/version.hpp | tr -d '\r')
cp lng/*.lng "$OUT/"
for f in hlf/*.hlf; do sed "s/@VERSION@/$VERSION/" "$f" > "$OUT/$(basename "$f")"; done
echo "Built $OUT/MarkFar.dll $VERSION"

[[ "${1:-}" == noinstall ]] && exit 0
if [[ "${1:-}" == test ]]; then
  # Release notes: the section of this version in CHANGELOG.md.
  tr -d '\r' < CHANGELOG.md | awk -v h="## $VERSION" '/^## / {on = ($0 == h); next} on' > out/notes.md
  grep -q '[^[:space:]]' out/notes.md || { echo "CHANGELOG.md has no section \"## $VERSION\"."; exit 1; }
  "$CXX" -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -municode -DUNICODE -D_UNICODE -Isdk \
    -static -s -o out/tests.exe tests/tests.cpp src/render.cpp out/obj/md4c.o
  command -v powershell.exe >/dev/null || { echo "Built out/tests.exe; run it on Windows."; exit 0; }
  ./out/tests.exe "$(wslpath -w "$PWD/$OUT/MarkFar.dll")"
  exit
fi
command -v powershell.exe >/dev/null || exit 0   # not WSL: build only

# MARKFAR_DEST (a WSL path) overrides the target, e.g. for a portable Far.
if [[ -z "${MARKFAR_DEST:-}" ]]; then
  APPDATA_WIN=$(powershell.exe -NoProfile -Command '$env:APPDATA' | tr -d '\r')
  MARKFAR_DEST="$(wslpath "$APPDATA_WIN")/Far Manager/Profile/Plugins/MarkFar"
fi
mkdir -p "$MARKFAR_DEST"
cp -r "$OUT"/* "$MARKFAR_DEST/" || { echo "Install failed: close Far Manager and run build.sh again."; exit 1; }
echo "Installed to $(wslpath -w "$MARKFAR_DEST")"

#!/usr/bin/env bash
# Builds MarkFar with llvm-mingw and, under WSL, installs it into the
# Far user profile. Usage: ./build.sh [noinstall|test]
# test: builds out/tests.exe and, under WSL, runs it; installs nothing.
# MARKFAR_ARCH=arm64 builds for ARM64 into out/arm64; it never installs or runs
# the tests, because the build machine is x64.
# Compiler: <arch>-w64-mingw32-clang++ on PATH, or llvm-mingw in ~/.local/opt.
set -euo pipefail
cd "$(dirname "$0")"

ARCH=${MARKFAR_ARCH:-x64}
case "$ARCH" in
  x64)   CXX=x86_64-w64-mingw32-clang++;  ROOT=out ;;
  arm64) CXX=aarch64-w64-mingw32-clang++; ROOT=out/arm64 ;;
  *) echo "Unknown MARKFAR_ARCH \"$ARCH\" (x64 or arm64)"; exit 1 ;;
esac
if ! command -v "$CXX" >/dev/null; then
  for d in "$HOME"/.local/opt/llvm-mingw-*/bin; do PATH="$d:$PATH"; done
fi
command -v "$CXX" >/dev/null || { echo "llvm-mingw not found (see docs/dev-install.md)"; exit 1; }

OUT=$ROOT/MarkFar
mkdir -p "$OUT" "$ROOT/obj"
CC=${CXX%++}
"$CC" -std=c11 -O2 -DMD4C_USE_UTF16 -c third_party/md4c/md4c.c -o "$ROOT/obj/md4c.o"
"$CXX" -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -municode -DUNICODE -D_UNICODE -Isdk \
  -shared -static -s -o "$OUT/MarkFar.dll" src/*.cpp src/markfar.def "$ROOT/obj/md4c.o"
mkdir -p "$OUT/hrc" && cp hrc/markfar.hrc "$OUT/hrc/"
VERSION=$(awk '/MARKFAR_VERSION_(MAJOR|MINOR|PATCH)/ {v = v (v == "" ? "" : ".") $3} END {print v}' src/version.hpp | tr -d '\r')
cp lng/*.lng "$OUT/"
for f in hlf/*.hlf; do sed "s/@VERSION@/$VERSION/" "$f" > "$OUT/$(basename "$f")"; done
echo "Built $OUT/MarkFar.dll $VERSION $ARCH"

[[ "${1:-}" == noinstall ]] && exit 0
if [[ "${1:-}" == test ]]; then
  # Release notes: the section of this version in CHANGELOG.md.
  tr -d '\r' < CHANGELOG.md | awk -v h="## $VERSION" '/^## / {on = ($0 == h); next} on' > "$ROOT/notes.md"
  grep -q '[^[:space:]]' "$ROOT/notes.md" || { echo "CHANGELOG.md has no section \"## $VERSION\"."; exit 1; }
  "$CXX" -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -municode -DUNICODE -D_UNICODE -Isdk \
    -static -s -o "$ROOT/tests.exe" tests/tests.cpp src/render.cpp "$ROOT/obj/md4c.o"
  if [[ "$ARCH" != x64 ]] || ! command -v powershell.exe >/dev/null; then
    echo "Built $ROOT/tests.exe; run it on Windows $ARCH."; exit 0
  fi
  ./out/tests.exe "$(wslpath -w "$PWD/$OUT/MarkFar.dll")"
  exit
fi
command -v powershell.exe >/dev/null || exit 0   # not WSL: build only
[[ "$ARCH" == x64 ]] || exit 0

# MARKFAR_DEST (a WSL path) overrides the target, e.g. for a portable Far.
if [[ -z "${MARKFAR_DEST:-}" ]]; then
  APPDATA_WIN=$(powershell.exe -NoProfile -Command '$env:APPDATA' | tr -d '\r')
  MARKFAR_DEST="$(wslpath "$APPDATA_WIN")/Far Manager/Profile/Plugins/MarkFar"
fi
mkdir -p "$MARKFAR_DEST"
cp -r "$OUT"/* "$MARKFAR_DEST/" || { echo "Install failed: close Far Manager and run build.sh again."; exit 1; }
echo "Installed to $(wslpath -w "$MARKFAR_DEST")"

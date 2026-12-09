#!/usr/bin/env bash

set -euo pipefail

BASEDIR="$(pwd)"
BUILDDIR="/tmp/build-$1"

if [[ "$1" != "x86_64" ]]; then
  echo "Only Windows x64 builds are supported by this workflow." >&2
  exit 2
fi

PREFIX="${MINGW_PREFIX:-/ucrt64}"
TARGET="${MINGW_TARGET:-x86_64-w64-mingw32}"
WIN_PREFIX="$(cygpath -m "$PREFIX")"
WIN_BASEDIR="$(cygpath -m "$BASEDIR")"
WIN_BUILDDIR="$(cygpath -m "$BUILDDIR")"
WIN_TOOL_PREFIX="$(cygpath -m "$PREFIX/bin")/$TARGET-"
COMPILER_C="$(cygpath -m "$(command -v gcc)")"
COMPILER_CXX="$(cygpath -m "$(command -v g++)")"

"$BASEDIR/.ci/common/strip-ultravnc-sources.sh"

rm -rf "$BUILDDIR"
mkdir -p "$BUILDDIR"
cd "$BUILDDIR"

export MINGW_PREFIX="$PREFIX"
export MINGW_TARGET="$TARGET"
export MINGW_TOOL_PREFIX="$PREFIX/bin/$TARGET-"
export CC="$COMPILER_C"
export CXX="$COMPILER_CXX"

MSYS2_ARG_CONV_EXCL="-DCMAKE_C_COMPILER=;-DCMAKE_CXX_COMPILER=;-DMINGW_TOOL_PREFIX=" cmake -S "$BASEDIR" -B "$WIN_BUILDDIR" \
  -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_SYSTEM_PROCESSOR=x86_64 \
  -DCMAKE_C_COMPILER="$COMPILER_C" \
  -DCMAKE_CXX_COMPILER="$COMPILER_CXX" \
  -DCMAKE_PREFIX_PATH="$WIN_PREFIX" \
  -DMINGW_PREFIX="$WIN_PREFIX" \
  -DMINGW_TARGET="$TARGET" \
  -DMINGW_TOOL_PREFIX="$WIN_TOOL_PREFIX" \
  -DQT_TRANSLATIONS_DIR="$WIN_PREFIX/share/qt6/translations" \
  ${CMAKE_FLAGS:-}

if [[ -z "${2:-}" ]]; then
  ninja create-windows-installer
else
  ninja "${@:2}"
fi

mv veyon-*win* "$BASEDIR"/

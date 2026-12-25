#!/usr/bin/env bash
# build.sh [OUT] -- arcgo against FujiNet Go Arcadia Desktop's core (DESKTOP,
# default ~/Workspace/fujinet-go-arcadia-desktop; BUILD, a build of it with
# core/libarc_core.a).
set -euo pipefail
cd "$(dirname "$0")"
DESKTOP=${DESKTOP:-$HOME/Workspace/fujinet-go-arcadia-desktop}
BUILD=${BUILD:-$DESKTOP/build-full}
OUT=${1:-../../build/arcgo}
gcc -O2 -std=gnu11 -Wall -Wno-format-truncation -I"$DESKTOP/core/include" -I"$DESKTOP/core/arc" arcgo.c \
    "$BUILD/core/libarc_core.a" -lm -lpthread -o "$OUT"

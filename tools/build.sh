#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build Aureole: app/build/AUREOLE.fwsc, or with --host the simulator (app/build/host/aureole_host),
# or with --web the browser version (app/build/emu; then tools/play.py). --web needs Emscripten in HALO_FM1/emsdk.
# Linux x86-64 (WSL). HALO_FM1 (default ~/halo-fm1) holds jieli/toolchain, sdk and venv (Python with Pillow).
set -e
cd "$(dirname "$0")/.."
D="${HALO_FM1:-$HOME/halo-fm1}"
[ -f platform/fm1-base/.pinned ] || sh tools/fetch_platform.sh
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$D/jieli/toolchain}" AC79_SDK="${AC79_SDK:-$D/sdk}"
export PATH="$D/venv/bin:$PATH"
if [ -f "$D/emsdk/.emscripten" ]; then
    export EM_CONFIG="$D/emsdk/.emscripten" PATH="$D/emsdk/upstream/emscripten:$PATH"
fi
exec "$D/venv/bin/python" platform/fm1-base/tools/build.py app "$@"

# Aureole (working name)

[HALO](https://github.com/zvenson/halo), Sven Trogus' listening drone machine, ported to the M-VAVE FM-1 with a
microphone on a USB sound card. Every sound in the room strikes a bell from a slowly moving chord, in a vast reverb.

**Status: first build.** Tested in fm1-base's PC simulator; not yet run on an FM-1. HALO's ears, CHIMES engine, space
and master are here, with its four CHIMES programs. BLOOM, CHOIR, CLOUD, user programs are not yet; the screensaver
is left out.

## Hardware

mic -> USB sound card -> OTG splitter with a power input (the FM-1 gives its port no power) -> FM-1.
Hold HOME, turn any knob: INPUT = INTERFACE. It is never saved: power-on is always COMPUTER, so updates keep working.

## Controls

| | |
|---|---|
| HOME | tap: CHIMES page. Hold: OPTIONS (INPUT, COLOR, LOAD, INPUT DROPS, VERSION) |
| SEL, FX, EDIT, ENV, LFO, GLO | LISTEN, SPACE, TONE, MOTION, WANDER, GLOBAL (again: the next row) |
| K1-K4 / SELECT / PRESET | values / page / program |
| REC, ARP, SEQ, PLAY, SAVE | FREEZE, HUSH, WANDER, a bell, keep everything for power-on |
| keys | sing a test voice into the input: no microphone needed |

## Build (WSL / Linux x86-64)

    sh tools/build.sh           # app/build/aureole.fwsc
    sh tools/build.sh --host    # the simulator; then sh tests/sim.sh
    sh tools/build.sh --web     # the browser version; then (Windows too) python tools/play.py
    sh tests/run_tests.sh       # the engine's tests

The browser version runs the same code, with a button for the computer's microphone. It says nothing about the FM-1's
speed or its USB. It needs [Emscripten](https://emscripten.org) (6.0.10 used) in `~/halo-fm1/emsdk`.

`tools/fetch_platform.sh` fetches fm1-base and felucca-bsp at the commits murmur pins, with murmur's USB audio patches.

## Licence and credits

GPL-3.0-only as a whole. After HALO (Copyright 2026 Sven Trogus, GPL-3.0-or-later; its name and logo are not licensed,
hence this name) and [murmur](https://github.com/substatica/murmur-fm1) (GPL-3.0-only: the USB sound card input, patches,
panel code). On fm1-base (Charles Vestal) and felucca-bsp (Leo Kuroshita), MPL-2.0.

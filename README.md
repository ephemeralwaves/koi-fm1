# KOI (working name)

A pond that sings with you: a live voice instrument for the M-VAVE FM-1. A microphone on a USB sound card is its ear, and
each koi is a voice.

**Status: test build.** It passes its engine tests and runs in fm1-base's simulator and in the browser. Its forerunner,
Aureole (a port of [HALO](https://github.com/zvenson/halo), commit a1eb948), ran on a real FM-1; this has not yet.

## Play

| | |
|---|---|
| K1-K4 | VOICE (yours to the koi's), REVERB, RIPPLES (echo), GLOW (shimmer) |
| PRESET | the koi: PIXIE (high, twinkling), STONE (deep, gritty, dragging behind you), HARP (humming plucks strings), GHOST (soft and far away), TWINS (two echoes, left then right), BUTTERFLY (a violin's vibrato, blooming on held notes; a bowed edge) |
| ALGORITHM | what the keys, rain, chords and arpeggio play: WATER, STRINGS, KALIMBA, BELL, GLASS, BOWL, MIST, FLUTE, WHALE. The slow ones (GLASS, MIST, FLUTE, WHALE) last while the key is held |
| ENV, knob 1 | the voice's body: small to huge, without changing the note |
| three leftmost black keys | the chord your notes rain: MAJOR, MINOR, PENTATONIC. The notes come in order, once for each note you sing (EDIT: ORDER up, down or both; NOTES how many; TEMPO how fast). Its key stays lit; tap it again for none. The KOI pad names it |
| other keys | a water droplet each (HARP: a string). Held while you sing: a choir on those notes |
| REC | hold to loop up to 5.5 s; again for a layer. Each layer is a lily pad, and sinks as its sound fades (MEMORY; 100: it stays) |
| PLAY | stop or start the loop; hold: clear it |
| ARP | arpeggiator on or off, with its page: MODE, TEMPO, STEP, OCTAVES. Hold: LATCH |
| LFO | FREEZE: your vowel stays, and the keys play it. Hold: a surprise |
| SEQ | the note looper on or off, with its page: BARS, DRIFT, TEMPO, MEMORY. It waits for a note, sung or played, keeps 1, 2, 4 or 8 bars, and plays them round on the instrument chosen. Hold: new notes. The koi plays them: they lie on a ring, high ones further out, and it swims one round a loop (more BARS: slower; a very short loop lies on the ring twice or more). The notes are not saved |
| FX, ENV, EDIT, SEL, GLO | WATER, THROAT, SCALE, MIC, LEVELS (again: back to the pond) |
| SAVE | keep the knobs and the koi for power-on (not the loop) |
| HOME | tap: the pond. Hold: OPTIONS (INPUT, LOAD, INPUT DROPS, VERSION) |

The moon is the microphone: covered by clouds while there is none, whole while it is quiet, broken into slivers by your
voice, red at its edges when too loud. The MIC page (SEL) has a level bar to set GAIN by.
The pads at the sides show the note you sing (YOU) and the one the koi answers with (KOI), or the chord it rains (A MAJ).

## Hardware

mic -> USB sound card -> OTG splitter with a power input (the FM-1 gives its port no power) -> FM-1. Hold HOME, turn any
knob: INPUT = INTERFACE. It is never saved: power-on is always COMPUTER, so updates keep working. Wear headphones.

## Build (WSL / Linux x86-64)

    sh tools/build.sh           # app/build/koi.fwsc
    sh tools/build.sh --host    # the simulator; then sh tests/sim.sh
    sh tools/build.sh --web     # the browser version; then (Windows too) python tools/play.py
    sh tests/run_tests.sh       # the engine's tests

The browser version runs the same code, with a button for the computer's microphone. It says nothing about the FM-1's
speed or its USB. It needs [Emscripten](https://emscripten.org) (6.0.10 used) in `~/halo-fm1/emsdk`.
`tools/fetch_platform.sh` fetches fm1-base and felucca-bsp at the commits murmur pins, with murmur's USB audio patches.

## Licence and credits

GPL-3.0-only as a whole. The ears and the reverb are after HALO (Copyright 2026 Sven Trogus, GPL-3.0-or-later; its name
and logo are not licensed); the USB sound card input, patches and panel code after
[murmur](https://github.com/substatica/murmur-fm1) (GPL-3.0-only). On fm1-base (Charles Vestal) and felucca-bsp (Leo
Kuroshita), MPL-2.0.

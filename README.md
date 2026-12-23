# KOI: Kin, On Invocation

**游鱼出听** (yóu yú chū tīng): *the swimming fish come out to listen*

Sing to an animal, and now and then it answers. KOI is made for that moment.

- **Kin, On Invocation**: an invocation is a call to someone who may or may not come. Kin are family. So: family that comes
  when you call.
- **游鱼出听** is a Chinese saying, from the old story of Hu Ba (瓠巴), who played so well that the fish came up to hear
  him. 游 swimming, 鱼 fish, 出 come out, 听 listen.

The pond does the same. While it is quiet the water is empty. Make a sound and the koi come out to
listen; fall silent and they swim away.

## What it is

A pond that sings with you: a live voice instrument for the M-VAVE FM-1. A microphone on a USB sound card is its ear, and
each koi is a voice.

**Status: test build.** It runs on a real FM-1, in fm1-base's simulator and in the browser, and passes its engine tests.

## Play

| | |
|---|---|
| K1-K4 | VOICE (yours to the koi's), REVERB, ECHO, ANSWER (how much the pond plays along: 0 is only you, 100% eight notes to each of yours, sooner again and a little louder) |
| PRESET | the koi: PIXIE (high, twinkling), STONE (deep, gritty, dragging behind you), SIREN (two more voices sing a third and a fifth above you, always in key), GHOST (soft and far away), TWINS (two echoes, left then right), QUEEN MOTH (a warm cello: vibrato that blooms on held notes), LOON (it listens, and about a third of a second after you stop it whistles your tune back; more below), AURORA (your own voice, made large and clear: a copy of it left and right, a little late, some warmth, and a hall round them all; REVERB sets how much) |
| ALGORITHM | what the keys, rain, chords and arpeggio play: WATER, STRINGS, KALIMBA, BELL, GLASS, BOWL, MIST, FLUTE, WHALE, RECORDER (clear and still, with a slight tremble once a note has stood for two seconds). All of them are made as you play; none is a recording. The slow ones (GLASS, MIST, FLUTE, WHALE, RECORDER) last while the key is held |
| ENV, knob 1 | the voice's body: small to huge, without changing the note |
| three leftmost black keys | the chord your notes rain: MAJOR, MINOR, PENTATONIC. The notes come in order, once for each note you sing (K4 ANSWER: how many; EDIT ORDER: up, down or both; ARP TEMPO: how fast). Its key stays lit; tap it again for none. The KOI pad names it |
| other keys | a note each. Held while you sing: a choir on those notes |
| REC | hold to loop up to 5.5 s; again for a layer. Each layer is a lily pad, and sinks as its sound fades (MEMORY; 100: it stays) |
| PLAY | stop or start the loop; hold: clear it |
| ARP | arpeggiator on or off, with its page: MODE, TEMPO, STEP, OCTAVES. Hold: LATCH |
| LFO | FREEZE: your vowel stays, and the keys play it. Hold: a surprise |
| SEQ | the note looper on or off, with its page: BARS, DRIFT, TEMPO, MEMORY. It waits for a note, sung or played, keeps 1, 2, 4 or 8 bars, and plays them round. Each note keeps the instrument it was recorded with, so ALGORITHM is free for another over it. Hold: new notes. The koi plays them: they lie on a ring, high ones further out, and it swims one round a loop (more BARS: slower; a very short loop lies on the ring twice or more). The notes are not saved |
| FX, ENV, EDIT, SEL, GLO | WATER, THROAT, SCALE (with SHIMMER, a glow in the reverb), MIC, LEVELS (again: back to the pond) |
| SAVE | keep the knobs and the koi for power-on (not the loop) |
| HOME | tap: the pond. Hold: OPTIONS (INPUT, LOAD, INPUT DROPS, VERSION) |

The moon is the microphone: covered by clouds while there is none, whole while it is quiet, broken into slivers by your
voice, red at its edges when too loud. The MIC page (SEL) has a level bar to set GAIN by.
The pads at the sides show the note you sing (YOU) and the one the koi answers with (KOI), or the chord it rains (A MAJ).
The koi swim faster for your voice and for the notes you play.

### Singing with LOON

- Sing a phrase, then stop. A pause of more than about a third of a second is the end of it. It keeps the last 7 seconds.
- It is silent while you sing, whatever VOICE is set to. Its chord comes with its call.
- Sing over it and it stops to listen again. With ANSWER over 60% it calls a second time, softly.
- Over a loudspeaker it hears itself. It learns how much of its own sound your room gives back, and answers only what is
  clearly more than that. If it still answers itself, turn the loudspeaker down, move the microphone away from it, or wear
  headphones.

## Hardware

What KOI was made with:

| Part | What it is for |
|---|---|
| M-VAVE FM-1 (flash chip 0x856014, Puya P25Q80) | the instrument |
| 3.5 mm microphone | hears you |
| UGREEN USB sound card | turns the microphone into USB audio |
| AKWOR USB-C OTG/PD splitter | joins the sound card and the power to the FM-1's one USB-C port |
| USB power bank | powers the sound card through the splitter: the FM-1 gives its port no power |
| headphones | so that the microphone does not hear the koi and howl |

Microphone -> sound card -> splitter (with the power bank in its PD socket) -> FM-1. Other makes of the same parts should
do; only these were used.

Then hold HOME and turn any knob: INPUT = INTERFACE. It is remembered, and comes back about 3 seconds after power-on. Wear headphones.

**To update it from a computer:** plug the computer in first, then switch the FM-1 on. It sees the computer and stays on
COMPUTER that time. Holding HOME while it starts does the same, and OPTIONS changes it back at any time.

## Build (WSL / Linux x86-64)

    sh tools/build.sh           # app/build/koi.fwsc
    sh tools/build.sh --host    # the simulator; then sh tests/sim.sh
    sh tools/build.sh --web     # the browser version; then (Windows too) python tools/play.py
    sh tests/run_tests.sh       # the engine's tests

The browser version runs the same code, with a button for the computer's microphone. It says nothing about the FM-1's
speed or its USB. It needs [Emscripten](https://emscripten.org) (6.0.10 used) in `~/halo-fm1/emsdk`.
`tools/fetch_platform.sh` fetches fm1-base and felucca-bsp at the commits murmur pins, with murmur's USB audio patches.

## Licence and credits

GPL-3.0-only as a whole.

KOI began as a port of [HALO](https://github.com/zvenson/halo) and is now its own instrument, but parts of HALO are still
in it (Copyright 2026 Sven Trogus, GPL-3.0-or-later; its name and logo are not licensed):

- `app/dsp/space.c`: the reverb, its shimmer and the output stage, nearly all of it
- `app/dsp/listen.c`: how the microphone is heard (gate, onsets, levelling, feedback guard), about half of it
- `app/dsp/dsp_util.h`: small helpers, written anew after the ones it uses

HALO's sound engine, CHIMES, is gone. The koi's voices, the instruments, chords, arpeggiator, loopers and the pond are
KOI's own. The characters 游鱼出听 are brushed by `tools/brush.py`; no font is used.

The USB sound card input, patches and panel code after
[murmur](https://github.com/substatica/murmur-fm1) (GPL-3.0-only). On fm1-base (Charles Vestal) and felucca-bsp (Leo
Kuroshita), MPL-2.0.

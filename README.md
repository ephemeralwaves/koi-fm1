# KOI: Kin, On Invocation

**游鱼出听** (yóu yú chū tīng): *the swimming fish come out to listen*

Sing to an animal, and now and then it answers. KOI is made for that moment.

- **Kin, On Invocation**: an invocation is a call to someone who may or may not come. Kin are family. So: family that comes
  when you call.
- **游鱼出听** is a Chinese saying, from the old story of Hu Ba (瓠巴), who played so well that the fish came up to hear
  him. 游 swimming, 鱼 fish, 出 come out, 听 listen.

The pond does the same. While it is quiet the water is empty. Make a sound and the koi come out to
listen; fall silent and they swim away.

**[Play it in your browser](https://ephemeralwaves.github.io/koi-fm1/)**, with your own microphone, or [download it](https://github.com/ephemeralwaves/koi-fm1/releases/latest) for the FM-1.

## What it is

A pond that sings with you: a live voice instrument for the M-VAVE FM-1. A microphone on a USB sound card is its ear, and
each koi is a voice.

**Status: first release, 0.1.** Tested on a real FM-1 with the 0x856014 flash chip.

[![KOI on the FM-1: two koi swim under the moon as it hears a voice](docs/koi.webp)](docs/koi.mp4)

**[Watch the video with sound](docs/koi.mp4)** (20 seconds)

![Four moments in the pond: the koi swims under the moon while raindrops fall for the pond's answers](docs/pond.png)

**Contents:** [Quick start](#quick-start) · [Buttons](#buttons) · [Pages](#pages-what-every-knob-does) · [The koi](#the-koi-preset-knob) ·
[Instruments](#instruments-algorithm-knob) · [Chords](#chords-the-three-leftmost-black-keys) · [Loopers](#the-two-loopers) ·
[Screen](#what-the-screen-shows) · [Problems](#if-something-is-wrong) · [Hardware](#hardware) · [Install](#install) · [Build](#build-wsl--linux-x86-64)

## Quick start

1. Connect the microphone and power as in [Hardware](#hardware), and put headphones on.
2. Hold **HOME**, turn any of K1-K4 until INPUT says **INTERFACE**, then tap **HOME**.
3. Sing. A koi swims out, and the pond answers.
4. Turn **PRESET** for another koi (what your voice becomes) and **ALGORITHM** for another instrument (what the keys play).
5. Press **SAVE** to keep your settings for the next power-on.

## Buttons

"Hold" is a little over half a second.

| Button | Tap | Hold |
|---|---|---|
| HOME | back to the POND page | OPTIONS |
| FX | WATER page: echo and reverb | |
| ENV | THROAT page: the shape and tuning of the voice | |
| EDIT | AUTOTUNE page: which notes count as in tune | |
| SEL | MIC page: how the microphone hears you | |
| GLO | LEVELS page: how loud each part is | |
| ARP | arpeggiator on or off, and its page | LATCH: the notes go on after you let go of the keys |
| SEQ | note looper on or off, and its page | forget the notes and wait for new ones |
| REC | | records a sound loop while held; again: another layer |
| PLAY | stop or start the sound loop | clear the sound loop |
| LFO | mute or unmute the microphone (lit while muted). Keys, loops and echoes play on | |
| SAVE | keep the settings for power-on (lit when something has changed) | |
| OCT- / OCT+ | move the keys down or up an octave, two at most | |

FX, ENV, EDIT, SEL and GLO: tap the same button again to go back to the pond. The SELECT knob also turns through the pages.

## Pages: what every knob does

Each page gives the knobs K1-K4 four jobs. "Start" is the value before you change or save anything.

### POND (HOME)

| Knob | Name | What it does | Range | Start |
|---|---|---|---|---|
| K1 | VOICE | your own voice (0) to the koi's voice (100) | 0-100% | 85% |
| K2 | REVERB | how much of the big, echoing space you hear | 0-100% | 50% |
| K3 | ECHO | how much of the repeating echo you hear | 0-100% | 40% |
| K4 | ANSWER | how much the pond plays along. 0: only you. Higher: more notes (up to 8 with a chord on), a little louder; with no chord, one note for each sound | 0-100% | 50% |

### WATER (FX)

| Knob | Name | What it does | Range | Start |
|---|---|---|---|---|
| K1 | ECHO TIME | the time between echoes (turn ECHO up to hear it) | 0-100% | 35% |
| K2 | ROOM SIZE | the size of the reverb's room, small to vast | 0-100% | 50% |
| K3 | SHIMMER | a high, bright glow in the reverb | 0-100% | 35% |

### THROAT (ENV)

| Knob | Name | What it does | Range | Start |
|---|---|---|---|---|
| K1 | BODY | the koi's size: a small throat (minus) to a huge one (plus). The note stays the same | -100 to 100% | 0 |
| K2 | PITCH | moves the koi's voice, and the answers, up or down in semitones (12 is an octave) | -12 to 12 | 0 |
| K3 | AUTOTUNE | how strongly the koi's voice is pulled into tune. The AUTOTUNE page (EDIT) chooses the notes | 0-100% | 0% |
| K4 | FLUTTER | adds a slow, wide wobble to the voice | 0-100% | 0% |

PIXIE, SIREN and QUEEN MOTH pull the voice partly into tune even with AUTOTUNE at 0.

### AUTOTUNE (EDIT)

This page chooses **which** notes are in tune. **How strongly** your voice is pulled to them is the AUTOTUNE knob on the THROAT page
(ENV, K3): turn that up first, or this page changes little in most koi's voices.

| Knob | Name | What it does | Range | Start |
|---|---|---|---|---|
| K1 | KEY | the home note of the scale | C to B | D |
| K2 | SCALE | which notes count as in tune (table below) | 8 scales | PENTA |
| K3 | ORDER | with a chord on, the way its answer notes run | UP, DOWN, UP+DN | UP |

| What KEY and SCALE change | What they leave alone |
|---|---|
| the notes AUTOTUNE pulls your voice to | the notes you play on the keys |
| the notes SIREN's two extra voices sing | the ARP |
| the pond's answers while no chord is on | the answers while a chord is on: those follow the note you sing |
| the notes DRIFT picks while no chord is on | |

| SCALE | Notes from C | Character |
|---|---|---|
| PENTA | C D E G A | major pentatonic: open and sweet, hard to go wrong |
| MINOR 5 | C D# F G A# | minor pentatonic: bluesy |
| HIRA | C D D# G G# | hirajoshi, a Japanese tuning: still and wistful |
| IN | C C# F G G# | a Japanese scale: darker, more tense |
| LYDIAN | C D E F# G A B | major with a raised fourth: bright, floating |
| DORIAN | C D D# F G A A# | minor with a brighter sixth: warm |
| MAJOR | C D E F G A B | the plain major scale |
| WHOLE | C D E F# G# A# | whole tones: dreamlike, with no clear home |

### MIC (SEL)

| Knob | Name | What it does | Range | Start |
|---|---|---|---|---|
| K1 | GAIN | microphone level. Set it by the bar on this page: loud singing should stay out of the red | -12 to 40 dB | 12 dB |
| K2 | SENSE | how quiet a sound still wakes the pond. Higher hears softer sounds, and more of the room | 0-100% | 50% |
| K3 | GUARD | turns the microphone's sound down for some seconds when it hears a feedback howl | OFF, ON | ON |
| K4 | SOURCE | which side of the sound card to hear | L+R, LEFT, RIGHT | L+R |

### LEVELS (GLO)

| Knob | Name | What it does | Range | Start |
|---|---|---|---|---|
| K1 | OUTPUT | KOI's overall level | -40 to 6 dB | 0 dB |
| K2 | DROPS | level of the notes: keys, ARP, SEQ and the pond's answers | 0-100% | 70% |
| K3 | KEY VOICE | level of the choir you get by holding keys while you sing | 0-100% | 80% |
| K4 | LOOP REC | playback level of the sound loop | 0-100% | 80% |

### ARP (ARP)

Plays the keys you hold one after another.

| Knob | Name | What it does | Range | Start |
|---|---|---|---|---|
| K1 | MODE | the order of the notes. ORDER is the order you pressed them | UP, DOWN, UP+DN, ORDER, RANDOM | UP |
| K2 | TEMPO | speed. The same TEMPO as on the LOOPS page; it also sets how fast the answers come | 40-240 BPM | 100 |
| K3 | STEP | the length of each note (T: triplet) | 1/4, 1/8, 1/8 T, 1/16, 1/16 T, 1/32 | 1/8 |
| K4 | OCTAVES | over how many octaves it runs | 1, 2, 3 | 2 |

### LOOPS (SEQ)

| Knob | Name | What it does | Range | Start |
|---|---|---|---|---|
| K1 | BARS | how long the note loop is | 1, 2, 4, 8 | 2 |
| K2 | DRIFT | how much the note loop changes by itself: it leaves notes out or swaps them for others that fit | 0-100% | 0% |
| K3 | TEMPO | speed. The same TEMPO as on the ARP page | 40-240 BPM | 100 |
| K4 | MEMORY | how slowly the **sound loop** (REC) fades. 100: it stays | 0-100% | 60% |

### OPTIONS (hold HOME)

SELECT picks a row, K1-K4 change it, HOME leaves.

| Row | What it shows or does |
|---|---|
| INPUT | INTERFACE: a USB sound card and microphone. COMPUTER: a computer. Kept at once, without SAVE |
| REC | what the sound loop keeps. ALL: everything you hear, before echo and reverb. VOICE: only your voice as the koi sings it, and the choir; no notes from the keys, ARP, SEQ or the pond. You still hear the notes while recording. Kept at once, without SAVE |
| LOAD | how hard the FM-1 is working. OVER and a number: how often it had to go silent for a moment to catch up |
| INPUT DROPS | gaps in the sound coming in over USB. It should not keep rising |
| VERSION | the firmware's version |

## The koi (PRESET knob)

| Koi | What your voice becomes |
|---|---|
| PIXIE | high, small and twinkling |
| STONE | deep and gritty, dragging behind you |
| SIREN | three singers: you, and two more about a third and a fifth above, always in key |
| GHOST | soft, dark and far away |
| TWINS | two echoes of you, left and then right |
| QUEEN MOTH | a warm cello, with a vibrato that blooms on held notes |
| LOON | silent while you sing; when you stop, it whistles your tune back |
| AURORA | your own voice, made large and clear in a wide hall. REVERB sets how much |

### Singing with LOON

- Sing a phrase, then stop. After about a third of a second it answers. It remembers the last 7 seconds.
- It is silent while you sing, whatever VOICE is set to. Its chord comes with its call.
- Sing over it and it stops to listen again. With ANSWER over 60% it calls a second time, softly.
- Over a loudspeaker it can hear itself. It learns how much of its own sound your room gives back and tries to ignore it.
  If it still answers itself, turn the loudspeaker down, move the microphone away, or wear headphones.

## Instruments (ALGORITHM knob)

What the keys, the pond's answers, the ARP and SEQ play. All are made as you play; none is a recording.

| Kind | Instruments | While you hold a key |
|---|---|---|
| Struck or plucked | WATER, STRINGS, KALIMBA, BELL, BOWL | the note rings, then fades by itself |
| Sustained | GLASS, MIST, FLUTE, WHALE, RECORDER | the note lasts until you let go |

Hold keys **while you sing** and your voice also becomes a choir on those notes. A USB MIDI keyboard or a computer can play the
notes too, and MIDI program changes 1-8 pick the koi.

## Chords (the three leftmost black keys)

These three keys choose the chord the pond answers with; they play no note. The chosen one stays lit. Tap it again for none.

| Black key | Chord |
|---|---|
| 1st from the left | MAJOR (on at the start) |
| 2nd | MINOR |
| 3rd | PENTATONIC |

The chord is built on the note you sing. ANSWER sets how many notes come, ORDER which way they run, TEMPO how fast.

## The two loopers

| | Sound loop | Note loop |
|---|---|---|
| Button | REC and PLAY | SEQ |
| Keeps | the sound itself: voice, keys, everything; or only the voice (OPTIONS, REC: VOICE) | only the notes, sung or played |
| Length | up to 5.5 seconds | 1, 2, 4 or 8 bars |
| To record | hold REC; hold it again for another layer | tap SEQ, then sing or play; it starts with your first note |
| To stop or start | tap PLAY | tap SEQ |
| To start afresh | hold PLAY | hold SEQ |
| Good to know | up to six layers show as lily pads. They sink as they fade (MEMORY) | each note keeps its instrument, so you can play another over it |

Neither loop is kept when you switch off.

## What the screen shows

| You see | It means |
|---|---|
| the koi | it comes out when there is sound, swims livelier as you sing and play, and leaves when it is quiet. With SEQ on, it swims along the notes of the loop |
| a whole moon | the microphone is ready and it is quiet |
| the moon in slivers | it hears your voice. Red at the edges: too loud, turn GAIN down |
| clouds over the moon | no microphone, or it is muted (then the screen also says MIC MUTED) |
| the YOU pad | the note you are singing |
| the KOI pad | the note the koi sings, or the chord it answers with, such as A MAJ |
| raindrops | the pond's answer notes, low on the left and high on the right. Your keys, ARP and SEQ make none |
| lily pads | the layers of the sound loop |

## If something is wrong

| Problem | Try |
|---|---|
| clouds stay over the moon | tap LFO in case the mic is muted; check that INPUT is INTERFACE and that the power bank is on |
| it does not hear you | turn up GAIN, then SENSE (SEL); try SOURCE LEFT or RIGHT |
| howling | wear headphones, or turn the loudspeaker down; keep GUARD on |
| REC is on VOICE but notes are in the loop | wear headphones: the microphone is hearing the loudspeaker |
| the sound cuts out, or LOAD is near 100% | turn ANSWER down, slow the ARP's STEP, or stop a loop |
| the screen says NOT 16BIT 44.1/48K | that sound card's format does not work with KOI; use another |

## Hardware

What KOI was made with:

| Part | What it is for |
|---|---|
| M-VAVE FM-1 (flash chip 0x856014, Puya P25Q80) | the instrument |
| 3.5 mm microphone | hears you |
| [UGREEN USB sound card](https://www.amazon.com/dp/B01N905VOY) | turns the microphone into USB audio |
| [AKWOR USB-C OTG/PD splitter](https://www.amazon.com/dp/B0CPLCSWCC) | joins the sound card and the power to the FM-1's one USB-C port |
| USB power bank | powers the sound card through the splitter: the FM-1 gives its port no power |
| headphones | so that the microphone does not hear the koi and howl |

Microphone -> sound card -> splitter (with the power bank in its PD socket) -> FM-1. Other makes of the same parts should
do; only these were used. The sound card must send 16-bit sound at 44.1 or 48 kHz. The links are plain ones: nobody earns from them.

OPTIONS keeps INPUT on INTERFACE by itself: it comes back about 3 seconds after power-on.

## Install

You need a KOI firmware file (its name ends in `.fwsc`), a computer, and
[M-Flasher](https://jvitkauskas.github.io/m-apps/flasher/), a free, unofficial tool for Windows, macOS and Linux. Installing
replaces the firmware on your FM-1 and is at your own risk, so **make the backup first**. KOI has been installed on one FM-1, with
the 0x856014 flash chip. The newer 0xB36014 chip should work but has not been tried.

1. Connect the FM-1 **straight to the computer** with a USB data cable, without the splitter, then switch it on.
2. In M-Flasher, click **DOWNLOAD MODE**. The FM-1's screen may freeze: that is normal.
3. Click **BACKUP FULL FLASH**, then **SAVE FULL BACKUP...**. Keep the two files it makes together.
4. Click **FLASH FIRMWARE**, **CHOOSE FILE** (the KOI file), **REVIEW & FLASH**, then the **WRITE** button. Do not unplug or switch off
   until it says it is done.
5. Switch the FM-1 off and on.

To go back to what you had: **RESTORE FULL FLASH** and choose your backup. Button names are those of M-Flasher 0.13.0; its
[guide](https://jvitkauskas.github.io/m-apps/flasher/guide/) has more.

**To update from an earlier KOI:** plug the computer in first, then switch the FM-1 on, and it stays on COMPUTER that time. Holding
HOME while it starts does the same.

## Build (WSL / Linux x86-64)

    sh tools/build.sh           # app/build/koi.fwsc
    sh tools/build.sh --release 0.1   # app/build/koi-0.1.fwsc, a numbered release
    sh tools/build.sh --host    # the simulator; then sh tests/sim.sh
    sh tools/build.sh --web     # the browser version; then (Windows too) python tools/play.py
    sh tests/run_tests.sh       # the engine's tests (after a first build, which fetches the platform)

`tools/build.sh` looks for its tools in `~/halo-fm1` (or the folder in `HALO_FM1`):

| Folder | What goes there |
|---|---|
| `jieli/toolchain` | JieLi's Linux toolchain for pi32v2 (or set `JIELI_TOOLCHAIN`) |
| `sdk` | the JieLi AC79 SDK (or set `AC79_SDK`) |
| `venv` | a Python environment with Pillow |
| `emsdk` | [Emscripten](https://emscripten.org), 6.0.10 used; only for the browser version |

KOI's package identity is `FM-1_564` and the version: 564 is K-O-I on a phone's keys. A fork should pick its own (`id_prefix` in
`app/fm1.toml`).

`python tools/make_demo.py` puts the demo site together in `build/site` from the browser version; the `gh-pages` branch serves it.

`tools/fetch_platform.sh` fetches fm1-base and felucca-bsp at fixed commits and applies the patches in `patches/`; the first build
runs it for you. fm1-base's own README says where to get the toolchain and the SDK.

The browser version runs the same code, with a button for the computer's microphone. It says nothing about the FM-1's
speed or its USB.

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
Kuroshita), MPL-2.0. The sound card input in murmur was itself ported from JIANT FM (Juan Ignacio Antonucci, GPL-3.0-only).

KOI is an independent project, not made or endorsed by M-VAVE.

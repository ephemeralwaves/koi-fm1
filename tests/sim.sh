#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The whole firmware on the PC (fm1-base's simulator), a made-up room as its microphone; WAVs and screens in build/t.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/t
S="$PWD/app/build/host/AUREOLE_host"; [ -x "$S" ] || S=$(find "$PWD/app/build/host" -maxdepth 1 -type f -perm -u+x | head -1)
for k in room howl silence; do python3 tests/mkwav.py build/t/$k.wav $k; done
cd build/t
cat > room.txt <<'T'
master 4096
usb_play room.wav
wav out_room.wav
wait 5500
shot 1_quiet.png
wait 5200
shot 2_steps.png
wait 5500
shot 3_hum.png
wait 12000
tap FX
wait 300
shot 4_space.png
turn K1 5
wait 300
shot 5_turned.png
turn PRESET 1
wait 2500
shot 6_temple.png
press HOME
wait 800
release HOME
wait 300
shot 7_options.png
turn K1 1
wait 500
shot 8_interface.png
turn K1 -1
wait 300
tap HOME
wait 300
tap SAVE
wait 500
reboot
wait 3000
shot 9_reboot.png
wavstop
T
printf 'master 4096\nusb_play howl.wav\nwav out_howl.wav\nwait 9000\nshot howl.png\nwait 3000\nwavstop\n' > howl.txt
printf 'master 4096\nusb_play silence.wav\nturn PRESET 3\nwav out_silence.wav\nwait 9000\nwavstop\n' > silence.txt
printf 'master 4096\nwav out_keys.wav\nwait 2000\nkey 7 down\nwait 4000\nkey 7 up\nwait 4000\nshot keys.png\nwavstop\n' > keys.txt
for k in room howl silence keys; do echo "== $k"; "$S" $k.txt . ; done

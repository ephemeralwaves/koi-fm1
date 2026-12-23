#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The whole firmware on the PC (fm1-base's simulator), a made-up room as its microphone; WAVs and screens in build/t.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/t
S="$PWD/app/build/host/koi_host"; [ -x "$S" ] || S=$(find "$PWD/app/build/host" -maxdepth 1 -type f -perm -u+x | head -1)
for k in room howl moon; do python3 tests/mkwav.py build/t/$k.wav $k; done
cd build/t
rm -f *.png
cat > tour.txt <<'T'
master 4096
usb_play room.wav
wav out_tour.wav
wait 3000
shot 01_twins.png
wait 4000
shot 02_steps.png
wait 2600
shot 02b_soft.png
wait 3900
key 4 down
key 8 down
key 11 down
wait 1200
shot 03_choir.png
key 4 up
key 8 up
key 11 up
press REC
wait 1500
shot 04_rec.png
release REC
wait 400
press REC
wait 700
release REC
press REC
wait 700
release REC
wait 1500
turn K4 20
wait 900
shot 05_lilies_glow.png
turn PRESET 1
wait 1200
shot 06_queen_moth.png
turn PRESET 1
wait 2600
shot 06b_loon.png
turn PRESET 1
wait 2600
shot 07_pixie.png
turn PRESET 1
tap FX
turn K3 25
tap FX
wait 2600
shot 08_stone_rain.png
turn PRESET 1
wait 2600
shot 09_siren.png
turn PRESET 1
turn K2 30
wait 2600
shot 10_ghost_deep.png
tap ENV
wait 500
shot 11_throat.png
tap HOME
press HOME
wait 800
release HOME
wait 300
shot 12_options.png
turn K1 1
wait 500
shot 13_interface.png
turn K1 -1
wait 300
tap HOME
wait 300
press LFO
wait 800
release LFO
wait 1500
shot 14_surprise.png
tap LFO
wait 900
shot 14b_frozen.png
tap LFO
tap ARP
key 7 down
key 11 down
key 14 down
wait 1300
shot 14c_arp.png
press ARP
wait 800
release ARP
key 7 up
key 11 up
key 14 up
wait 900
shot 14d_latch.png
tap ARP
tap HOME
key 3 down
wait 200
key 3 up
wait 500
shot 14e_minor.png
key 5 down
wait 200
key 5 up
wait 3500
shot 14f_pent.png
key 5 down
wait 200
key 5 up
wait 500
shot 14g_off.png
key 1 down
wait 200
key 1 up
press PLAY
wait 800
release PLAY
tap SAVE
wait 500
reboot
wait 2500
shot 15_reboot.png
wavstop
T
printf 'master 4096\nusb_play howl.wav\nwav out_howl.wav\nwait 9000\nshot howl.png\nwait 3000\nwavstop\n' > howl.txt
cat > moon.txt <<'T'
master 4096
wait 10000
shot moon_1_off.png
usb_play moon.wav
wait 3700
shot moon_2_silent.png
wait 3000
shot moon_3_hum.png
wait 3000
shot moon_4_sing.png
wait 3000
shot moon_5_loud.png
wait 2600
shot moon_6_settled.png
tap SEL
wait 600
shot moon_7_page.png
tap SEL
turn ALGO 1
turn ALGO 1
turn ALGO 1
wait 500
shot plays_1.png
wait 2500
shot plays_2.png
tap FX
wait 500
shot plays_3.png
tap FX
tap SEQ
wait 700
shot seq_1_wait.png
key 7 down
wait 300
key 7 up
wait 300
key 11 down
wait 300
key 11 up
wait 300
key 14 down
wait 300
key 14 up
wait 300
key 19 down
wait 500
shot seq_2_keep.png
key 19 up
wait 3000
tap HOME
wait 900
shot seq_3_play.png
wait 1200
shot seq_4.png
wait 1200
shot seq_5.png
wait 1200
shot seq_6.png
turn PRESET -1
turn PRESET -1
tap SEQ
tap SEQ
turn K1 1
turn K2 40
wait 11000
tap HOME
wait 2400
shot seq_7_siren4.png
tap SEQ
tap SEQ
turn K1 -2
wait 4000
tap HOME
wait 2300
shot seq_8_siren1.png
T
# INPUT is kept over a power-on without SAVE, but a computer on the cable, or HOME held, gets the port (updates)
cat > input.txt <<'T'
usb unplug
wait 4000
expect usbh 0
press HOME
wait 800
release HOME
turn K1 1
wait 300
expect usbh 1
tap HOME
turn PRESET 1
wait 300
reboot
wait 2000
expect usbh 0
shot input_1_before.png
wait 2000
expect usbh 1
shot input_2_after.png
usb plug
reboot
wait 6000
expect usbh 0
usb unplug
reboot
press HOME
wait 1000
release HOME
wait 5000
expect usbh 0
shot input_3_home.png
tap HOME
reboot
wait 4000
expect usbh 1
press HOME
wait 800
release HOME
turn K1 -1
wait 300
expect usbh 0
reboot
wait 6000
expect usbh 0
T
for k in tour howl moon input; do "$S" $k.txt . > $k.log 2>&1 & done
wait
cat tour.log howl.log
grep -E "FAIL|line " input.log && exit 1
[ "$(grep -c "ok .*usbh" input.log)" = 9 ] || { echo "FAIL input"; cat input.log; exit 1; }
echo "ok   INPUT: kept over a power-on; a computer or HOME gets the port"

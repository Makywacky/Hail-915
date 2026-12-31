# A Hail in the emulator

Runs the compiled firmware on an emulated ESP32-S3, in Espressif's version of QEMU. `hail.c` adds what is around the chip: the SX1276 radio, the screen, the touch panel, the memory card, buttons, battery voltage and light sleep, with registers as in the data sheets, simplified. Several Hails on one computer hear each other. GPS sentences come from `hail.py`.

It finds crashes, hangs and wrong register use before there is a board. It does not show how strong a real radio signal is, how a real panel looks, or anything about Bluetooth, Wi-Fi and sound: those are missing.

```
bash ../sim/setup-esp32-compiler.sh     # once
bash setup.sh                           # once, about 5 minutes
bash image.sh q                         # boards v12 to v17
bash image.sh q18 "-DBOARD=18 -DLCD_ILI9488"
python3 boots.py q 8 60                 # 8 Hails at a time, starts them over and over for 60 s, says where one hangs
python3 text.py                         # two new Hails: names, friend request, a text each way. Pictures in /tmp/w/qemu
```

For a memory card, put a FAT32 image at `/tmp/w/qemu/air/sd0` (for Hail 0): `truncate -s 8G sd0; mkfs.vfat -F 32 -s 64 sd0; mcopy -s -i sd0 maps ::/`. With `HAIL_SD=1` every command to the card is in `air/log0`.

Found so far: in about 1 of 80 starts, `attachInterrupt()` overflowed the small stack of a system task, and the chip restarted. Fixed; none in 730 starts since. And each map tile took 17 commands to the card, now 3.

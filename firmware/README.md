# Firmware

`ThinkingOutLoud/` is the Arduino sketch for the Waveshare ESP32-S3-Touch-LCD-1.46.

- **Version here: v1.5.** One press of BOOT wakes the screen, two presses start a recording, one more stops it. Recordings last up to 2 minutes. It compiles; my own board still runs v1.4, so v1.5 is not tested on the board yet.
- **Coming next: v1.6.** Recordings up to 60 minutes, sent to Google in 5-minute parts.

Before you build: copy `secrets.h.example` to `secrets.h` and fill it in. `secrets.h` is ignored by git, so your Wi-Fi password and secret word stay on your computer.
Arduino IDE settings are in the main guide, step 1. Settings you can change are in `config.h`.

`extras/tools/` has the scripts that turn the screen drawings into `tol_art.c` (`render_art.py`, `to_lvgl.py`) and a small desktop preview (`sim.cpp`).
Some files here come from Waveshare, Espressif and two open fonts: see [`NOTICE.md`](ThinkingOutLoud/NOTICE.md).

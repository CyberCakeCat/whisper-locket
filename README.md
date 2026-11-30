# Whisper Locket: build your own voice-notes pendant

by Solder & Sugar ([@iot.ai.me](https://www.instagram.com/iot.ai.me/)) · November 2026

![The Whisper Locket 3D model turning, with the Brass sky screen](images/turntable.gif)

My 3D model of the pendant, with the real Brass sky screen on the glass. You can turn it around yourself: **[open the interactive 3D model](https://cybercakecat.github.io/whisper-locket/3d/)**.

## What it is

Whisper Locket is a round screen I wear on a cord. I press a button twice, say what's on my mind, and press once more to stop. A few minutes later the thought is in my Telegram as a short note, and in a Google Drive folder as a Markdown file. Tasks, ideas and questions come already sorted.

I wanted a Plaud NotePin S. In the UK it's £159, plus £99.99 a year for the Pro plan ([Plaud UK](https://uk.plaud.ai/collections/plaud-notepin-s-series), checked Nov 2026). So I built my own. Parts for one pendant come to about £47, and most of that is the board. The cloud part costs me roughly £2–4 a month. That's my estimate for about 20 minutes of talking a day.

This guide is written for beginners, one step at a time.

My favourite part is the screen. It's a brass sky with little animals. A hare pricks up its ears while you talk and a fox catches your thought like a star. When the note is sent, a swallow flies off with it. And when nothing is happening, a small horse walks around.

![3D render: the pendant on a navy cord, worn on a sweater](images/worn.jpg)

## What's in this repo

| Folder | What's inside |
| --- | --- |
| [`firmware/ThinkingOutLoud`](firmware/) | The Arduino sketch for the pendant (v1.5) |
| [`apps-script`](apps-script/) | `Code.gs` (v1.1.0), the Google script that turns audio into notes |
| [`hardware`](hardware/) | Parts list (CSV) and the printed loop (`loop.stl`) |
| [`3d`](3d/) | The interactive 3D model |
| [`design`](design/) | The Brass sky drawings and the scripts that render them |
| [`images`](images/) | Every picture and diagram in this guide |

## Before you start

This is a beginner project, but it isn't finished. Here is where my own pendant is today, so you know what you're getting.

| Part | Status (Nov 2026) |
| --- | --- |
| Recording to the microSD card | Works on my board. Voice is clear on a desk |
| Upload over Wi-Fi to Google, notes in Telegram and Drive | Works on my board |
| Brass sky screens, power off with PWR | Works on my board (firmware v1.4) |
| Firmware v1.5, the code in this repo: double press to start, recordings up to 2 minutes | Compiles. Not run on the board yet (my board runs v1.4) |
| Firmware v1.6: recordings up to 60 minutes, sent in 5-minute parts | Written and tested on my computer. Coming to this repo next |
| Wearing it on the neck | Not tested. The microphone is on the back and faces your chest |
| Battery in a felt pocket | My plan, not built yet. Battery life numbers are estimates |

You will need:

- a Mac or Windows computer with Arduino IDE 2 and a USB-C data cable
- Wi-Fi on 2.4 GHz (the board can't see 5 GHz networks)
- a Google account, a Telegram account, and an OpenAI API account with a small top-up
- a multimeter, if you add the battery
- a soldering iron for one small job: joining two wires for the battery adapter

Plan one evening for the software and another for the battery and the cord.

## What you need

One pendant costs about £47 in parts, plus a £5.70 charger you keep for every battery. If you start from zero, the first shop comes to about £67, because screws, cord and felt come in bigger packs. Prices are UK, with VAT, checked 16–27 Nov 2026. A ≈ sign means my estimate, not a real basket. The same list as a spreadsheet: [`hardware/BOM.csv`](hardware/BOM.csv).

| Part | Why | Price | Where |
| --- | --- | --- | --- |
| Waveshare ESP32-S3-Touch-LCD-1.46, the version with glass | The whole brain: round touch screen, microphone, microSD slot, Wi-Fi | £29.75 | Amazon UK, or [The Pi Hut](https://thepihut.com/products/esp32-s3-development-board-with-1-46-round-display-412-x-412) (£27.10 when in stock) |
| LiPo battery 1200 mAh, size 753048, JST PH 2.0 plug | Power for days | £9.99 | Amazon UK |
| [Adafruit Micro Lipo charger v2](https://thepihut.com/products/adafruit-micro-lipo-usb-liion-lipoly-charger-v1), USB-A, 100/500 mA switch | Charges the battery outside the pendant | £5.70 | The Pi Hut |
| [JST PH 2-pin cable, male header, 200 mm](https://thepihut.com/products/jst-ph-2-pin-cable-male-header-200mm) | Battery side of the adapter | £0.80 | The Pi Hut |
| [PicoBlade 1.25 mm 2-pin cable pair](https://www.thepihut.com/products/adafruit-1-25mm-pitch-2-pin-cable-matching-pair-40cm-long) | Board side of the adapter (the BAT socket is 1.25 mm) | £0.90 | The Pi Hut |
| microSD card, 16 GB or more, FAT32 | Recordings wait here until they're sent | ≈ £5 | any shop |
| [Foam double-sided tape](https://thepihut.com/products/double-sided-foam-tape-10m) | Holds the battery | £2.50 | The Pi Hut |
| M2 × 6 screw (a small set) | Fixes the loop to the board | ≈ £5 | Amazon UK |
| Braided cord, 3 mm | You need about 70 cm | ≈ £5 for 10 m | craft shop |
| Felt, 100% wool, 1 mm | The pocket. Wool doesn't melt | ≈ £2.50 a sheet | craft shop |
| EVA foam 3 mm and thin card | Padding between board and battery | not priced | craft shop |
| Printed loop, 15 × 8 × 2 mm | Hangs the pendant on the cord. About 0.2 g of PLA | print it yourself or use a print service | [`hardware`](hardware/) |

Running costs: Telegram, Google Drive and Apps Script are free. OpenAI charges for speech to text and for sorting the notes. For about 20 minutes of talking a day that's roughly £2–4 a month (my estimate, from [OpenAI prices](https://developers.openai.com/api/docs/pricing)).

## How it works

A thought takes a minute or two to reach Telegram. Everything after the pendant runs in your own Google account.

![How a thought travels: pendant, your Google script, OpenAI, Drive, Telegram](images/diagrams/how-it-works.png)

The audio stays on the card until your script confirms it arrived. If Wi-Fi drops, nothing is lost: the pendant sends it later.

## Build it, step by step

Do the software first, while the board is bare. Add the battery only when recording and sending work.

### 1. Set up Arduino IDE

1. Install Arduino IDE 2.
2. In Boards Manager, install **esp32 by Espressif Systems, version 3.1.1**. Not the newest one: Waveshare's libraries need 3.0.2 to 3.1.1.
3. Download [Waveshare's repo for this board](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-1.46) as a ZIP. Open `example/Arduino-3.1.1/libraries` and copy `lvgl` (8.3.10, already set up for this screen) and `ESP32-audioI2S-master` into `Documents/Arduino/libraries`.
4. Open [`firmware/ThinkingOutLoud/ThinkingOutLoud.ino`](firmware/) from this repo.
5. In the Tools menu set:
    - Board: **ESP32S3 Dev Module**. Pick it by hand. Auto-detect shows "ESP32 Family Device" without the menus you need
    - Flash Size: **16MB**. Set this first
    - Partition Scheme: **16M Flash (3MB APP/9.9MB FATFS)**
    - PSRAM: **OPI PSRAM**
    - USB CDC On Boot: **Enabled**
    - Flash Mode: **QIO 80MHz**

If you choose the partition before the flash size, you'll get "Sketch too big". The sketch is about 2.25 MB, 71% of the space.

### 2. Set up the Google script

This is the cloud part. It runs in your own Google account, so your notes don't go through my servers. I don't have any.

1. **Telegram.** Make a bot with @BotFather and copy its token. Send your bot any message. Then open `https://api.telegram.org/bot<your token>/getUpdates` in a browser and copy the number after `"chat":{"id":`.
2. **Drive.** Make a folder for the notes. Copy its ID: the part of the link after `/folders/`. Leave out the `?usp=drive_link` tail, it broke mine.
3. **OpenAI.** Create an API key on the OpenAI platform and add a little credit.
4. Go to script.google.com, make a new project and paste [`apps-script/Code.gs`](apps-script/).
5. Open Project Settings (the gear), then Script Properties, and add:
    - `SECRET_KEY`: a long word you invent, letters and digits. The same word goes into `secrets.h`
    - `OPENAI_API_KEY`: your key
    - `LLM`: `openai`
    - `TELEGRAM_BOT_TOKEN` and `TELEGRAM_CHAT_ID`
    - `NOTES_FOLDER_ID`: the folder ID from step 2
    - `LANG` (optional): `en` or `ru`, the language of your summaries
6. Choose `checkSetup` in the function menu and press Run. Google asks for permissions: click Advanced, then "Go to … (unsafe)". It says unsafe because the script is yours and not reviewed by Google. Every line should get a ✓.
7. Run `testSort` once. It sorts a test sentence into notes, so you know OpenAI answers. Then run `setupTriggers` once: it adds the evening summary at 21:00 and the weekly one on Sunday at 19:00.
8. Deploy, New deployment, type **Web app**. Execute as: **Me**. Who has access: **Anyone**. Copy the web app URL. "Anyone" sounds scary, but the script answers only when the secret word matches.

The audio isn't kept after it becomes text, unless you set `KEEP_AUDIO` to `true`.

### 3. Fill in secrets.h

In the sketch folder, copy `secrets.h.example` to `secrets.h` and fill it in:

- `WIFI_SSID_1`: your network name, exactly, with capitals and spaces
- `WIFI_PASS_1`: the password. Check there's no space at the end. Mine had one, and Wi-Fi wouldn't connect
- `WIFI_SSID_2` and `WIFI_PASS_2`: a second network, like your phone's hotspot. Leave them empty if you don't need one
- `APPS_URL`: the web app URL from step 2
- `SHARED_SECRET`: the same word as `SECRET_KEY`

`secrets.h` is in `.gitignore`, so it never goes to GitHub. Never post a screenshot of it either.

### 4. Flash it and test on the desk

1. Put the microSD card in (FAT32).
2. Plug in USB-C, choose the port, press Upload. Wait for `Hash of data verified` and `Hard resetting`.
3. Open Serial Monitor at 115200. You should see the version line, then Wi-Fi `connected`.
4. Press BOOT twice quickly, say one sentence, press BOOT once. The screen says it's sending. In 1–2 minutes the note is in Telegram.

Nothing after 3 minutes? In Apps Script open Executions (the list icon on the left). No `doPost` lines means the pendant never reached Google: check Wi-Fi and `APPS_URL`. A `doPost` with "forbidden" means the two secret words don't match.

### 5. Battery and felt pocket (my plan, not built yet)

The battery plugs into the board only through a small adapter, and it's charged outside the pendant. Why is in [Safety and privacy](#safety-and-privacy).

1. **Adapter.** Solder the JST PH cable to the PicoBlade half that plugs into the board's BAT socket: red to red, black to black. Cover each joint with heat-shrink.
2. **Check polarity with a multimeter before you plug anything in.** Cheap JST cables and batteries sometimes come with red and black swapped. Plus of the battery must meet plus of the BAT socket.
3. **Charge the battery** on the Adafruit charger with the switch on 500 mA. A 1200 mAh battery takes about 2.5–3 hours.
4. **Stack, from front to back:** board, then 3 mm EVA foam (the 2 × 10 pin header sinks into it, so you don't cut the pins), a circle of thin card, the battery on foam tape. The battery is a little wider than the board.
5. **Pocket.** Cut two circles of wool felt, about 56 mm: trace around the stack and add 3 mm. Cut a window in the front one for the glass. Glue the edges, but leave 15 mm open at the bottom for the battery plug. Cut slots for USB-C and the microSD card, and a 3 mm hole over the microphone on the back.
6. Bring the battery plug out of the bottom and connect it to the adapter.

![The stack, side view: the pins sink into the foam](images/diagrams/battery-stack.png)

![Battery connections: wearing it and charging it](images/diagrams/battery-wiring.png)

![Felt pocket pattern: two pieces](images/diagrams/felt-pocket.png)

Hold the felt against your board and mark the holes before you cut: I haven't measured where the microphone, USB-C and microSD sit on every board.

![Animation from the 3D model: the pendant comes apart into its layers and back](images/explode.gif)

This animation comes from my first 3D plan, made before the felt pocket: there the pins were trimmed and the battery sat on foam tape. Use the stack diagram above for the battery.

### 6. Loop and cord

1. Screw the printed loop to the top brass standoff of the board with the M2 × 6 screw.
2. Thread the cord through with a lark's head knot and pick a length that suits you.

To charge later: hold PWR for 2 seconds to switch off, unplug the connector at the bottom, put the battery on the charger. Unplug it the same way before you flash new firmware.

## How to use it

Two ways to control it: the BOOT button, or taps on the glass.

![Presses and taps: six screens](images/diagrams/presses-and-taps.png)

| You do | What happens |
| --- | --- |
| Press BOOT once | The screen wakes up |
| Press BOOT twice, quickly | Recording starts |
| Press BOOT once while recording | Recording stops and the thought is saved |
| Tap the dark screen | The screen wakes up (this counts as the first of three taps) |
| Tap three times, quickly | Recording starts |
| Tap once while recording | Recording stops |
| Tap twice when nothing is happening | Today's summary |
| Hold PWR for 2 seconds | Switches off |

There's no auto-stop on silence. I pause a lot when I think, and I didn't want it to cut me off. In v1.5 a recording can last up to 2 minutes, and a chime rings 10 seconds before the end. v1.6 raises that to 60 minutes, dims the screen after 30 seconds and sends long recordings in 5-minute parts, counting them on the screen ("3 of 9").

If Wi-Fi isn't there, recordings wait on the card. The pendant tries again every 15 minutes, or right away when you switch it on. Each file is deleted from the card only after Google says it got it. The clock sets itself from the internet when it powers up and once a day.

In Telegram you get a short note for each thought, a summary after 21:00, and a weekly summary on Sunday evening.

![The six Brass sky screens and what each animal means](images/screens.png)

These are my design mockups. My board runs the same art with firmware v1.4.

**Settings you can change** (in `config.h`):

| Setting | Default | What it does |
| --- | --- | --- |
| `TOL_MAX_REC_S` | 120 | Longest recording in seconds (3600 in v1.6) |
| `TOL_PART_S` | 300 | v1.6 only: length of each part sent to Google, in seconds |
| `TOL_MIC_GAIN` | 4 | Microphone volume, 1 to 8. Raise it if notes come out quiet |
| `TOL_TOUCH_WAKE` | 1 | 1 = a tap wakes the dark screen. 0 = it doesn't, and probably saves some battery |

## Make your own screens

You don't need to draw for this. I don't. I collected pictures I loved: brass folk ornaments, a sun and a moon with faces, little animals. I gave them to an AI helper, described the mood, and got three themes on a design canvas. The first was too dark for me, and I asked to swap the pastel second for something else. The third became Brass sky. Then two small scripts turned the drawings into pictures the board can show.

Here's the same path for a theme of your own. All my drawings are in [`design/components`](design/components/).

![The cast of Brass sky: fox, hare, swallow, horse, sun and moon, with the palette](images/cast.png)

### 1. Start with a story, not a style

Write down every state of the pendant. Then give each one a character and a few words. That's what makes a screen feel alive. Mine:

| State | Who's on screen | Words |
| --- | --- | --- |
| Waiting | A horse walks. The sun by day, the moon at night | press and talk |
| Recording | A hare, ears up with your voice. Loud words become stars | go on…, tell me more, I'm listening |
| Saved | A fox catches the new star | caught it, a new star in your sky |
| Sending | A swallow flies off | off to the sky |
| Your day | The sun with thoughts on orbits | a full sky today |

There are small screens for low battery, a missing card and switching off too. They need a line each, not a whole story.

### 2. Make a moodboard, then cut the colours down

Pick two backgrounds and one material. Mine are a sage sky, a burgundy sky and brass. Fewer colours also keep the backgrounds small, because each one is stored with 256 colours at most.

Use your references for the mood only. Draw your own characters. Don't copy someone else's artwork, a logo or a famous character.

### 3. Design for a round screen

![The round screen: the full picture, the text zone and the rim](images/round-screen.png)

### 4. Split every screen into layers

The background is one big picture. Anything that moves or appears is a small separate picture, a sprite. Words are drawn by the font. For movement, two frames are enough: my swallow and horse each have frame A and frame B, and the code swaps them.

![The saved screen taken apart: background, stars, fox and words](images/layers.png)

### 5. Turn the drawings into code

![From drawing to pendant: 5 steps](images/diagrams/drawing-to-pendant.png)

1. Draw each part as its own drawing on the design canvas (SVG).
2. `render_art.py` saves every drawing as a PNG. Backgrounds stay 412 × 412, sprites are cut to their edges.
3. `to_lvgl.py` packs all PNGs into one C file, `tol_art.c`. Backgrounds become 256-colour pictures, 1 byte per pixel. Sprites become 16-bit colour plus transparency.
4. Fonts go through LVGL's font converter, at the sizes you use. Mine are 72, 21, 19 and 15 px. I keep them uncompressed (`LV_USE_FONT_COMPRESSED 0` in `lv_conf.h`). Doto has no Cyrillic, so my theme is English only.
5. `ui.cpp` places the pictures and moves the sprites every 80 ms, only while the screen is on.
6. Flash, look at it on the real glass, adjust.

The pictures in this guide were made with the scripts in [`design/tools`](design/tools/).

### 6. Check the memory

The app space is 3 MB. With all the art my firmware takes 2.25 MB (71%), and the pictures are 821 KB of that. So there's about 870 KB left. Quick maths for your own pictures:

- a full background: 412 × 412 pixels × 1 byte ≈ 170 KB
- a sprite: 3 bytes a pixel, so a 204 × 136 fox ≈ 83 KB

### 7. Ask an AI helper for the heavy part

This is the prompt I'd start with now. Change the style line and attach your own pictures.

```
I'm building a pendant with a round 412 x 412 touch screen (Waveshare ESP32-S3-Touch-LCD-1.46, Arduino, LVGL 8.3).
Design screens for these states: waiting (day and night), recording, saved, sending, daily summary, low battery, no SD card.
Style: [your mood in a few words + reference pictures].
Give every state one character and a few short words. Use 2 background colours and 1 material.
Keep all text inside the central 290 x 290 px. Draw every character as a separate drawing so the code can move it.
Show me 3 different themes on a design canvas first.
When I pick one, write scripts that turn the drawings into LVGL C arrays: backgrounds as 256-colour images, sprites as 16-bit colour with alpha. Keep all the art under 800 KB.
```

## If something goes wrong

Most of these happened to me while I was building it.

| What you see | Why | What to do |
| --- | --- | --- |
| "Sketch too big" | Partition chosen before flash size | Set Flash Size to 16MB first, then the partition |
| Tools menu has no PSRAM or partition options | The IDE picked "ESP32 Family Device" | Choose ESP32S3 Dev Module by hand |
| "Failed to connect… No serial data received" | The pendant is asleep | Unplug, hold BOOT, plug in, let go, press Upload. After `Hard resetting`, plug the cable in again without BOOT |
| Serial Monitor is empty | USB CDC On Boot is off, or the board printed before the monitor opened | Set it to Enabled. Replug the cable with the monitor open |
| "connect failed: wrong password?" | A typo or a space in the password, or a 5 GHz network | Fix `secrets.h`. Use a 2.4 GHz network |
| Screen says "2 waiting", clock shows `--:--` | It has never got on Wi-Fi | Same as above |
| Clock is right, but "waiting" never goes away | It reaches the internet, Google refuses | Check Executions in Apps Script |
| `doPost` says "forbidden" | The secret words don't match | Make `SHARED_SECRET` and `SECRET_KEY` the same |
| `HTTP -1` and `esp-aes: Failed to allocate memory` | Not enough memory for HTTPS | Use the current firmware. Older versions had bigger screen buffers |
| Notes never land in Drive | The folder ID still has `?usp=drive_link` | Delete the tail |
| Notes sound muffled when you wear it | The microphone faces your chest | Make the 3 mm hole in the felt, or raise `TOL_MIC_GAIN` |
| Arduino IDE still shows the old code | It keeps the old file open | Close without saving and open again |
| "language server… EPIPE" in Arduino IDE | The code hints crashed | Ignore it. It doesn't affect the upload |

## Safety and privacy

**Don't charge the battery through the board.** By my reading of the schematic, the board's charger chip (ETA6098) is set for fast charging, about 2 A. A small LiPo is happiest at roughly 0.5–1 times its capacity, so 600–1200 mA for a 1200 mAh battery. I haven't measured the real current yet, so I play it safe: the battery charges on the Adafruit charger, and it's unplugged whenever the board is on USB.

- Check polarity with a multimeter every time you make or buy a cable.
- Use 100% wool felt. Synthetic felt can melt.
- The back of the board is covered only by felt. Don't wear it under wet clothes.
- A press in a pocket can start a recording that runs until the limit: 2 minutes in v1.5, an hour in v1.6. Lower `TOL_MAX_REC_S` if that worries you.

**Privacy.** It records only after you start it, and only until you stop it. The audio goes to your own Google script and then to OpenAI to become text. If that matters to you, read OpenAI's data policy first. The file is deleted from the card once Google confirms it, and the script doesn't keep the audio. Your notes live in your own Drive and Telegram.

Record yourself. If someone else is in the recording, ask them first.

Keep `secrets.h` and your API keys out of screenshots, videos and GitHub. If one leaks, change the secret word in both places and make a new key.

## Cost and thanks

| First year | Cost |
| --- | --- |
| Whisper Locket (parts £47–67, OpenAI ≈ £2–4 a month) | ≈ £75–115 |
| Plaud NotePin S + Annual Pro plan ([Plaud UK](https://uk.plaud.ai/collections/plaud-notepin-s-series)) | £258.99 |

To be fair, Plaud is a finished product with a proper app and 1,200 minutes a month. Mine is a DIY build. It's cheaper, and I can change anything in it.

**Thanks to:**

- [Waveshare](https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.46) for the board and its drivers
- Espressif for the ESP32-S3 chip and the Arduino core
- LVGL, which draws the screens
- [ESP32-audioI2S](https://github.com/schreibfaul1/ESP32-audioI2S) by schreibfaul1 (GPL-3.0)
- the [Doto](https://fonts.google.com/specimen/Doto) font by Óliver Lalan (SIL Open Font License)

If you build one, show me on Instagram: [@iot.ai.me](https://www.instagram.com/iot.ai.me/).

## License

- Code (firmware, Apps Script, the scripts in `design/tools`): [GNU GPL-3.0](LICENSE).
- Some files in the sketch come from Waveshare, Espressif and two open fonts: see [`NOTICE.md`](firmware/ThinkingOutLoud/NOTICE.md).
- Pictures, the 3D model and the screen drawings (`images/`, `3d/`, `design/components/`): [CC BY-NC-SA 4.0](LICENSE-ART.md). Use them for your own builds, credit Solder & Sugar, don't sell them.
- The Doto font: SIL Open Font License 1.1.

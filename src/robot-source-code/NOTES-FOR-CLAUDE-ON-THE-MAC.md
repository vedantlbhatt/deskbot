# Desk robot firmware: source code and how to rebuild it

This folder is the **exact source** of `deskbot-max-xl-ONEFILE.bin`: the same files that were compiled to make it.
It runs on the Waveshare ESP32-S3-Touch-AMOLED-2.41 (with case).

## Files
- `deskbot/deskbot.ino`: empty Arduino sketch stub; all code is in `main.cpp`.
- `deskbot/main.cpp`: everything: drawing, moods, servos, WiFi setup (WiFiManager), web page server, countdown, quiet hours.
- `deskbot/page.h`: the phone control page (HTML/JS, served by the robot).
- `deskbot/config.h`: board choice and settings. **This screen is `BOARD 3`**: `SCREEN_W 600`, `SCREEN_H 450`, used landscape.
  - `AMOLED_FLIP 1` turns the picture upside down.
  - `ROBOT_NAME`: `deskbot-a` for robot 1, `deskbot-b` for robot 2.
- `deskbot/pairlink.h`: the robot-to-robot link (MQTT over a public relay, shared pair code).
- `deskbot/addons.h`: optional arms, light ring, speaker, driving base. All off for this build.
- `deskbot/Arduino_SH8601.h`: the AMOLED panel driver, plus V1/V2 board detection.
- `deskbot/textclean.h`: text cleanup for messages.
- `tests/`: host-side tests (`run_draw.sh` draws every screen at 4 sizes and checks nothing is off-screen; `run_tz.sh` checks time zones and countdowns).

## Where the eyes are
- **`main.cpp`, `void drawEyes()`** (around line 310): draws both eyes and the mouth every frame.
  - It uses `gfx` (Arduino_GFX), `U(x)` to scale sizes written for a 240-px-high screen, `eyeColor` (RGB565, default `0x07FF` cyan), `mood`, `blinkAmount()`, `lookX`/`lookY` for glances, and `orbX`/`orbY`, a 3-pixel drift that limits AMOLED burn-in.
- **Moods:** `enum Mood { HAPPY, NEUTRAL, SLEEPY, SURPRISED, LOVE, WINK, SAD }`. The phone page and the pair link set them.
- **Frame timing:** `loop()` redraws about every 40 ms. Keep `drawEyes()` under about 70 ms on this screen (`drawMs` in `/api/state`).
- **To change the eye style** (for example VoCat-style eyes): replace the inside of `drawEyes()`. Keep its inputs (mood, blink, look, orb drift), and leave everything else as it is. The control page, WiFi setup and robot link don't depend on how the eyes look.
- **After editing, run `tests/run_draw.sh`** so nothing draws off-screen.

## Build (must match exactly, or the result may not start)
- **Arduino ESP32 core 2.0.17** (Espressif "esp32" board package, version 2.0.17).
- **Libraries, exact versions:**
  - GFX Library for Arduino **1.4.9**
  - WiFiManager **2.0.17**
  - PubSubClient **2.8**
  - Adafruit NeoPixel **1.12.3**
  - Motoron **1.5.0**
- **Board:** ESP32S3 Dev Module, with:
  - Flash Size 16MB
  - PSRAM "OPI PSRAM"
  - Partition Scheme "16M Flash (3MB APP/9.9MB FATFS)"
  - USB CDC On Boot "Enabled"
- **With arduino-cli,** from the folder that holds `deskbot/`:
  ```
  arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=cdc" \
    --build-property "compiler.cpp.extra_flags=-DBOARD=3" --output-dir out deskbot
  ```
  Add `-DAMOLED_FLIP=1` to the flags for the flipped picture.
- **Upload:** use the Arduino IDE's Upload button, or `arduino-cli upload`, or esptool with the pieces in `out/`. Upload writes bootloader + partitions + app. A plain Upload is enough; no need to make a ONEFILE.

## Safety
- **A backup comes first.** The board's original contents were (or should be) saved with `esptool read-flash 0 0x1000000` before any change.
- **Waveshare's own factory files** (V1 and V2) restore the board as it came: erase, then write at `0x0`.

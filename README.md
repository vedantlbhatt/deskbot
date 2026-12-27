# Deskbot

A desk robot with animated eyes on a Waveshare ESP32-S3-Touch-AMOLED-2.41 (600x450 touch screen). Its faces and animations run without WiFi. With WiFi, a phone can control it from anywhere through a small website.

![Faces](faces-happy.gif)

## What is in here

| Path | What it is |
|---|---|
| `src/robot-source-code/deskbot/` | The robot's software (Arduino, C++) |
| `src/robot-source-code/tests/` | Checks that run on a computer |
| `src/deskbot-cloud/` | The website that connects a phone to the robot (Node, no dependencies) |
| `src/original-deskbot/` | The software as it was before the changes here |
| `deskbot-saanjhh-flipped-APP.bin` | Ready-made build for a screen mounted upside down |

The ready-made build is slightly older than the source: the robot's own page in it lacks the newest Send button messages. The website has them.

## Using it

- Tap the screen for the menu: animations, faces, a surprise, and **Phone**.
- To connect a phone, tap **Phone** on the robot, open the website and type the 6-digit code. Each code works once.
- Hold a finger on the Phone screen to disconnect every phone.
- With no known WiFi, the robot opens its own setup network, "Deskbot-Setup".

## How the phone reaches the robot

The robot keeps an encrypted connection open to the website and asks for work. The website hands it each tap from the phone, and the robot passes it to its own web server. Nothing has to be opened on the home router.

The robot identifies itself with a secret made on its own chip. A phone gets a signed cookie after pairing.

## Building the robot software

Use these exact versions: ESP32 Arduino core 2.0.17, GFX Library for Arduino 1.4.9, WiFiManager 2.0.17, PubSubClient 2.8.0, Adafruit NeoPixel 1.12.3, Motoron 1.5.0.

```bash
cd src/robot-source-code
arduino-cli compile \
  --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=cdc" \
  --build-property "compiler.cpp.extra_flags=-DBOARD=3 -DAMOLED_FLIP=1" \
  --output-dir out deskbot
```

Leave out `-DAMOLED_FLIP=1` if the picture is upside down.

To update a robot that already runs this software, write only the app. WiFi, settings and the saved photo stay:

```bash
esptool --chip esp32s3 --port PORT write-flash 0x10000 out/deskbot.ino.bin
```

A new board needs a full install first. See `src/robot-source-code/FLASHING.txt`, and back up the board before you start.

`cloud.h` holds two addresses. `CLOUD_HOST` is the one the robot connects to, and `CLOUD_PAGE` is the one shown on its screen. Change both for your own website.

## Running the website

It needs one setting, `KEY`: a long random text of at least 32 characters that signs the phone cookies. Keep it out of this repo.

```bash
cd src/deskbot-cloud
KEY=$(openssl rand -hex 32) LOCAL=1 node server.js
```

It is hosted on Railway. Publish changes with `railway up` from that folder. After changing the robot's `page.h`, run `python3 make_page.py` first (needs Pillow).

## Checks

```bash
bash src/robot-source-code/tests/run_draw.sh
bash src/robot-source-code/tests/run_motion.sh
bash src/robot-source-code/tests/run_tz.sh
node src/deskbot-cloud/test.js
```

## Credits

The eyes and animations come from [VoCat Eyes](https://github.com/velxio/cute-desktop-robot) by Velxio, under the MIT License (`src/robot-source-code/deskbot/src/vocat/LICENSE`).

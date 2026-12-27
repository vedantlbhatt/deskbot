#pragma once
// ---------- per-robot settings: change NAME for the second robot ----------
#ifndef ROBOT_B
#define ROBOT_NAME      "deskbot-a"     // reachable at http://deskbot-a.local  (second one: deskbot-b)
#else
#define ROBOT_NAME      "deskbot-b"     // the second robot (built with -DROBOT_B, or change the line above by hand)
#endif
#define SETUP_AP_NAME   "Deskbot-Setup" // WiFi network the robot opens the first time

// ---------- which robot this is ----------
// BOARD 1 = "Monty": Seeed XIAO ESP32-S3 + a small one-colour OLED screen (the robot from the reel)
// BOARD 0 = Waveshare ESP32-S3-Touch-LCD-1.69 colour touch screen board (the cube-head robot, and Monty's "Wide" face)
// BOARD 2 = Waveshare ESP32-S3-Touch-AMOLED-1.8: 368x448 AMOLED touch unit with speaker, microphone and motion sensor ("Monty Max")
#ifndef BOARD
#define BOARD 1
#endif

#if BOARD == 1
// XIAO ESP32-S3 pads:  D0 = turn servo, D1 = nod servo, D2 = touch wire (optional), D3 = buzzer (optional),
//                      D4 = screen SDA, D5 = screen SCL
#define PIN_PAN   1          // D0
#define PIN_NOD   2          // D1
#define TOUCH_PIN 3          // D2: a wire to one of the screen's screws makes the head pettable. -1 = not fitted
#define BUZZER_PIN 4         // D3: small passive buzzer to GND. -1 = not fitted
#define I2C_SDA   5          // D4
#define I2C_SCL   6          // D5
#define OLED_ADDR 0x3C
#ifndef OLED_SH1106
#define OLED_SH1106 1
#endif                       // 1 = 1.3-inch screens (SH1106 chip). 0 = 0.96-inch screens (SSD1306 chip). Wrong one shows a shifted or noisy picture.
#define SCREEN_W 128
#define SCREEN_H 64
#define SCREEN_MONO 1
#define NOD_LIMIT_UP_DEG   30.0f
#define NOD_LIMIT_DOWN_DEG 18.0f   // the face plate meets the neck beyond about 25 down
#define GLOW_PIN  44         // D7
#elif BOARD == 3
// Waveshare ESP32-S3-Touch-AMOLED-2.41 (from Waveshare's own example sketch and pinout picture). 600 x 450 AMOLED, RM690B0 chip,
// FT6336 touch. Everything the robot needs is on the 34-pin socket strip on its back: nothing is soldered to this board.
#define LCD_SDIO0 11
#define LCD_SDIO1 12
#define LCD_SDIO2 13
#define LCD_SDIO3 14
#define LCD_SCLK  10
#define LCD_CS    9
#define I2C_SDA   47         // also on the socket strip: SDA
#define I2C_SCL   48         // also on the socket strip: SCL
#define EXPANDER_ADDR 0x20   // TCA9554. V2 boards: pin 0 = screen reset, pin 1 = touch reset. V1 boards: wired differently (see screenResets in main.cpp)
#ifndef AMOLED_FLIP
#define AMOLED_FLIP 0        // 1 = turn the picture upside down (if the unit sits the other way round in its cradle)
#endif
#define PIN_PAN   8          // socket 8 (turn servo). NOT 18: on late V1 boards 18 is joined to the screen's sync output, on V2 it is the expander's interrupt line
#define PIN_NOD   38         // socket 38 (nod servo)
#define SCREEN_W 600         // used lying on its side: 600 wide, 450 high
#define SCREEN_H 450
#define SCREEN_MONO 0
#define SCREEN_DIM  40       // brightness of 255 during quiet hours
#define NOD_LIMIT_UP_DEG   30.0f
#define NOD_LIMIT_DOWN_DEG 18.0f
#define GLOW_PIN  41         // socket GPIO41
#define BUZZER_PIN 42        // optional passive piezo buzzer between socket GPIO42 and GND (this board has no speaker)
#elif BOARD == 2
// Waveshare ESP32-S3-Touch-AMOLED-1.8 (from Waveshare's pin_config.h and pinout picture)
#define LCD_SDIO0 4
#define LCD_SDIO1 5
#define LCD_SDIO2 6
#define LCD_SDIO3 7
#define LCD_SCLK  11
#define LCD_CS    12
#define I2C_SDA   15         // also on the pad row: SDA
#define I2C_SCL   14         // also on the pad row: SCL
#define EXPANDER_ADDR 0x20   // TCA9554: its pins 0..2 hold the screen and touch chips in reset until driven high
#ifndef AMOLED_PANEL
#define AMOLED_PANEL 0       // 0 = find out at start-up. 1 = first version (SH8601 screen chip). 2 = V2, sold from mid-2026 (CO5300).
#endif
#define AMOLED_FLIP 0        // 1 = turn the picture upside down (if the unit sits the other way round in its cradle)
// The pad row is 1.27 mm pitch, so the pads used are chosen to never be neighbours:
//   pad 1 VBUS (5 V in), pad 4 GND, pad 9 IO17 (turn servo), pad 11 IO38 (nod servo)
#define PIN_PAN   17         // pad IO17
#define PIN_NOD   38         // pad IO38
#define SCREEN_W 448         // used lying on its side: 448 wide, 368 high
#define SCREEN_H 368
#define SCREEN_MONO 0
#define SCREEN_DIM  40       // brightness of 255 during quiet hours
#define NOD_LIMIT_UP_DEG   30.0f
#define NOD_LIMIT_DOWN_DEG 18.0f
#define GLOW_PIN  41         // pad IO41
#ifndef ADDON_VOICE
#define ADDON_VOICE 1        // the unit has its own speaker and sound chip (ES8311): chimes need no extra parts
#endif
#define VOICE_CODEC 1        // 1 = talk to the ES8311 sound chip first
#define VOICE_MCLK  16
#define VOICE_PA    46        // speaker amplifier on/off
#else
// Waveshare ESP32-S3-Touch-LCD-1.69 (from Waveshare pin_config.h)
#define LCD_DC   4
#define LCD_CS   5
#define LCD_SCK  6
#define LCD_MOSI 7
#define LCD_RST  8
#define LCD_BL   15
#define TP_RST   13
#define TP_INT   14
#define LCD_ROTATION 1      // landscape. If the picture is upside down, change to 3.
#define PIN_NOD  17         // solder pads on the board edge
#define PIN_PAN  18
#define I2C_SDA 11
#define I2C_SCL 10
#define SCREEN_W 280
#define SCREEN_H 240
#define SCREEN_MONO 0
#define NOD_LIMIT_UP_DEG   25.0f
#define NOD_LIMIT_DOWN_DEG 25.0f
#define GLOW_PIN  3
#endif

// ---------- servos ----------
// Pulse widths in microseconds. Tune per robot from the web page's "Calibrate" section.
#define SERVO_MIN_US 500
#define SERVO_MAX_US 2500     // 500..2500 us = roughly 0..180 deg on MG90S
#define PAN_LIMIT_DEG  60.0f  // +- from centre (the cable to the head limits this; do not raise)
#define NOD_LIMIT_DEG  (NOD_LIMIT_UP_DEG > NOD_LIMIT_DOWN_DEG ? NOD_LIMIT_UP_DEG : NOD_LIMIT_DOWN_DEG)
#define MAX_SPEED_DPS 140.0f
#define MAX_ACCEL_DPS2 500.0f
#define NOD_HOLD (BOARD == 2 || BOARD == 3)   // big-screen heads are heavy: the nod servo is never let go, or the head would sag
#define MAX_JUMP_DEG 6.0f    // most the commanded angle may change in one motion step (matters only if the loop runs slower than 43 ms)
#define TRIM_MAX_US 330      // calibration trim limit: more would push a full turn into the end of the pulse range
#define IDLE_RELEASE_MS 1500  // stop driving a servo this long after it arrives (kills the hum)
#define NOD_RELEASE_WINDOW_DEG 10.0f  // only let the nod servo relax near level


// ---------- pair link (optional): lets two robots reach each other over the internet ----------
// Both robots connect to a public MQTT message broker and listen on a topic named after a secret
// pair code you type into both robots' web pages. No account needed. Leave the code empty to stay offline.
#define PAIR_BROKER "broker.hivemq.com"
#define PAIR_PORT   8883       // TLS

// ---------- optional add-ons (0 = not fitted) ----------
#ifndef ADDON_ARMS
#define ADDON_ARMS  0          // 1 = two arm servos (Monty: straight on pads D8 and D9. Cube: on a PCA9685 servo driver)
#endif
#if BOARD == 3
#define ARM_PIN_L   39         // socket GPIO39
#define ARM_PIN_R   40         // socket GPIO40
#elif BOARD == 2
#define ARM_PIN_L   40         // pad IO40
#define ARM_PIN_R   42         // pad IO42
#else
#define ARM_PIN_L   7          // Monty only: D8
#define ARM_PIN_R   8          // Monty only: D9
#endif
#define ARMS_ADDR   0x41       // bridge the A0 pad on the driver board
#define ARMS_INVERT 0          // 1 if both arms move the wrong way
#ifndef ADDON_GLOW
#define ADDON_GLOW  0          // 1 = NeoPixel ring in the base
#endif
#if BOARD != 0
#define GLOW_PIXELS 24         // the halo ring on top of Monty's base
#define GLOW_MAX_BRIGHTNESS 40 // of 255: keeps 24 lights under about 0.25 A
#else
#define GLOW_PIXELS 16
#define GLOW_MAX_BRIGHTNESS 60 // of 255: keeps the ring under about 0.25 A
#endif
#ifndef ADDON_VOICE
#define ADDON_VOICE 0          // 1 = MAX98357A amplifier + small speaker (Monty's Speaker body). Uses D8, D9, D10, so not together with arms.
#endif
#if BOARD == 3
#define VOICE_BCLK  7          // socket GPIO7
#define VOICE_LRC   6          // socket GPIO6 (shared with the card slot: no memory card together with the Speaker body)
#define VOICE_DIN   1          // socket GPIO1
#define VOICE_CODEC 0
#define VOICE_MCLK  -1
#define VOICE_PA    -1
#elif BOARD == 2
#define VOICE_BCLK  9
#define VOICE_LRC   45
#define VOICE_DIN   8
#else
#define VOICE_BCLK  7          // D8
#define VOICE_LRC   8          // D9
#define VOICE_DIN   9          // D10
#define VOICE_CODEC 0
#define VOICE_MCLK  -1
#define VOICE_PA    -1
#endif
#define VOICE_VOLUME 0.25f     // 0..1
#ifndef ADDON_DRIVE
#define ADDON_DRIVE 0          // 1 = Scoot or Tank (2 motors), 2 = Crab (4 mecanum), 3 = Orbit (3 omni)
#endif
#define DRIVE_MAX_POWER 400    // of 800. Raise slowly: fast robots fall off desks.
#define DRIVE_INVERT 0b0000    // one bit per motor: set it if that wheel turns backwards
#define DRIVE_NEEDS_EDGE_SENSORS 1   // 1 = refuse to drive (spin only) when the edge sensors do not answer
#define EDGE_ADDR 0x48         // ADS7830 8-channel analog reader for the QTR edge sensors
#define EDGE_THRESHOLD 170     // of 255. A sensor reading above this sees no desk under it.

// ---------- clock (for the countdown face and quiet hours) ----------
#define NTP_SERVER "pool.ntp.org"

#if ADDON_VOICE && ADDON_ARMS && BOARD == 1
#error "On Monty the speaker and the arms use the same pads: switch on only one of ADDON_VOICE and ADDON_ARMS"
#endif

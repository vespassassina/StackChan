# StackChan Upgrades

A community fork of [m5stack/StackChan](https://github.com/m5stack/StackChan)
(MIT) for the M5Stack CoreS3 StackChan robot. It keeps everything the factory
firmware does and adds body skills, a local API, and a calmer, quieter robot.

**It still works with the official M5 servers and the M5 app.** Every
connection change here is additive and opt-in. Nothing needs a self-hosted
server.

> Status: a hobby fork built on one robot. Host tests pass; many behaviours
> were checked over the network or serial, not always by eye. See
> [What is verified](#what-is-verified). Use at your own risk, and never
> force-turn the servos by hand.

## Prebuilt image
`bin/stackchan-v0.4.6-full.bin` is the whole flash image (bootloader,
partitions, app, assets). Flash it at 0x0; see [bin/README.md](bin/README.md).

## What you get

### Body and behaviour
- **Calm head.** Idle moves are small and slow, 12 to 25 s apart. Gestures
  (nod, shake, thinking look, surprise) are about half the stock size and
  limited to one per 20 s. Every servo is capped at 35 deg/s. A gesture
  pauses face tracking, so it always plays.
- **Standby behaviour** you can tune (lively level, pace) from Setup >
  Behaviour or by tool. Saved across reboots.
- **Touch gestures** on the three head zones: tap, double tap (toggles chat
  without the wake word), long press, swipe, double swipe. Phantom touches
  are filtered: a touch must be firm, last 100 ms, and never counts while the
  head moves.
- **Motion reactions.** Pick-up, tilt and shake. Shaking cancels a running
  reminder.
- **Night mode.** Sleepy face and a dim screen from 21:00 to 07:00.
- **Auto dim** from the ambient light sensor (never at night; a manual change
  is respected). It never dims while the Setup app is open.
- **Sleep and wake.** One tool puts the robot to sleep (screen, LEDs, head
  moves and tracking off) and restores the previous state on wake.
- **Face tracking and search** on the device (esp-dl): a slow search sweep
  at boot, on head touch, on wake word and when something comes close
  (proximity sensor). A face must be seen in agreeing frames before the head
  follows it. An option, on by default; the tracker unloads after 60 s idle.
- **Colour follower.** A hand or object that moves in view, or a proximity
  edge, locks onto its colour. The head follows it for up to 12 s, holds when
  it pauses, and returns to the last face when it leaves.
- **More faces.** Worried, thinking, scared, cool, nerdy, inquisitive,
  unsatisfied.
- **Conversation feel.** Lip sync to audible sound only, a thinking cue and
  reply gestures.
- **Only deliberate acts start a chat:** the wake word, a double tap on the
  head or a tap on the screen. A single touch or a wave only lights up.
- **Barge-in** (option, off by default): talk over the robot to stop it.
  Device echo cancellation plus a double-talk gate: your voice must beat the
  robot's own echo by 3 dB. In a loud reply you may need to raise your voice.
- **Two mic gains,** one while the robot speaks and one otherwise, set in
  Setup > Audio.
- **No-talking mode** (option): after a quiet spell the robot stops chiming
  for attention.
- **Camera tuning.** GC0308 exposure and contrast written at start, so the
  image is no longer underexposed.

### Screen
- **Pomodoro and reminder cards.** OK on the card stops the alarm.
- **Toast messages** (`show_message`), optional **subtitles** under the avatar
  (off by default).
- Quiet boot: faster start, no vendor update prompts, a short rainbow on the
  LEDs when ready.

### LEDs
- Strictly off when not interacting. Always allowed: low-battery pulse and
  error. Outside sleep hours (07:00 to 21:00) also: timer alarms, attention
  requests and notifications. During a conversation: a blue pulse, colours
  and motion that follow the phase and emotion, a wave and a touch glow.
  A white comet runs during a firmware update.

### Local API (opt-in)
- `POST http://<robot-ip>:8080/mcp`, JSON-RPC, the same tools the AI agent has.
- Off by default. Turn it on in Setup > Network API. The robot makes a short
  token and shows it on screen. Send it as `Authorization: Bearer <token>`.
- Three wrong tokens lock it out for a minute (429). Plain HTTP on your LAN
  only: do not expose it to the internet.
- Wi-Fi now stays on in the launcher, so the API answers without opening the
  AI agent.

### Web setup
- Opened from Setup on the robot: behaviour, face tracking, barge-in, quiet
  time and audio settings in a browser. The key is kept across visits.

### Robot tools (`self.robot.*`)
About 30 tools for the AI agent and the Local API: `get_status`,
`get_sensors`, `set_head_angles`, `get_head_angles`, `look_at`,
`move_head`, `look_at_me`, `play_gesture`, `set_emotion`, `set_led_color`, `play_sound`,
`request_attention`, `show_message`, `set_subtitles`, `track_face`,
`search_face`, `face_state`, `listen_environment`, `set_standby_behavior`,
`set_auto_dim`, `sleep`, `create_reminder`, `get_reminders`,
`stop_reminder`, `stop_alarm`, `pomodoro`, `get_pomodoro`, `get_options`,
`set_options`, `get_event_log`. Descriptions are
kept short to save the agent's context.

### Fixes
- `set_standby_behavior` no longer re-enables standby when only `pace` is set.
- `get_reminders` escapes the message text; `get_sensors` takes the display
  lock for head angles.
- Wake word crash from low internal RAM: allocation limits and Wi-Fi buffers
  trimmed (free RAM after wake-word start rose from 8 KB to 21 KB).
- Wi-Fi power-save floor raised to MIN_MODEM to reduce stalls (effect not yet
  proven).
- Tracker log noise cut to once per second. Debug streams and calibration
  logs removed (v0.4.4): the idle log is about 8 times shorter.
- Free internal RAM while active up from about 19 KB to 52 KB.
- Wi-Fi stays on before the AI agent starts, so the Local API answers from
  the launcher. Closing the agent no longer drops the network.
- After Change Wi-Fi ends (saved or cancelled) the robot reconnects at once,
  with no reboot.
- A listen with no talking ends after 2 minutes, back to standby (v0.4.5).
- No shutter sound when taking a photo (v0.4.5).
- Colour follower locks at range and moves smoothly (v0.4.6).
- Optional idle snapshot, off by default (v0.4.6).
- Idle face resets to neutral after 3 s; a hand near the face shows a happy face, not an angry one (v0.4.6).
- Setup never auto dims the screen while you are in it.
- Tracking LEDs: green for an object, white for a face; a face always wins over an object.
- Head pads more sensitive, with a ghost-touch guard and a 10 s ignore window after boot while they calibrate.
- Listening restarts after every reply; idle LEDs at 10 %.
- Head speed 1000; the voice codec runs at 60 kbps for clearer speech.
- MCP tools are listed by importance, settings last, so a single page of the tool list holds the useful ones.
- Servo bus access is serialised with a mutex: position reads no longer collide between tasks (94 failed reads in 40 s before, 1 after) (v0.4.16).

### Removed
- Stock dance, ezdata, espnow and app-center apps, and the vendor OTA prompt.
- Head turn toward the voice: this board's second mic channel is an echo
  reference, so direction cannot be measured.

## Guide: signals, emotions, pictures, web setup

### LED meaning

| What you see | Meaning |
|---|---|
| All 12 green | Tracking an object (colour lock or motion lock) |
| All 12 white | A face is seen, or the robot is coasting on one |
| Blue pulse, moving colours | A conversation; colour and motion follow the phase and the emotion |
| White comet | Firmware update running |
| Low-battery pulse, error | Always allowed |
| Alarm, cue, notification | Allowed 07:00 to 21:00 only |
| Off | Idle and nothing to say |

- A face always wins over an object. Objects count only when the proximity sensor reads near.
- The tracking colour holds for 1.2 s after the last detection, so brief drop-outs do not flicker.
- Idle priority: rainbow, alarm, cue, tracking, battery. Tracking is not shown during a conversation or at night.
- Idle brightness is capped at 10 % (25 of 255). Conversation LEDs stay at 90/255.

### Emotions

The brain sets them with `self.robot.set_emotion`: `neutral`, `happy`, `angry`, `sad`, `doubt`, `sleepy`, `worried`, `thinking`, `scared`, `cool`, `nerdy`, `inquisitive`, `unsatisfied`, `stressed`, `straining` (alias `pushing_hard`). Each changes the face. The LED mood follows the emotion.

### Picture uploading (idle snapshot)

Optional. **Off by default.** Turn it on in web setup (Behaviour, Idle snapshot).

1. The robot is idle for 30 s: not quiet, not asleep, not in settings.
2. It takes one photo. The photo is not shown on the screen.
3. It sends the photo to the brain at `<brain host:port>/xiaozhi/v1/vision`. Host and port come from the saved OTA address. A URL the brain announces overrides it and is saved.
4. The brain finds the robot by its MAC (`Device-Id`). No token is needed.
5. A remark back within 10 s opens speech mode, and the agent gets it as a note. `NOTHING`, an error or a late reply keeps the robot idle.

The camera tool `self.camera.take_photo` also exists (xiaozhi built-in). Spec: `docs/specs/idle-snapshot.md`. Where the brain stores the photos is brain-side and not covered here.

### Using the web setup

1. On the robot: Setup, Wi-Fi, Web setup. The screen shows a QR code.
2. Scan it with a phone on the same Wi-Fi. The link is `http://<robot ip>/?k=<key>`. The server listens on port 80 and runs only while that screen is open.
3. The key is kept, so the link stays the same from visit to visit.
4. Three wrong keys lock it and drop the key. Open Web setup on the robot again to get a new one.
5. Change fields and press the tick on the card. Each card saves on its own.

| Card | Fields |
|---|---|
| Brain & OTA | OTA endpoint, brain host, API port, OTA port, OTA path, token |
| Xiaozhi Voice | Server URL (empty uses the OTA reply), token |
| Robot API | Switch the local API on or off; shows the endpoint and token |
| Device | Brightness, timezone, idle-off minutes, off while charging |
| Audio | Volume, echo cancel, barge-in, barge-in gap, mic gain while speaking and while silent |
| Behaviour | Standby moves, lively, auto-dim, night dim, quiet mode and delay, subtitles, face tracking and rate, wave triggers interaction, idle snapshot |
| Network | Fixed IP, mask, gateway, DNS |
| M5 cloud | One button: back to the M5 cloud |

## What is verified
- **Host tests** (pure logic: gestures, touch, LEDs, night schedule, sleep
  memo, behaviour codec, tracking filter, servo limits, double-talk gate):
  37 of 37 pass (last run before v0.4.15).
- **On the robot, over the network:** Local API auth, lockout, tool calls,
  sleep and wake, standby settings. Barge-in over 10 long replies: no
  self-interrupts.
- **Not confirmed by eye or long run:** LED looks, screen dim and sleep, the
  Behaviour page, 2 h Wi-Fi soak, settings persistence across a reboot, face
  lock against ground truth.

## Build

```bash
. ~/esp/esp-idf-v6.1.1/export.sh   # ESP-IDF v6.1.1, target esp32s3
cd firmware
python3 fetch_repos.py             # third-party components (see repos.json)
idf.py build
idf.py -p <port> flash
```

Host tests:

```bash
cd firmware
cmake -S tests -B /tmp/sc-tests && cmake --build /tmp/sc-tests && ctest --test-dir /tmp/sc-tests
```

## Staying close to upstream
Changes live in `main/stackchan/`, `main/hal/` and a few app files so merges
from `m5stack/StackChan` stay small. The factory connection and pairing path
is untouched.

## Licence
MIT. Copyright (c) 2026 M5Stack Technology CO LTD (upstream) and the
StackChan Upgrades contributors. Third-party components are fetched at build
time from `firmware/repos.json`, not vendored here.

---

# StackChan Open-Source

<img src="https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1205/K151_stack_chan_main_pictures_01.webp" width="60%">

Here are StackChan related open-source resources, including source code of the StackChan firmware, remote controller firmware, mobile app (iOS and Android), and server. 

Update of this repo could be a little late than the released firmware and mobile app. 

----

<img src="https://cdn.shopify.com/s/files/1/0056/7689/2250/files/5a589623895f65487717894d9240f6b8.png" width="60%">

**StackChan is a super kawaii AI desktop robot co-created by M5Stack and the user community.** It uses the M5Stack **flagship IoT development kit [CoreS3](https://docs.m5stack.com/en/core/CoreS3)** as its main controller, powered by an ESP32-S3 SoC featuring a 240 MHz dual-core processor, with 16MB Flash and 8MB PSRAM onboard, and supporting Wi-Fi and BLE. The main unit also integrates a 2.0-inch capacitive touch display with a high-strength glass cover, a 0.3 MP camera, a proximity & ambient light sensor, a 9-axis IMU (accelerometer + gyroscope + magnetometer), a microSD card slot, a 1W speaker, dual microphones, and power/reset buttons. 

The **robot body**, connected to the main unit, includes a USB-C interface for power and data, a 550 mAh battery, two feedback servos (360-degree continuous rotation on the horizontal axis and 90-degree movement on the vertical axis), two rows totaling 12 RGB LEDs, infrared transmitter and receiver, a three-zone touch panel, and a full-featured NFC module. 

The **factory firmware** is feature-rich, including an AI Agent, lively and expressive animations, ESP-NOW wireless remote control, and online app downloads. It can connect to a mobile app for video viewing, remote avatar control, and more, and also supports online updates (OTA). The product also supports programming via Arduino, UiFlow2, and other methods, and can connect to various expansion units in the M5Stack ecosystem, making it easy to implement a wide range of custom functions. 

> ⚠️ Do not forcibly rotate any movable parts connected to the motors by hand when you are unsure whether the motors are powered and under control, as this may cause hardware damage. 

- Purchase link: [M5Stack Official Store](https://shop.m5stack.com/products/stackchan-kawaii-co-created-open-source-ai-desktop-robot) | [淘宝 Taobao](https://item.taobao.com/item.htm?id=1042238294510)

- Product document page: [English](https://docs.m5stack.com/en/StackChan) | [日本語](https://docs.m5stack.com/ja/StackChan) | [中文](https://docs.m5stack.com/zh_CN/StackChan)

- Board support package: https://github.com/m5stack/StackChan-BSP

Thank you to the contributors of the StackChan community, especially: 

| ![](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1205/avatar_stack_chan.jpg) | ![](https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1205/avatar_takao.jpg) |
| -------------------------------------------------------------------------------- | --------------------------------------------------------------------------- |
| [@stack_chan](https://x.com/stack_chan)                                          | [@mongonta555](https://x.com/mongonta555)                                   |
| Shinya Ishikawa                                                                  | Takao Akaki                                                                 |

### Motion defaults

Idle head movement is small and slow: a move every 12 to 25 s at the default level, and a gesture at most once every 20 s. Night mode runs 21:00 to 07:00 local time.

### Setup defaults

Only AI.AGENT shows in the launcher. Avatar, Dance, ESPNOW remote, Ezdata and App Center stay installed; turn them on in Setup > Apps > App visibility. Devices with a saved choice keep it.

### Pomodoro

MCP tool `self.robot.pomodoro` (`action`: start or stop). 25 min focus, 5 min break, 15 min after every 4th focus. A countdown shows at the bottom; each change shows a reminder card with a sound.

## Local API

Off by default. Setup > Network API > Local API switches it on and shows a 4-character token.

```bash
curl -s -X POST http://<robot-ip>:8080/mcp -H "Authorization: Bearer <token>" \
  -H "Content-Type: application/json" -d '{"jsonrpc":"2.0","id":1,"method":"tools/list"}'
```

Needs the AI agent running (503 otherwise). `initialize` and `self.camera.take_photo` are blocked. Five wrong tokens lock it for a while (429).

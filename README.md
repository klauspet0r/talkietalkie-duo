<p align="center">
  <img src="assets/hero.svg" alt="TalkieTalkie Duo — Say it here, hear it there. A ribbon connects two speaker boxes." width="100%">
</p>

<p align="center">
  <a href="https://github.com/klauspet0r/talkietalkie-duo/actions/workflows/ci.yml"><img src="https://github.com/klauspet0r/talkietalkie-duo/actions/workflows/ci.yml/badge.svg?branch=dev" alt="CI"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPLv3-1766AE.svg" alt="License: GPLv3"></a>
  <a href="https://docs.waveshare.com/ESP32-S3-AUDIO-Board"><img src="https://img.shields.io/badge/board-ESP32--S3--AUDIO--Board-FFB23E.svg" alt="Board: Waveshare ESP32-S3-AUDIO-Board"></a>
  <a href="https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/"><img src="https://img.shields.io/badge/ESP--IDF-5.5.3-35D0BA.svg" alt="ESP-IDF 5.5.3"></a>
</p>

Two [Waveshare ESP32-S3-AUDIO-Boards](https://docs.waveshare.com/ESP32-S3-AUDIO-Board) become a pair that belongs together. Speak into one and the other lights up. The message waits there until someone taps the key. No screen, no app, no account.

> [!NOTE]
> **Pre-release: ready to try, not finished.** Have two boards? Open the [setup page](https://klauspet0r.github.io/talkietalkie-duo/) in Chrome or Edge and follow the [guide](docs/getting-started.md). Installing replaces what is on the boards. Not tested yet: boxes in two separate homes, and radio outdoors or between floors. Something went wrong? See [troubleshooting](docs/troubleshooting.md) or [tell us](https://github.com/klauspet0r/talkietalkie-duo/issues).

## Three ways to reach the other box

<img src="assets/modes.svg" alt="Easy: box to box by radio. Wi-Fi: over the home network. Long Distance: encrypted between two homes." width="100%">

The mode sets what is allowed. Within it, the box picks the best path for every message by itself.

| Mode | Radio | Home Wi-Fi | Internet | Good for |
|---|:-:|:-:|:-:|---|
| **Easy** | ✓ | | | Kids' rooms, garden, camping |
| **Wi-Fi** | ✓ | ✓ | | Larger homes, nothing leaves the house |
| **Long Distance** | ✓ | ✓ | ✓ | Grandparents, partners, friends far away |

If the other box is off or out of reach, the message stays on yours and is sent later.

## Setup

<img src="assets/setup.svg" alt="Plug in box A, plug in box B, unplug and talk" width="100%">

A web page flashes both boards, pairs them and stores the Wi-Fi details. Nothing to install.

**Giving one away?** Enter the other home's Wi-Fi as well. The box you send only needs to be switched on.

**Changed your mind?** Plug a box in again and choose another mode. The pair stays a pair.

## Keys and light

<img src="assets/controls.svg" alt="K2 in the middle: hold to talk, tap to listen. K1 louder, K3 quieter. Red means recording, green means a new message. Three lights show sending by radio (amber), Wi-Fi (teal) or long distance (purple). One white light means retrying delivery." width="100%">

## What you need

- Two Waveshare ESP32-S3-AUDIO-Boards with speaker
- A USB-C cable
- A computer with Chrome or Edge, for setup only

## Private by design

Each pair creates its own secret during setup. Messages are encrypted on one box and opened on the other.

Long Distance uses a free public message broker unless you [run your own](https://github.com/klauspet0r/talkietalkie-duo/issues/22). The broker cannot listen in or fake a message. It can see your IP address, when you send and how much, and it can fail or disappear without notice.

Anyone holding a box can read its Wi-Fi password and secret from the chip. If one gets lost, pair again and change that Wi-Fi password.

## Take part

| | |
|---|---|
| [Plan](docs/PLAN.md) | Goals, order of work, decisions, risks |
| [Architecture](docs/ARCHITECTURE.md) | Components and how a message travels |
| [Protocol](docs/PROTOCOL.md) | Bytes, keys, topics, USB commands |
| [Contributing](CONTRIBUTING.md) | Branches, pull requests, local build |

Pick an [open issue](https://github.com/klauspet0r/talkietalkie-duo/issues) whose dependencies are closed. AI agents start with [AGENTS.md](AGENTS.md).

## License

[GPLv3](LICENSE). An independent project, not affiliated with Waveshare. The boxes shown are illustrations.

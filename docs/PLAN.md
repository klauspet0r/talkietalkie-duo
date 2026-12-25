# Plan

## Goal

Someone buys two Waveshare ESP32-S3-AUDIO-Boards, opens a web page, plugs in one after the other, and has a pair of voice boxes. They can keep both or send one to the other side of the world, where it only needs to be switched on.

Version 1.0 is done when a stranger manages that with the guide alone, and is good enough to suggest for Waveshare's [Community Showcase](https://docs.waveshare.com/ESP32-S3-AUDIO-Board/Resources-And-Documents#community-projects).

## Order of work

| Milestone | Issues | Result |
|---|---|---|
| **1 Foundations** | [#1](https://github.com/klauspet0r/talkietalkie-duo/issues/1) structure · [#2](https://github.com/klauspet0r/talkietalkie-duo/issues/2) host tests · [#3](https://github.com/klauspet0r/talkietalkie-duo/issues/3) radio range · [#4](https://github.com/klauspet0r/talkietalkie-duo/issues/4) radio next to Wi-Fi · [#5](https://github.com/klauspet0r/talkietalkie-duo/issues/5) broker over days | The risky assumptions are measured |
| **2 Core** | [#6](https://github.com/klauspet0r/talkietalkie-duo/issues/6) board · [#7](https://github.com/klauspet0r/talkietalkie-duo/issues/7) voice · [#8](https://github.com/klauspet0r/talkietalkie-duo/issues/8) frame · [#9](https://github.com/klauspet0r/talkietalkie-duo/issues/9) settings · [#10](https://github.com/klauspet0r/talkietalkie-duo/issues/10) mailbox, then [#11](https://github.com/klauspet0r/talkietalkie-duo/issues/11) app | One box records, stores and plays |
| **3 Three paths** | [#14](https://github.com/klauspet0r/talkietalkie-duo/issues/14) Wi-Fi · [#16](https://github.com/klauspet0r/talkietalkie-duo/issues/16) router · [#12](https://github.com/klauspet0r/talkietalkie-duo/issues/12) radio · [#13](https://github.com/klauspet0r/talkietalkie-duo/issues/13) home Wi-Fi · [#15](https://github.com/klauspet0r/talkietalkie-duo/issues/15) broker, then [#17](https://github.com/klauspet0r/talkietalkie-duo/issues/17) together | Two boxes talk in all three modes |
| **4 Setup wizard** | [#18](https://github.com/klauspet0r/talkietalkie-duo/issues/18) design, then [#19](https://github.com/klauspet0r/talkietalkie-duo/issues/19) flashing · [#21](https://github.com/klauspet0r/talkietalkie-duo/issues/21) releases, then [#20](https://github.com/klauspet0r/talkietalkie-duo/issues/20) pairing | Setup without installing anything |
| **5 Proof and release** | [#22](https://github.com/klauspet0r/talkietalkie-duo/issues/22) own broker · [#23](https://github.com/klauspet0r/talkietalkie-duo/issues/23) failures · [#24](https://github.com/klauspet0r/talkietalkie-duo/issues/24) parcel · [#25](https://github.com/klauspet0r/talkietalkie-duo/issues/25) guide · [#26](https://github.com/klauspet0r/talkietalkie-duo/issues/26) video, then [#27](https://github.com/klauspet0r/talkietalkie-duo/issues/27) release | v1.0 and message to Waveshare |

## What can run at the same time

Each wave can start once the issues it depends on are closed. Within a wave, every issue has its own files.

| Wave | Issues |
|---:|---|
| 1 | [#2](https://github.com/klauspet0r/talkietalkie-duo/issues/2) · [#3](https://github.com/klauspet0r/talkietalkie-duo/issues/3) · [#5](https://github.com/klauspet0r/talkietalkie-duo/issues/5) · [#6](https://github.com/klauspet0r/talkietalkie-duo/issues/6) · [#9](https://github.com/klauspet0r/talkietalkie-duo/issues/9) · [#18](https://github.com/klauspet0r/talkietalkie-duo/issues/18) |
| 2 | [#4](https://github.com/klauspet0r/talkietalkie-duo/issues/4) · [#7](https://github.com/klauspet0r/talkietalkie-duo/issues/7) · [#8](https://github.com/klauspet0r/talkietalkie-duo/issues/8) · [#10](https://github.com/klauspet0r/talkietalkie-duo/issues/10) · [#14](https://github.com/klauspet0r/talkietalkie-duo/issues/14) · [#19](https://github.com/klauspet0r/talkietalkie-duo/issues/19) · [#21](https://github.com/klauspet0r/talkietalkie-duo/issues/21) |
| 3 | [#11](https://github.com/klauspet0r/talkietalkie-duo/issues/11) · [#12](https://github.com/klauspet0r/talkietalkie-duo/issues/12) · [#13](https://github.com/klauspet0r/talkietalkie-duo/issues/13) · [#15](https://github.com/klauspet0r/talkietalkie-duo/issues/15) · [#16](https://github.com/klauspet0r/talkietalkie-duo/issues/16) · [#20](https://github.com/klauspet0r/talkietalkie-duo/issues/20) |
| 4 | [#17](https://github.com/klauspet0r/talkietalkie-duo/issues/17) · [#22](https://github.com/klauspet0r/talkietalkie-duo/issues/22) · [#25](https://github.com/klauspet0r/talkietalkie-duo/issues/25) |
| 5 | [#23](https://github.com/klauspet0r/talkietalkie-duo/issues/23) · [#24](https://github.com/klauspet0r/talkietalkie-duo/issues/24) · [#26](https://github.com/klauspet0r/talkietalkie-duo/issues/26) |
| 6 | [#27](https://github.com/klauspet0r/talkietalkie-duo/issues/27) |

## Decisions

| Decision | Why |
|---|---|
| Three modes in 1.0, path chosen automatically | People choose what is allowed, not how it works |
| Setup as a web page, not a Windows program | Nothing to install, no warning about unknown software, also works on Mac and Linux |
| Pairing in the wizard, not by key | One step less, and both boxes are ready before one is sent away |
| Messages, not a live call | The other side listens when it suits them, and a missing connection costs nothing |
| Free public broker by default, own broker possible | Long Distance works at once; nobody is locked in |
| Confirmation from box to box | No path has to be reliable on its own |
| Settings changed over USB, no app and no server | Nothing to run, nothing to maintain |
| K2 in the middle talks, K1 and K3 set volume | Matches the print on the board: `K2/SET`, `K1/+`, `K3/-` |
| No flash encryption | It would permanently change the user's chip |

**Not in 1.0:** more than two boxes, live calls, phone app, updates over the air, own enclosure, Windows program.

## Risks

| Risk | Answer |
|---|---|
| Radio does not cover a home | [#3](https://github.com/klauspet0r/talkietalkie-duo/issues/3) measures it first. Wi-Fi mode covers the home either way |
| Radio and Wi-Fi share one channel | [#4](https://github.com/klauspet0r/talkietalkie-duo/issues/4) tests it before anything is built on it |
| The free broker forgets messages or shuts down | [#5](https://github.com/klauspet0r/talkietalkie-duo/issues/5) measures days. The outbox keeps every message. Own broker in [#22](https://github.com/klauspet0r/talkietalkie-duo/issues/22) |
| The other home's Wi-Fi details are wrong | Phone hotspot as fallback, tested in [#24](https://github.com/klauspet0r/talkietalkie-duo/issues/24) |

Measured on 2026-12-25 over TLS, with the receiver offline for seconds: `broker.hivemq.com` and `broker.emqx.io` both delivered 960 KB afterwards. A 30 second message is about 480 KB. Longer times are still open. HiveMQ states that its public broker is [not intended for private or production data](https://www.hivemq.com/mqtt/public-mqtt-broker/), so the guide recommends an own broker for permanent use.

# Architecture

One firmware for both boxes. What differs (letter, mode, Wi-Fi, secret) is stored as settings.

## The way of a message

```mermaid
flowchart LR
  K["Hold K2"] --> V["voice<br>compress"] --> F["frame<br>encrypt"] --> O["mailbox<br>outbox in flash"] --> R{"router"}
  R -->|1| L["link_lan<br>home Wi-Fi"]
  R -->|2| E["link_radio<br>ESP-NOW"]
  R -->|3| B["link_broker<br>MQTT"]
  L & E & B --> G["frame<br>check and open"] --> I["mailbox<br>inbox in flash"] --> P["Tap K2"]
  G -. "confirmation" .-> O
```

The outbox entry is deleted only after the other box confirmed it. That one rule keeps messages safe through power cuts, dead brokers and changed paths.

## Components

All in `firmware/components/`, except the app. The committed headers are the contract; other components see nothing else.

| Component | Job | Runs on a PC | Issue |
|---|---|:-:|---|
| `board` | Microphone, speaker, keys, light ring | | [#6](https://github.com/klauspet0r/talkietalkie-duo/issues/6) |
| `voice` | ADPCM codec and sound clean-up | ✓ | [#7](https://github.com/klauspet0r/talkietalkie-duo/issues/7) |
| `frame` | Keys, encryption, authentication | ✓ | [#8](https://github.com/klauspet0r/talkietalkie-duo/issues/8) |
| `settings` | NVS storage and USB commands | | [#9](https://github.com/klauspet0r/talkietalkie-duo/issues/9) |
| `mailbox` | Outbox and inbox in flash | ✓ | [#10](https://github.com/klauspet0r/talkietalkie-duo/issues/10) |
| `link` | Common interface of all paths (header only) | ✓ | [#1](https://github.com/klauspet0r/talkietalkie-duo/issues/1) |
| `link_radio` | ESP-NOW | | [#12](https://github.com/klauspet0r/talkietalkie-duo/issues/12) |
| `link_lan` | mDNS and TCP | | [#13](https://github.com/klauspet0r/talkietalkie-duo/issues/13) |
| `wifi` | Saved networks and phone hotspot | | [#14](https://github.com/klauspet0r/talkietalkie-duo/issues/14) |
| `link_broker` | MQTT over TLS | | [#15](https://github.com/klauspet0r/talkietalkie-duo/issues/15) |
| `router` | Chooses the path, retries, confirms | ✓ | [#16](https://github.com/klauspet0r/talkietalkie-duo/issues/16) |
| `main/` | Keys, light and sound working together | | [#11](https://github.com/klauspet0r/talkietalkie-duo/issues/11), [#17](https://github.com/klauspet0r/talkietalkie-duo/issues/17) |

Components that run on a PC use plain C types, no `esp_*` headers, so CI can test them.

## Choosing the path

The mode is a limit, the router decides within it.

| Path | Easy | Wi-Fi | Long Distance | Counts as reachable when |
|---|:-:|:-:|:-:|---|
| 1. Home Wi-Fi | | ✓ | ✓ | the other box answers a hello within 1 s |
| 2. Radio | ✓ | ✓ | ✓ | the other box answers a hello within 1 s, plus channel search |
| 3. Broker | | | ✓ | we are connected to the broker |

- One message is on its way at a time, oldest first.
- No confirmation in time (home Wi-Fi 10 s, radio 60 s): try the next path.
- Through the broker the other box may be off for days. The message stays in the outbox and is sent again after 10 minutes, then with doubling pauses up to 6 hours.
- If no path could take the message, the next attempt follows after 10 seconds, then with doubling pauses up to 10 minutes.
- A box says hello on every path that has just come up, and when its full inbox has room again. That shortens the other box's pause to 30 seconds at most.
- Duplicates are expected and harmless: the receiver knows the message id, confirms again and drops it.

Times are starting values. The spikes [#3](https://github.com/klauspet0r/talkietalkie-duo/issues/3), [#4](https://github.com/klauspet0r/talkietalkie-duo/issues/4) and [#5](https://github.com/klauspet0r/talkietalkie-duo/issues/5) confirm or correct them.

## Keys and light

| Key | Action |
|---|---|
| K2, hold | Record; release sends. Ends by itself after 30 s |
| K2, tap (under 300 ms) | Play the oldest unheard message, otherwise the last one again |
| K1 / K3 | Louder / quieter |
| K1 + K3, 5 s | Phone hotspot for a new Wi-Fi |

| Light | Meaning |
|---|---|
| Red, full ring | Recording |
| Amber / teal / violet, running | Sending by radio / home Wi-Fi / broker |
| Green, slow pulse | New message waiting |
| White, single light, slow pulse | Not delivered yet, still trying |
| Blue, slow pulse | Hotspot is open |
| Red, two flashes | Did not work: outbox full or not set up |

## Flash layout

16 MB: settings (24 KB), firmware (4 MB), mailbox (about 11.9 MB). Ten full messages need about 4.8 MB. Updates come over USB through the wizard, so there is no second firmware slot.

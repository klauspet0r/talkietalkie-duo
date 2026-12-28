# Measurements

Two Waveshare ESP32-S3-AUDIO-Boards with the real firmware ([#17](https://github.com/klauspet0r/talkietalkie-duo/issues/17)), not a separate test program. A test build added log lines, pressed the keys over USB and replaced the microphone with a tone where noted. Lengths are recording lengths, sizes are sealed frames.

## Radio ([#3](https://github.com/klauspet0r/talkietalkie-duo/issues/3))

Measured on 2026-12-26.

| Where | Message | Time | Packets | Not acknowledged | Result |
|---|---|---:|---:|---:|---|
| Same desk | 2 s, 32 KB | 0.31 s | 24 | 0 | complete |
| Same desk | 4 s, 64 KB | 0.63 s | 47 | 0 | complete, 10 of 10 |
| Same desk | 30 s, 480 KB | 4.5 s | 343 | 0 | complete |
| Same desk | 100 messages of 0.5 s, both directions | | | | 100 of 100 |
| Through two walls | 30 s | | | | **open** |
| One floor apart | 30 s | | | | **open** |
| Outdoors, line of sight | 30 s | | | | **open** |

"Complete" means the authenticated decryption (AES-GCM) on the other box succeeded, which a single wrong bit would prevent.

A 30 second message needs 4.5 s, so there is a reserve of more than six times before sending takes longer than speaking.

### Recommendation

| Setting | Value | Why |
|---|---|---|
| PHY rate | 1 Mbit/s, the ESP-NOW default | Longest reach of the common rates, and fast enough. A higher rate would only shorten a wait nobody notices |
| Fragment | 1,400 bytes | ESP-NOW v2 carries up to 1,470. 480 KB become 343 packets |
| Window | the whole frame | The receiver reports once what is missing, and only that is sent again |

These values hold for a clear path. The three open places decide whether they stay, and whether the README may promise "kids' rooms, garden, camping".

### How to measure the open places

1. Set up both boxes in **Easy** mode with the setup page.
2. Put box B at the place, record 30 seconds on box A and let go.
3. Box A shows running amber lights while it sends. Take the time until they go out.
4. Listen on box B to the end. White light on box A means it did not get through.
5. Three times per place. Note walls (brick, concrete, wood), floors and metres.

## Radio next to Wi-Fi ([#4](https://github.com/klauspet0r/talkietalkie-duo/issues/4))

Measured on 2026-12-26 on one desk. Box A was joined to a Wi-Fi (a laptop hotspot on channel 1), box B was not. The microphone was replaced with a tone.

A box starts on channel 1, so B would have found A without searching. To measure the search, B was put on each of the other channels before every message. For B that is the same as a router that has moved. A real router was tested afterwards, see below.

| Case | Tries | Time until the message had arrived |
|---|---:|---|
| B sends, already on the right channel | 4 | 0.4 to 1.2 s |
| B sends, on a wrong channel (2 to 13) | 12 | typical 1.6 s, worst 2.0 s |
| A sends, B on a wrong channel | 3 | 1.6 s, 13.5 s, 13.7 s |
| A sends, B has just been switched on | 4 | 1.5 s |
| B keeps trying a Wi-Fi with a wrong password meanwhile | 4 | 1.1 to 1.5 s |

One of the 12 tries is not in the range: channel 2 took 0.4 s, probably because neighbouring channels overlap.

A cannot search, because it is tied to its router. If B is on a wrong channel, A has to wait until B looks for it, which B does every 30 to 35 seconds when it hears nothing. That is the worst case, and it only happens after the router has moved.

| Both boxes | 2 s message, 32 KB | Not acknowledged |
|---|---:|---:|
| Without Wi-Fi ([#3](https://github.com/klauspet0r/talkietalkie-duo/issues/3)) | 0.31 s | 0 |
| Joined to the same Wi-Fi | 0.31 to 0.32 s | 0 |

### A real router changes its channel

Box A was joined to a home router, box B was not. Both sent 2 s messages in turns while the router was moved twice in its settings. 30 of 30 messages arrived.

| Router moved | A without Wi-Fi | Message during the change | B found A again after A was back |
|---|---:|---:|---:|
| 11 to 1 | 88 s | one took 34 s, the others 1.0 to 2.3 s | 2.5 s |
| 1 to 6 | 88 s | 0.9 to 3.3 s | 4 s |

The router needs most of that time itself. Meanwhile A is not tied to a channel, and both boxes go on talking by radio.

B stops at the first channel where A answers. Twice that was a neighbour (12 instead of 11, 5 instead of 6). On one desk that works, at the edge of the range it may not.

### Power save

B sent five messages of 4 s (64 KB) to A in each setting of A.

| Wi-Fi power save of A | Time | Not acknowledged |
|---|---:|---:|
| Off | 626 to 631 ms | 0 |
| On (`WIFI_PS_MIN_MODEM`) | 628 to 633 ms | 0 |

No difference on one desk with one hotspot. **Recommendation: leave it off**, as the firmware does. The boxes run from a USB supply, and a radio that sleeps can miss packets with another router or at the edge of its range.

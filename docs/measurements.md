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
| Other rooms, through several walls | several, short to long | not timed, "acceptably short" | | | all complete, by ear |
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

These values hold on one desk and through several walls of a home. The wall test was done by hand with the normal firmware, so it has no times or packet counts. The two open places decide whether the README may also promise "garden, camping".

### How to measure the open places

1. Set up both boxes in **Easy** mode with the setup page.
2. Put box B at the place, record 30 seconds on box A and let go.
3. Box A shows running amber lights while it sends. Take the time until they go out.
4. Listen on box B to the end. White light on box A means it did not get through.
5. Three times per place. Note walls (brick, concrete, wood), floors and metres.

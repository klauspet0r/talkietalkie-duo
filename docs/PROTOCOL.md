# Protocol, version 1

Numbers are little-endian. Every length is checked before memory is allocated or copied.

## Pairing

The wizard creates one random 32 byte **secret** and stores it in both boxes. One box gets the letter `a`, the other `b`.

HKDF-SHA256 with the secret as input key and the salt `talkietalkie-duo/1` derives:

| Info | Bytes | Use |
|---|---:|---|
| `a2b` | 32 | Key for frames from A to B |
| `b2a` | 32 | Key for frames from B to A |
| `topic` | 16 | MQTT topic, as hex |
| `radio` | 8 | Marks this pair's radio fragments |
| `lan` | 8 | mDNS name, as hex |
| `pair` | 4 | Shown over USB so the wizard can check that both boxes match |

## Frame

Every path carries the same sealed frame.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 4 | `TTD1` |
| 4 | 1 | Type: 1 voice, 2 confirmation, 3 hello |
| 5 | 1 | Sender: `a` or `b` (ASCII) |
| 6 | 2 | Zero |
| 8 | 8 | Message id |
| 16 | 12 | Nonce, random for every newly sealed frame |
| 28 | n | Body, AES-256-GCM |
| 28+n | 16 | Tag |

The first 28 bytes are authenticated along with the body. A complete frame is at most 512 KiB; anything larger is dropped unread. Sending again uses the identical stored bytes, so a nonce never covers two different contents.

**Voice.** The id is a counter per box, saved before use and starting at 1. The receiver accepts only ids above the last one it stored. For an id it already has, it confirms again and drops the content. It confirms after the message is safely in flash. If the inbox is full it does not confirm, so the sender keeps the message.

**Confirmation.** The id is the confirmed voice message. The body is empty.

**Hello.** The id is zero. The body is one byte: 0 asks, 1 answers. An old recorded hello can at worst cause a needless attempt to send.

### Voice body

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 1 | Codec: 1 = IMA ADPCM, 32 kHz, mono, low nibble first |
| 1 | 1 | ADPCM step index at the start |
| 2 | 2 | ADPCM predictor at the start, signed |
| 4 | 4 | Number of samples, at most 960,000 (30 s) |
| 8 | n | Samples, two per byte |

### Test vectors

The secret is the 32 bytes `00 01 02 … 1f`. The voice frame has id 1, the nonce `00 … 0b` and the body `01000000040000007788`. The confirmation has id 1 and the nonce `0c … 17`.

| | Hex |
|---|---|
| a2b | `81a0414719070d642bd9522a570f0c7166a878719718bd1c052edef99e8416cb` |
| b2a | `da8f6a9cc49103b29e710f393ce05ab79d62ff862765f2d6af8bac76ef0d9e44` |
| topic | `3902ebcabf38d6cbfe21c074b86b7b19` |
| radio | `0d36f3ef6fe2f44c` |
| lan | `1470513f25a10dee` |
| pair | `26344af9` |
| voice from a | `54544431016100000100000000000000000102030405060708090a0b72cbdba940e3205e8f1c1bedd21330170667a16f2f7ac69dc216` |
| confirmation from b | `545444310262000001000000000000000c0d0e0f10111213141516171f8b9247b6bf5943d03e57001719b34b` |

`firmware/components/frame/host_test/vectors.py` creates them without using the firmware's code.

## Paths

### Home Wi-Fi

mDNS service `_ttduo._tcp`, instance `<lan>-a` or `<lan>-b`, port 47110. One TCP connection per frame: 4 byte length, then the frame.

### Radio

ESP-NOW fragments, each starting with:

| Bytes | Field |
|---:|---|
| 8 | `radio` value of the pair |
| 4 | Transfer number, random per attempt |
| 1 | Kind: 0 data, 1 status |
| 1 | Zero |
| 2 | Data: fragment index. Status: first index covered |
| 2 | Number of fragments |

Data follows with a fixed fragment size. A status carries up to 128 bytes, one bit per fragment, 1 = received. The sender repeats what is missing. Fragments are not trusted: only the complete frame is authenticated. Spike [#3](https://github.com/klauspet0r/talkietalkie-duo/issues/3) sets the fragment size.

### Broker

MQTT 3.1.1 over TLS, QoS 1, not retained, persistent session.

| | |
|---|---|
| Inbox of box A | `ttd1/<topic>/a` |
| Inbox of box B | `ttd1/<topic>/b` |
| Client id | `ttd-` + first 16 hex digits of `<topic>` + `-a` or `-b` |
| Default broker | `mqtts://broker.hivemq.com:8883`, subject to spike [#5](https://github.com/klauspet0r/talkietalkie-duo/issues/5) |

One frame is one MQTT message.

## USB commands

One JSON object per line over the board's own USB serial port, prefixed with `TTD ` in both directions so that log lines cannot be mistaken for answers. Lines are at most 2048 bytes.

```text
TTD {"cmd":"info"}
TTD {"ok":true,"version":"1.0.0","device":"<id>","box":"a","mode":"long","pair":"9f3c21aa","wifi":["Home"],"broker":""}

TTD {"cmd":"set","secret":"<base64>","box":"a","mode":"long","wifi":[{"ssid":"Home","password":"..."}]}
TTD {"ok":true}

TTD {"cmd":"test_wifi","ssid":"Home"}
TTD {"ok":false,"error":"wrong_password"}
```

- `mode` is `easy`, `wifi` or `long`. An empty `broker` means the default.
- `set` changes only the fields it contains. `wifi` replaces the whole list, at most 4 entries. An entry without `password` keeps the stored one.
- `broker` is an `mqtts://` or `mqtt://` address, `broker_user` and `broker_password` are its optional login. A new `broker` without them clears the stored login.
- `secret` needs `box`. A new secret clears the mailbox and starts the message counter again.
- Everything is checked first. On an error nothing changes.
- Secret and passwords are never sent back.
- The box restarts right after a successful `set`. Ask for `info` until it answers again.

| Error | Meaning |
|---|---|
| `bad_request` | Not valid JSON, unknown command, or a field with a wrong type, length or value |
| `not_paired` | The box has no secret yet and the command did not bring one |
| `storage` | Could not be saved, the old settings are still there |
| `unknown_wifi` | `test_wifi` for a network that is not stored |
| `not_found` | The network is not in range or does not use 2.4 GHz |
| `wrong_password` | The network refused the password |
| `no_address` | Joined, but the router gave no address |
| `not_ready` | Cannot test right now, for example in Easy mode |

For a one-fragment transfer only, bit 0 of the first status byte confirms receipt. Bits 4–7 give the responder's current primary channel (1–13). Ignore 0 (unknown or older firmware), 14 and 15. Older readers ignore these padding bits. A sender may use this hint only after a matching acknowledgement and only while disconnected from Wi-Fi. Multi-fragment bitmaps are unchanged.

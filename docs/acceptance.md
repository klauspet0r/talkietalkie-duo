# Acceptance tests

## Failures on purpose ([#23](https://github.com/klauspet0r/talkietalkie-duo/issues/23))

Two real boards on one desk, 2026-12-26, firmware of [#17](https://github.com/klauspet0r/talkietalkie-duo/issues/17). A test build logged message ids, pressed the keys over USB, could switch single paths off, and used a tone as microphone. The network was a laptop hotspot.

**Rule:** a message that the sending box has stored must reach the other box exactly once.

| What was done | Result |
|---|---|
| 60 resets at random moments of either box, while recording, storing, sending and receiving | 40 messages stored, 40 arrived, none twice. In the other cases the reset came before the message was stored: a recording that is cut off is lost |
| Reset with an unheard message in the inbox | Still there, green light comes back |
| Other box off | White light after 3 s, delivered 10 s after switching it on |
| Never on at the same time (own broker) | Arrived 8 s after switching the receiver on, with the sender off |
| Broker stopped and started | White light, delivered 5 s after it was back |
| Router off, only the internet path allowed | White light, delivered 27 s after it was back |
| Router off, radio allowed | Delivered by radio in under 2 s |
| Inbox full (five unheard) | Sender keeps the sixth, delivered 65 s after one was heard |
| Box of another pair next to it | Hears nothing |
| 100 messages in Easy mode | 100 arrived, free memory unchanged |
| 25 minutes, 194 messages, paths switched on and off at random | 194 arrived, none twice, slowest 2.4 s, no restart, free memory stable |
| 12 hours without a break in Long Distance mode (2026-12-26 to 27, home router, firmware with [#65](https://github.com/klauspet0r/talkietalkie-duo/issues/65)), 397 messages of 1 to 30 s: 337 by Wi-Fi, 40 by radio, 20 by the public broker | 397 arrived, none twice, slowest 7.0 s. No restart, no crash, no Wi-Fi loss, free memory the same in every hour |

Resets went through the chip's reset line. That stops the chip at once like a power cut, but the supply stays on. The mailbox was also tested on a PC with the power failing before every single disk access.

Old recorded frames and frames with a wrong key are covered by the host tests of `frame`, `mailbox` and `router`, not by a radio attack on real boards.

### Open

- [ ] Pull the USB plug while recording, sending, receiving and storing
- [ ] A real home router: restart it, and unplug only the internet
- [ ] Other box off for a day, in Long Distance
- [ ] Replay a recorded frame to a real box

## Parcel test ([#24](https://github.com/klauspet0r/talkietalkie-duo/issues/24))

Open, needs a second home.

1. Set up both boxes at home in **Long Distance**. Enter your Wi-Fi for box A and the other home's for box B.
2. Unplug box B. Record a message on box A. The light turns white.
3. Take box B to the other home and only plug it in. Note the time until the light is green.
4. Listen, answer, and check that the answer arrives at home.
5. Repeat with a wrong password for the other home. Connect box B with a phone as described in [troubleshooting](troubleshooting.md).

| Step | Result | Date |
|---|---|---|
| Arrives without doing anything | | |
| Answer arrives | | |
| Wrong password, fixed by phone | | |

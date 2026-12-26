# Troubleshooting

Find what the light ring shows.

| Light | Meaning | What to do |
|---|---|---|
| **None** | Ready, nothing to do. This is normal | Nothing. If K2 does nothing either, see [below](#the-box-does-nothing-at-all) |
| **Red, full ring** | Recording | Speak. It stops by itself after 30 seconds |
| **Red, two flashes** | That did not work | See [below](#red-two-flashes) |
| **Amber, running** | Sending by radio | Wait |
| **Teal, running** | Sending via Wi-Fi | Wait. Often only a short flash |
| **Purple, running** | Sending over the internet | Wait |
| **Green, slow pulse** | New message | Tap K2 |
| **White, a single slow light** | Not delivered yet | See [below](#white-light-for-a-long-time) |
| **Blue, slow pulse** | Hotspot for a phone is open | It closes by itself after five minutes |

## White light for a long time

Your message is safe and is sent again by itself. The pauses between tries grow, up to 10 minutes nearby and up to 6 hours over the internet. When the other box comes back, it reports by itself.

- Is the other box plugged in?
- Has the other box five messages nobody has listened to? Then it is full. Listen to one there.
- **Easy:** Bring both boxes into one room. If it works there, the distance is too large. Choose Wi-Fi mode instead.
- **Wi-Fi:** Are both boxes in the same Wi-Fi? Guest networks often keep devices apart. Then the boxes can only use radio, which does not reach as far. Use your normal Wi-Fi.
- **Wi-Fi and Long Distance:** Did the Wi-Fi name or password change? Connect the box to the computer and choose **Change a box you already set up**, or use a phone as described below.

## Amber although both boxes are in the Wi-Fi

The boxes did not find each other there, so they used radio. The message still arrives. If this happens every time, check for a guest network as described above.

## The box is in another home and does not connect

This works with any phone, without an app. In Easy mode there is no hotspot.

1. Hold **K1 and K3** together for five seconds until the ring turns blue.
2. On the phone, join the Wi-Fi **Talkie-** followed by four characters. It has no password. If the phone says there is no internet, stay connected.
3. A page opens by itself. If not, open `http://192.168.4.1` in the browser.
4. Choose the Wi-Fi, enter its password, press **Connect**.
5. The blue light goes out: done. If it stays blue for more than 30 seconds, join the hotspot again and check the password.

The hotspot is not encrypted. Someone very close by could read the Wi-Fi password in the moment you send it. That is why it only opens by key and closes by itself.

## Red, two flashes

- **After speaking:** Five messages are already waiting to be sent, or the box was never set up.
- **After holding K1 and K3:** The box is in Easy mode, which uses no Wi-Fi.
- **When listening:** The message is damaged and was skipped.

## The box does nothing at all

- Try another cable and another power supply.
- Press **RESET** on the box.
- Set it up again. Its pairing is kept if you choose **Change a box you already set up**.

## The setup page has a problem

| What you see | What to do |
|---|---|
| "This browser cannot set up your boxes" | Use Chrome or Edge on a computer, not a phone |
| No box in the browser's list | Try another cable, many only charge. Try another USB port |
| "The box is in use by another program or page" | Close other tabs with this page and programs such as a serial monitor |
| "The box does not respond" | Hold **BOOT**, press **RESET**, let go of **BOOT**, try again |
| "refused the password" | Go back and check it. Upper and lower case matter |
| "Not in range here" | Fine for the Wi-Fi of another home. For your own, check the name and whether the router offers 2.4 GHz |

## The sound is bad

- Try another distance to the microphone.
- K3 makes it quieter if the speaker rattles. The volume belongs to the box that plays.

## A box is lost or stolen

Whoever has the box can read two things from it: the Wi-Fi names and passwords, and the secret of the pair. With the secret they can read this pair's messages and pretend to be the lost box.

1. Change the password of **every** Wi-Fi you entered. Both boxes know all of them.
2. If you run your own broker, change its password too.
3. Set up the remaining box again with a new partner. That creates a new secret, and the lost box is shut out. Messages still waiting on the remaining box are deleted.

**Selling a box?** Setting it up as a new pair in **Easy** mode takes the networks out of its settings, but traces can stay in the chip's memory. To be sure, change the Wi-Fi password.

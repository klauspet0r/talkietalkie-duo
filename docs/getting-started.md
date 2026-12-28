# From two boards to the first message

About ten minutes. You need:

- two Waveshare ESP32-S3-AUDIO-Boards with their speakers connected
- a USB-C cable that also carries data (some only charge)
- a Windows, Mac or Linux computer with Chrome or Edge

## 1. Choose where the boxes will be

Open the [setup page](https://klauspet0r.github.io/talkietalkie-duo/).

<img src="images/setup-mode.png" alt="Setup page: Easy, Wi-Fi or Long Distance" width="640">

- **Easy:** both close together. No Wi-Fi needed.
- **Wi-Fi:** one larger home.
- **Long Distance:** two homes, any distance apart.

Press **Continue**. The other button, **Change a box you already set up**, is only for [later](#change-something-later).

## 2. Enter the Wi-Fi

Easy skips this step.

<img src="images/setup-wifi.png" alt="Setup page: Wi-Fi of both homes" width="640">

**Giving one box away?** Ask for the name and password of the Wi-Fi there and enter it for box B. Upper and lower case matter. The boxes need 2.4 GHz Wi-Fi, which most homes have.

## 3. Set up both boxes, one after the other

<img src="images/setup-box.png" alt="Setup page: plug in box A" width="640">

1. Connect one box and press **Set up box A**. The browser shows a list: choose **USB JTAG/serial debug unit** and connect.
2. Wait until the page asks for box B. Do not unplug the box before that.
3. Unplug it, connect the other one and press **Set up box B**. In the browser's list both boxes have the same name, so keep only one connected.

The page also tests every Wi-Fi it can reach. The Wi-Fi of another home cannot be tested from yours, and the page tells you so.

## 4. Talk

Plug both boxes into any USB power supply. The ring stays dark while there is nothing to do.

<img src="../assets/controls.svg" alt="K2 in the middle: hold to talk, tap to listen. K1 louder, K3 quieter. Red means recording, green means a new message." width="640">

1. **Hold K2**, wait for the red ring, speak, let go. Up to 30 seconds. A running light shows that it is being sent. Over Wi-Fi that is often only a short flash.
2. The other box glows green. **Tap K2** there to listen.
3. Tap again to hear the last message once more.

If the other box is off, nothing is lost. A white light shows that your box keeps trying. Up to five messages can wait there.

## Change something later

New Wi-Fi, or another mode? Open the setup page, connect a box and press **Change a box you already set up**. This changes **one** box. If the other one needs the same change, press **Start over** at the end and do it again with that box. They stay a pair and keep their messages.

**Set up box A** and **Set up box B** always make a new pair and delete the messages on both boxes.

## Giving a box away

Test both boxes at home first, then send box B. The other person only plugs it in. Put a note in the parcel:

> Plug me in and wait a minute. Green light: tap the middle key to listen. Hold it to answer.

If the Wi-Fi there turns out to be different, they can [connect the box with a phone](troubleshooting.md#the-box-is-in-another-home-and-does-not-connect).

## Long Distance for good

Long Distance uses a free public broker. It cannot listen in, but it can disappear, and it may forget a message while the other box is off. Your box keeps the message and sends it again, so leave both boxes plugged in. For permanent use, [run your own](../broker/README.md).

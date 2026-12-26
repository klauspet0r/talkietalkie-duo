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

You can change this later.

## 2. Enter the Wi-Fi

Easy skips this step.

<img src="images/setup-wifi.png" alt="Setup page: Wi-Fi of both homes" width="640">

**Giving one box away?** Ask for the name and password of the Wi-Fi there and enter it for box B. Upper and lower case matter. The boxes need 2.4 GHz Wi-Fi, which most homes have.

## 3. Set up both boxes, one after the other

<img src="images/setup-box.png" alt="Setup page: plug in box A" width="640">

1. Connect one box and press **Set up box A**. The browser shows a list: choose **USB JTAG/serial debug unit** and connect.
2. Wait until the page asks for box B. Do not unplug the box before that.
3. Unplug it, connect the other one and press **Set up box B**.

The page also tests every Wi-Fi it can reach. The Wi-Fi of another home cannot be tested from yours, and the page tells you so.

## 4. Talk

Plug both boxes into any USB power supply.

<img src="../assets/controls.svg" alt="K2 in the middle: hold to talk, tap to listen. K1 louder, K3 quieter. Red means recording, green means a new message." width="640">

1. **Hold K2**, wait for the red ring, speak, let go. Up to 30 seconds.
2. The other box glows green. **Tap K2** there to listen.
3. Tap again to hear the last message once more.

If the other box is off, nothing is lost. A white light shows that your box keeps trying. Up to five messages can wait there.

## Giving a box away

Test both boxes at home first, then send box B. The other person only plugs it in. Put a note in the parcel:

> Plug me in and wait a minute. Green light: tap the middle key to listen. Hold it to answer.

If the Wi-Fi there turns out to be different, they can [connect the box with a phone](troubleshooting.md#the-box-is-in-another-home-and-does-not-connect).

## Long Distance for good

Long Distance uses a free public broker. It cannot listen in, but it may forget messages and can disappear. For permanent use, [run your own](../broker/README.md).

/* Installs the firmware over USB. */

import { ESPLoader, Transport } from './vendor/esptool-js/bundle.js';

/* The chip's own USB port, the only one on the board. */
export const BOARD_USB = { usbVendorId: 0x303a, usbProductId: 0x1001 };

/* What can go wrong, in words for the person in front of the screen. */
export class SetupError extends Error {}

/* From firmware/partitions.csv. Settings and pairing are stored between these two addresses. */
const PARTITION_TABLE = 0x8000;
const SETTINGS = 0x9000;
const AFTER_SETTINGS = 0xf000;
const APP = 0x10000;

export async function loadImage() {
  const response = await fetch('firmware/talkietalkie-duo.bin').catch(() => null);
  if (!response?.ok) throw new SetupError('The firmware could not be loaded. Check your internet connection and load this page again.');
  const image = new Uint8Array(await response.arrayBuffer());
  if (image[0] !== 0xe9 || image[APP] !== 0xe9) throw new SetupError('The firmware on this page is damaged. Load the page again.');
  return image;
}

export function imageVersion(image) {
  return new TextDecoder().decode(image.subarray(APP + 0x30, APP + 0x50)).split('\0')[0];
}

const same = (a, b) => a.length === b.length && a.every((byte, i) => byte === b[i]);

/* `port` is closed before and after. `onProgress` gets a number from 0 to 1. */
export async function flash(port, image, onProgress) {
  const transport = new Transport(port, false);
  const quiet = { clean() {}, write() {}, writeLine() {} };
  try {
    const loader = new ESPLoader({ transport, baudrate: 921600, terminal: quiet });
    try {
      await loader.main();
    } catch {
      throw new SetupError('The box does not respond. Hold BOOT, press RESET, let go of BOOT, then try again.');
    }
    if (loader.chip.CHIP_NAME !== 'ESP32-S3' || await loader.detectFlashSize() !== '16MB') {
      throw new SetupError('This is not a Waveshare ESP32-S3-AUDIO-Board. Nothing was changed on it.');
    }

    /* The same layout means our firmware was here before, so its settings stay. Anything else is
     * replaced completely. */
    const table = image.slice(PARTITION_TABLE, PARTITION_TABLE + 0xc00);
    const known = same(await loader.readFlash(PARTITION_TABLE, table.length), table);
    const parts = known
      ? [{ address: 0, data: image.slice(0, SETTINGS) }, { address: AFTER_SETTINGS, data: image.slice(AFTER_SETTINGS) }]
      : [{ address: 0, data: image }];

    /* Progress is counted in compressed bytes per part. The first of two is tiny. */
    await loader.writeFlash({
      fileArray: parts,
      flashMode: 'keep',
      flashFreq: 'keep',
      flashSize: 'keep',
      eraseAll: false,
      compress: true,
      reportProgress: (part, written, total) => {
        if (part === parts.length - 1) onProgress(written / total);
      },
    });
    /* Restart the box. The library's own hard reset only lets go of the line and never pulls it.
     * Both lines must be low first, otherwise the chip starts in its flasher again. */
    for (const pull of [false, true, false]) {
      await transport.setRTS(pull);
      await new Promise((resolve) => setTimeout(resolve, 100));
    }
  } catch (error) {
    if (error instanceof SetupError) throw error;
    throw new SetupError('Installing was interrupted. Check the cable and try again. The box is not broken.', { cause: error });
  } finally {
    await transport.disconnect().catch(() => {});
  }
}

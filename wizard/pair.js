/* Talks to a box over USB (docs/PROTOCOL.md): pairing, settings and the Wi-Fi test. */

import { SetupError } from './flash.js';

const PREFIX = 'TTD ';
const START_MS = 30000; /* the first start prepares the memory for messages */

const ERRORS = {
  bad_request: 'The box did not accept these settings. Check them and try again.',
  not_paired: 'This box is not set up yet. Go back and set up both boxes.',
  storage: 'The box could not save the settings. Try again.',
};
const WIFI_ERRORS = {
  wrong_password: (ssid) => `“${ssid}” refused the password. Go back and check it.`,
  no_address: (ssid) => `The router of “${ssid}” did not answer properly. Restart it and try again.`,
};

const wait = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

class Box {
  #port;
  #reader;
  #reading;
  #answer = () => {};

  constructor(port) {
    this.#port = port;
  }

  async open() {
    await this.#port.open({ baudRate: 115200, bufferSize: 8192 });
    this.#reader = this.#port.readable.getReader();
    this.#reading = this.#read();
  }

  async #read() {
    const decoder = new TextDecoder();
    let text = '';
    try {
      for (;;) {
        const { value, done } = await this.#reader.read();
        if (done) break;
        const lines = (text + decoder.decode(value, { stream: true })).split(/\r?\n/);
        text = lines.pop().slice(-4096);
        for (const line of lines) {
          if (!line.startsWith(PREFIX)) continue; /* log output */
          try {
            this.#answer(JSON.parse(line.slice(PREFIX.length)));
          } catch { /* cut off by a restart */ }
        }
      }
    } catch { /* unplugged: the next command runs into its time limit */ }
  }

  async close() {
    await this.#reader?.cancel().catch(() => {});
    await this.#reading;
    this.#reader?.releaseLock();
    await this.#port.close().catch(() => {});
  }

  /* Null if no answer came in time. */
  async command(command, ms = 3000) {
    let timer;
    const answer = new Promise((resolve) => {
      this.#answer = resolve;
      timer = setTimeout(resolve, ms, null);
    });
    const writer = this.#port.writable.getWriter();
    try {
      /* The empty line ends whatever was half sent before. */
      await writer.write(new TextEncoder().encode(`\n${PREFIX}${JSON.stringify(command)}\n`));
      return await answer;
    } catch {
      return null;
    } finally {
      clearTimeout(timer);
      this.#answer = () => {};
      writer.releaseLock();
    }
  }

  async info(ms) {
    const end = Date.now() + ms;
    do {
      const answer = await this.command({ cmd: 'info' }, 1000);
      if (answer?.ok && answer.version) return answer;
    } while (Date.now() < end);
    return null;
  }
}

/* Runs `work` with an open box and always closes it again. */
async function withBox(port, work) {
  const box = new Box(port);
  try {
    await box.open();
  } catch (error) {
    throw new SetupError('The box is in use by another program or page. Close it, or unplug the box and plug it in again.', { cause: error });
  }
  try {
    return await work(box);
  } finally {
    await box.close();
  }
}

/* What the box says about itself, or null if it does not run our firmware (yet). */
export const readBox = (port, { justFlashed = false } = {}) => withBox(port, (box) => box.info(justFlashed ? START_MS : 3000));

/* Sends settings, waits for the restart, reads them back and tries every Wi-Fi.
 * Returns the names of networks that are not around here. */
export const configureBox = (port, settings) => withBox(port, async (box) => {
  const answer = await box.command({ cmd: 'set', ...settings }, 5000);
  if (!answer) throw new SetupError('The box stopped answering. Unplug it, plug it in again and repeat this step.');
  if (!answer.ok) throw new SetupError(ERRORS[answer.error] ?? ERRORS.bad_request);

  await wait(1000);
  const info = await box.info(START_MS);
  const wifi = settings.wifi?.map((entry) => entry.ssid);
  if (!info || (settings.box && info.box !== settings.box) || (settings.mode && info.mode !== settings.mode)
      || (wifi && JSON.stringify(info.wifi) !== JSON.stringify(wifi))) {
    throw new SetupError('The box did not keep the settings. Try again.');
  }

  const notHere = [];
  for (const ssid of info.mode === 'easy' ? [] : info.wifi) {
    const test = await box.command({ cmd: 'test_wifi', ssid }, 35000);
    if (test?.ok) continue;
    const problem = WIFI_ERRORS[test?.error];
    if (problem) throw new SetupError(problem(ssid));
    notHere.push(ssid);
  }
  return { info, notHere };
});

export function newSecret() {
  return btoa(String.fromCharCode(...crypto.getRandomValues(new Uint8Array(32))));
}

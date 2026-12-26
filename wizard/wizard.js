import { BOARD_USB, SetupError, flash, imageVersion, loadImage } from './flash.js';
import { configureBox, newSecret, readBox } from './pair.js';

const $ = (id) => document.getElementById(id);
const modeNames = { easy: 'Easy', wifi: 'Wi-Fi', long: 'Long Distance' };

const mode = () => document.querySelector('[name=mode]:checked')?.value;

/* The box that gets new settings, and what it said about itself. Null while setting up a new pair. */
let changing = null;
/* The new pair. The secret is never stored anywhere and forgotten after box B. */
let pair = null;

/* Same form as "wifi" in docs/PROTOCOL.md. Both boxes get the whole list. */
function wifiList() {
  if (mode() === 'easy') return [];
  const known = changing?.info.wifi ?? [];
  const list = ['a', 'b']
    .map((box) => ({ ssid: $(`ssid-${box}`).value, password: $(`password-${box}`).value }))
    .filter((wifi, i, all) => wifi.ssid && all.findIndex((other) => other.ssid === wifi.ssid) === i)
    .map((wifi) => (!wifi.password && known.includes(wifi.ssid) ? { ssid: wifi.ssid } : wifi));
  /* Networks added by phone have no field here and stay. */
  return list.concat(known.slice(2).filter((ssid) => !list.some((wifi) => wifi.ssid === ssid)).map((ssid) => ({ ssid })));
}

function settings() {
  const result = { mode: mode() };
  /* Easy does not use Wi-Fi. When changing a box, what it knows stays for later. */
  if (mode() !== 'easy' || !changing) result.wifi = wifiList();
  if (mode() === 'long' && (!changing || $('broker').value !== changing.info.broker || $('broker-user').value || $('broker-password').value)) {
    Object.assign(result, { broker: $('broker').value, broker_user: $('broker-user').value, broker_password: $('broker-password').value });
  }
  return result;
}

const steps = () =>
  ['mode', 'wifi', ...(changing ? ['change'] : ['box-a', 'box-b']), 'done'].filter((step) => step !== 'wifi' || mode() !== 'easy');

let current = 'mode';

function showProgress() {
  const visible = steps();
  for (const item of $('progress').children) {
    const { step } = item.dataset;
    item.hidden = !visible.includes(step);
    item.classList.toggle('reached', visible.indexOf(step) <= visible.indexOf(current));
    if (step === current) item.setAttribute('aria-current', 'step');
    else item.removeAttribute('aria-current');
  }
}

function go(offset) {
  const visible = steps();
  $(current).hidden = true;
  current = visible[visible.indexOf(current) + offset];
  $(current).hidden = false;
  /* A message from the last visit is about settings that may have changed since. */
  const status = $(current).querySelector('.status');
  if (status) status.textContent = '';

  $('gift').hidden = mode() !== 'long';
  $('own-broker').hidden = mode() !== 'long';
  $('keep-hint').hidden = !changing;
  const names = [...new Set(wifiList().map((wifi) => wifi.ssid))];
  for (const summary of document.querySelectorAll('.summary')) {
    summary.textContent = `Mode: ${modeNames[mode()]}.` + (names.length ? ` Wi-Fi: ${names.join(', ')}.` : '');
  }

  showProgress();
  scrollTo(0, 0);
  $(current).querySelector('h1').focus();
}

/* The limits of the box: 32 bytes for a name, 8 to 63 characters or 64 hex digits for a password. */
function checkWifi() {
  for (const input of document.querySelectorAll('.ssid')) {
    const tooLong = new TextEncoder().encode(input.value).length > 32;
    input.setCustomValidity(tooLong ? 'This name is too long for a Wi-Fi name.' : '');
  }
  for (const input of document.querySelectorAll('.password')) {
    const valid = /^([ -~]{8,63}|[0-9a-f]{64})?$/i.test(input.value);
    input.setCustomValidity(valid ? '' : 'A Wi-Fi password has 8 to 63 letters, digits or signs, without accents. Leave it empty if the Wi-Fi has none.');
  }
  $('ssid-b').required = $('password-b').value !== '';
  const broker = $('broker').value;
  $('broker').setCustomValidity(/^(mqtts?:\/\/[^\s/]+\/?)?$/.test(broker) && broker.length < 128 ? '' : 'The address starts with mqtts:// or mqtt://');
}

/* ---- Boxes ---- */

/* Must run directly after a click, otherwise the browser does not ask for the port. */
async function choosePort() {
  try {
    return await navigator.serial.requestPort({ filters: [BOARD_USB] });
  } catch {
    throw new SetupError('No box was chosen. Is it plugged in? Some cables only charge, try another one.');
  }
}

/* Runs the work of one step and shows how it goes. True if it succeeded. */
async function run(step, work) {
  const status = $(step).querySelector('.status');
  const progress = $(step).querySelector('progress');
  const buttons = $(step).querySelectorAll('button');
  const show = (text, value) => {
    status.textContent = text;
    if (!progress) return;
    progress.hidden = false;
    if (value === undefined) progress.removeAttribute('value');
    else progress.value = value;
  };
  status.classList.remove('warning');
  for (const button of buttons) button.disabled = true;
  try {
    await work(show);
    status.textContent = '';
    return true;
  } catch (error) {
    if (!(error instanceof SetupError)) console.error(error);
    status.textContent = error instanceof SetupError ? error.message : 'Something unexpected happened. Unplug the box, load this page again and start over.';
    status.classList.add('warning');
    return false;
  } finally {
    if (progress) progress.hidden = true;
    for (const button of buttons) button.disabled = false;
  }
}

/* Installs the firmware if this version is not on the box yet. Returns what the box says. */
async function prepare(port, show) {
  show('Looking at the box …');
  const image = await loadImage();
  let info = await readBox(port);
  if (info?.version !== imageVersion(image)) {
    await flash(port, image, (part) => show('Installing. Do not unplug the box …', part));
    show('Starting the box for the first time …');
    info = await readBox(port, { justFlashed: true });
  }
  if (!info) throw new SetupError('The box does not start. Press RESET on it, then try again.');
  return info;
}

function showNotHere(names) {
  $('not-here').textContent = names.length
    ? `Not in range here, so not tested: ${names.join(', ')}. That is fine for the Wi-Fi of another home. If it does not work there, the box can be connected with a phone: hold K1 and K3 for 5 seconds.`
    : '';
}

const setUpBox = (box) => run(`box-${box}`, async (show) => {
  const port = await choosePort();
  const info = await prepare(port, show);
  if (box === 'a') pair = { secret: newSecret(), device: info.device };
  else if (info.device === pair.device) throw new SetupError('This is still box A. Unplug it and connect the other box.');
  show('Saving and testing the settings …');
  const result = await configureBox(port, { ...settings(), secret: pair.secret, box });
  if (box === 'a') {
    pair.id = result.info.pair;
  } else {
    if (result.info.pair !== pair.id) throw new SetupError('The boxes do not belong together. Go back and set up box A again.');
    pair = null;
    for (const input of document.querySelectorAll('.password, .secret')) input.value = '';
  }
  showNotHere(result.notHere);
});

const readForChange = () => run('mode', async () => {
  const port = await choosePort();
  const info = await readBox(port);
  if (!info?.pair) throw new SetupError('This box is not set up yet. Choose where your boxes will be and press Continue.');
  changing = { port, info };
  document.querySelector(`[name=mode][value=${info.mode}]`).checked = true;
  $('ssid-a').value = info.wifi[0] ?? '';
  $('ssid-b').value = info.wifi[1] ?? '';
  $('broker').value = info.broker;
  $('change-box').hidden = true;
  $('mode-title').textContent = `Where will box ${info.box.toUpperCase()} be?`;
  showProgress();
});

const saveChange = () => run('change', async (show) => {
  await prepare(changing.port, show);
  show('Saving and testing the settings …');
  showNotHere((await configureBox(changing.port, settings())).notHere);
  $('done-text').textContent = 'The new settings are on this box. If the other box needs them as well, load this page again and connect it.';
});

const work = { 'box-a': () => setUpBox('a'), 'box-b': () => setUpBox('b'), change: saveChange };

for (const form of document.forms) {
  form.addEventListener('submit', async (event) => {
    event.preventDefault();
    if (!work[form.id] || await work[form.id]()) go(1);
  });
}
for (const button of document.querySelectorAll('.back:not(#change-box)')) button.addEventListener('click', () => go(-1));
$('change-box').addEventListener('click', readForChange);
$('mode').addEventListener('change', showProgress);
$('restart').addEventListener('click', () => location.reload());
$('wifi').addEventListener('input', checkWifi);
$('show-passwords').addEventListener('change', (event) => {
  for (const input of document.querySelectorAll('.password, .secret')) input.type = event.target.checked ? 'text' : 'password';
});

$('no-serial').hidden = 'serial' in navigator;
$('change-box').disabled = !('serial' in navigator);
checkWifi();
showProgress();

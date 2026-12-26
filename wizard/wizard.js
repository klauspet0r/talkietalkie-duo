'use strict';

const $ = (id) => document.getElementById(id);
const modeNames = { easy: 'Easy', wifi: 'Wi-Fi', long: 'Long Distance' };

const mode = () => document.querySelector('[name=mode]:checked')?.value;

/* Same form as "wifi" in docs/PROTOCOL.md. Both boxes get the whole list. */
function wifiList() {
  if (mode() === 'easy') return [];
  return ['a', 'b']
    .map((box) => ({ ssid: $(`ssid-${box}`).value, password: $(`password-${box}`).value }))
    .filter((wifi) => wifi.ssid);
}

const steps = () =>
  ['mode', 'wifi', 'box-a', 'box-b', 'done'].filter((step) => step !== 'wifi' || mode() !== 'easy');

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

  $('gift').hidden = mode() !== 'long';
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
}

for (const form of document.forms) {
  form.addEventListener('submit', (event) => {
    event.preventDefault();
    go(1);
  });
}
for (const button of document.querySelectorAll('.back')) button.addEventListener('click', () => go(-1));
$('mode').addEventListener('change', showProgress);
$('restart').addEventListener('click', () => location.reload());
$('wifi').addEventListener('input', checkWifi);
$('show-passwords').addEventListener('change', (event) => {
  for (const input of document.querySelectorAll('.password')) input.type = event.target.checked ? 'text' : 'password';
});

$('no-serial').hidden = 'serial' in navigator;
checkWifi();
showProgress();

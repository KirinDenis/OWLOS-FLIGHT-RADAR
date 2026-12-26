// The page's own check, against the twin: index.html?check runs it and writes a line ok or FAIL for each thing it
// tries, in the page and in the console. Every way the page is used, and every way the cable breaks. About a minute:
// the last check waits out the page's 40 s WiFi watch.

const wait = (ms) => new Promise((r) => {
  setTimeout(r, ms);
});
const until = async (f, ms = 8000) => {
  const t = Date.now() + ms;
  while (Date.now() < t) {
    if (f()) {
      return true;
    }
    await wait(50);
  }
  return false;
};
const $ = (id) => document.getElementById(id);
const said = () => $('say').textContent;
const submit = () => $('form').requestSubmit();

export async function check() {
  const pre = $('check');
  pre.hidden = false;
  let fails = 0;
  let count = 0;
  const line = (ok, what) => {
    count++;
    fails += ok ? 0 : 1;
    const text = `${ok ? 'ok  ' : 'FAIL'} ${what}`;
    pre.textContent += `${text}\n`;
    console.log(text);
  };
  const errors = [];
  window.addEventListener('unhandledrejection', (e) => errors.push(String(e.reason)));
  window.addEventListener('error', (e) => errors.push(String(e.message)));
  const field = (id, v) => {
    $(`f-${id}`).value = v;
  };

  $('try').click();
  line(await until(() => !$('form').hidden && said().startsWith('The twin answers')), 'TRY THE TWIN: it answers, and the form shows what it has');

  field('name', 'Kitchen \u00f6wl');
  field('theme', '1');
  field('bright', '0');
  submit();
  line(await until(() => said().startsWith('Kept:')), 'a name past English, a theme and a brightness: kept');
  submit();
  await wait(100);
  line(said() === 'Nothing changed: nothing sent.', 'nothing changed: nothing sent');
  field('name', '\u00e9'.repeat(12));
  submit();
  await wait(100);
  line(said().startsWith('The name is 1 to 23 bytes'), 'a name of 24 bytes: refused before it is sent');
  field('name', 'Kitchen \u00f6wl');

  field('ssid', 'OWL-TEST');
  field('pass', 'owls-fly-at-night');
  submit();
  line(await until(() => said().includes('on the WiFi as 192.168.4.20'), 15000), 'a network and its password: on the WiFi');
  field('pass', 'not-the-password');
  submit();
  line(await until(() => said().includes('the password looks wrong'), 30000), 'a wrong password: three DOWNs, then said in words');
  field('ssid', 'NO-SUCH-NET');
  $('f-open').checked = true;
  submit();
  line(await until(() => said().includes('the network is not found'), 30000), 'a network that is not there: said in words');
  field('ssid', 'OWL-OPEN');
  $('f-open').checked = true;
  submit();
  line(await until(() => said().includes('on the WiFi'), 15000), 'an open network: on the WiFi');
  field('ssid', '');
  submit();
  line(await until(() => said().startsWith('Kept. The WiFi is off'), 8000), 'no network: the WiFi off, and said so');
  await wait(500);
  line(said().startsWith('Kept. The WiFi is off'), 'and nothing said over it');
  const log = $('log').textContent;
  line(!log.includes('owls-fly-at-night') && !log.includes('not-the-password') && !localStorage.length && !sessionStorage.length,
    'no password in the page\'s log, nothing in the browser\'s storage');

  const port = window.twinPort;
  port.restart();
  await wait(300);
  $('read').click();
  await until(() => said() === 'That is what the board has.');
  line($('f-name').value === 'Kitchen \u00f6wl' && $('f-theme').value === '1' && $('f-bright').value === '0',
    'RESTART: junk on the line, a boot, every setting kept');
  port.noise();
  await wait(100);
  $('read').click();
  line(await until(() => said() === 'That is what the board has.', 4000), 'NOISE: a framing error, and the link carries on');
  port.mute = true;
  $('read').click();
  line(await until(() => said().startsWith('The board did not say'), 9000), 'MUTE: no answer, said in words');
  port.mute = false;
  await wait(200);
  port.stuck = true;
  field('theme', '3');
  submit();
  line(await until(() => said().startsWith('Nothing went'), 6000), 'STUCK: a write that ends after 2 s, said in words');
  port.stuck = false;
  line(await window.page.link.sendSet({ lat: 91 }) === 'OWLOS ERR home is not on Earth', 'a home off Earth sent past the form: refused by the board');
  await window.page.link.send('OWLOS SET {"name":"Cut');
  line(await window.page.link.expect('OWLOS ERR', 2000) === 'OWLOS ERR the settings came cut short, send them again',
    'a SET cut short: refused by the board');
  $('t-unplug').click();
  line(await until(() => said().startsWith('The cable went quiet'), 4000), 'UNPLUG: the page says the cable went quiet');
  await wait(1300);
  $('try').click();
  line(await until(() => !$('form').hidden && said().startsWith('The twin answers'), 9000), 'and connects again once it is back');
  $('t-erase').click();
  await wait(200);
  $('read').click();
  await until(() => said() === 'That is what the board has.');
  line($('f-name').value === 'owl', 'ERASE: a new board, its defaults');
  await wait(41000);
  line(said() === 'That is what the board has.', 'no WiFi watch of an earlier SET speaks up later');
  line(errors.length === 0, `no error left uncaught${errors.length ? `: ${errors.join('; ')}` : ''}`);

  const end = fails ? `${fails} of ${count} checks FAIL` : `all ${count} checks pass`;
  pre.textContent += `${end}\n`;
  console.log(end);
  return !fails;
}

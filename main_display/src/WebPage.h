#pragma once
#include <pgmspace.h>

// The whole web interface. It is static: all values come from the JSON handlers in WebUI.cpp.
static const char WEB_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>RiiWynch</title>
<style>
:root { --bg:#0c0c11; --card:#17171f; --line:#2c2c38; --text:#e8f7f7; --dim:#9a9aaa; --cyan:#00ffff; --pink:#ff00ff; --ok:#3dff8b; --bad:#ff5c5c; --warn:#ffc14d; }
* { box-sizing:border-box; }
body { margin:0; background:var(--bg); color:var(--text); font:17px/1.4 system-ui, sans-serif; }
header { position:sticky; top:0; z-index:2; background:var(--bg); border-bottom:1px solid var(--line); }
.top, nav, main { max-width:640px; margin:0 auto; }
.top { display:flex; justify-content:space-between; align-items:center; padding:10px 16px 4px; }
.top b { color:var(--cyan); font-size:20px; letter-spacing:.5px; }
.pill { border-radius:99px; padding:3px 14px; font-weight:700; font-size:14px; background:var(--line); color:var(--dim); }
.ok { color:var(--ok); } .bad { color:var(--bad); } .warn { color:var(--warn); } .dim { color:var(--dim); }
nav { display:flex; }
nav button { flex:1; min-width:0; background:none; border:0; border-bottom:3px solid transparent; color:var(--dim); font:inherit; font-size:clamp(12.5px, 3.8vw, 15px); padding:12px 0 9px; cursor:pointer; }
nav button.alert::after { content:" !"; color:var(--warn); font-weight:800; }
nav button.on { color:var(--cyan); border-color:var(--pink); }
main { padding:14px 14px 100px; }
section { display:none; } section.on { display:block; }
.card { background:var(--card); border:1px solid var(--line); border-radius:14px; padding:14px 16px; margin-bottom:14px; }
h2 { font-size:17px; margin:0 0 8px; color:var(--pink); }
.row, .f { display:flex; justify-content:space-between; align-items:center; gap:12px; padding:9px 0; border-top:1px solid var(--line); }
.row:first-of-type, .f:first-of-type { border-top:0; }
.row span:last-child { font-weight:600; text-align:right; }
.big { font-size:44px; font-weight:800; text-align:center; letter-spacing:1px; line-height:1.2; }
p { margin:6px 0; } .note { color:var(--dim); font-size:15px; }
input, select { font:inherit; font-size:18px; color:var(--text); background:var(--bg); border:2px solid var(--line); border-radius:10px; padding:9px 10px; min-width:0; }
input:focus, select:focus, button:focus-visible, summary:focus-visible { outline:2px solid var(--cyan); outline-offset:1px; }
.f i { display:inline-block; width:22px; font-style:normal; color:var(--dim); }
.f input { width:96px; text-align:right; margin-right:8px; }
input.changed { border-color:var(--warn); } input.wrong { border-color:var(--bad); }
.pair { display:flex; gap:10px; margin:8px 0; } .pair > :first-child { flex:1; }
.wide { width:100%; margin:6px 0; }
.btn { font:inherit; font-weight:600; color:var(--cyan); background:none; border:2px solid var(--pink); border-radius:10px; padding:9px 18px; cursor:pointer; }
.btn:disabled { color:var(--dim); border-color:var(--line); cursor:default; }
summary { cursor:pointer; color:var(--pink); font-weight:700; padding:2px 0; }
svg { width:100%; display:block; } svg text { fill:var(--dim); font-size:21px; }
.ride { padding:10px 0; border-top:1px solid var(--line); } .ride:first-child { border-top:0; }
.ride div { display:flex; justify-content:space-between; gap:12px; }
#bar { position:fixed; left:0; right:0; bottom:0; display:none; background:var(--card); border-top:1px solid var(--line); }
#bar.on { display:block; }
#bar div { max-width:640px; margin:0 auto; padding:10px 16px; display:flex; align-items:center; gap:10px; }
#bar span { flex:1; font-size:15px; }
#save:enabled { background:var(--pink); color:#000; }
#msg { display:none; position:sticky; top:96px; z-index:1; border-radius:10px; padding:10px 14px; margin-bottom:14px; background:#123a25; color:var(--ok); }
#msg.on { display:block; } #msg.bad { background:#401a1a; color:#ff9c9c; }
footer { text-align:center; color:var(--dim); font-size:14px; padding:8px; }
</style>
</head>
<body>
<header>
  <div class="top"><b>RiiWynch</b><span class="pill" id="pill">...</span></div>
  <nav>
    <button data-tab="home">Home</button><button data-tab="profiles">Profiles</button><button data-tab="engine">Engine</button><button data-tab="remote">Remote</button><button data-tab="stats">Stats</button><button data-tab="wifi">Wi-Fi</button>
  </nav>
</header>
<main>
<div id="msg" role="status"></div>

<section id="home">
  <div class="card"><div class="big" id="state">...</div><p class="note" id="stateText" style="text-align:center"></p></div>
  <div class="card">
    <div class="row"><span>Profile</span><span id="hProfile">-</span></div>
    <div class="row"><span>Set speed</span><span id="hSpeed">-</span></div>
    <div class="row"><span>Remote battery</span><span id="hBattery">-</span></div>
    <div class="row"><span>Signal</span><span id="hSignal">-</span></div>
    <p class="warn" id="speedWarn" hidden>The set speed is 0 %. After the start, the throttle goes down to 0 %. Set it with Up / Down or on the remote.</p>
  </div>
  <div class="card"><h2>Last ride</h2><div id="lastRide" class="note">No rides yet</div></div>
</section>

<section id="profiles">
  <div class="card">
    <div class="pair"><select id="select" aria-label="Profile"></select><button class="btn" id="del">Delete</button></div>
    <svg id="curve" viewBox="0 0 600 330" role="img" aria-label="Throttle during the start"></svg>
  </div>
  <div class="card" id="ramp"><h2>Start ramp</h2>
    <label class="f"><span>Stage 1 speed</span><span><input name="stage1Speed"><i>%</i></span></label>
    <label class="f"><span>Stage 1 time</span><span><input name="stage1Duration"><i>s</i></span></label>
    <label class="f"><span>Stage 2 speed</span><span><input name="stage2Speed"><i>%</i></span></label>
    <label class="f"><span>Stage 2 time</span><span><input name="stage2Duration"><i>s</i></span></label>
    <label class="f"><span>Time to set speed</span><span><input name="stage3Duration"><i>s</i></span></label>
  </div>
  <div class="card note" id="noRamp">MANUAL has no start ramp. It goes straight to the set speed after the starter.</div>
  <details class="card"><summary>New profile</summary>
    <div class="pair"><input id="newName" maxlength="8" autocomplete="off" placeholder="Name" aria-label="Name"><button class="btn" id="add">Add</button></div>
    <p class="note">Up to 8 letters or numbers, up to 6 own profiles. It starts as a copy of the selected one.</p>
  </details>
</section>

<section id="engine">
  <div class="card"><h2>Engine</h2>
    <label class="f"><span>Starter time</span><span><input name="starterRelayTime"><i>s</i></span></label>
    <label class="f"><span>Stop cooldown</span><span><input name="stopCooldownDuration"><i>s</i></span></label>
    <p class="note">The same for all profiles. During the cooldown the engine stop stays active and no start is possible, so it must be long enough to bring the engine to a halt.</p>
  </div>
  <div class="card"><h2>Servo angles</h2>
    <label class="f"><span>Gas idle</span><span><input name="gasIdleAngle"><i>&deg;</i></span></label>
    <label class="f"><span>Gas maximum</span><span><input name="gasMaxAngle"><i>&deg;</i></span></label>
    <label class="f"><span>Choke</span><span><input name="chokeAngle"><i>&deg;</i></span></label>
    <label class="f"><span>Brake</span><span><input name="brakeAngle"><i>&deg;</i></span></label>
    <p class="note">The same for all profiles.</p>
  </div>
</section>

<section id="remote">
  <div class="card"><h2>Hands-free</h2>
    <label class="f"><span>Stop delay</span><span><input name="remoteStopDelayMs"><i>s</i></span></label>
    <p class="note">How long the engine keeps running after both buttons are released. The rider switches it on for one ride by holding both buttons.</p>
  </div>
  <div class="card"><h2>Connection</h2>
    <div class="row"><span>Remote</span><span id="rLink">-</span></div>
    <div class="row"><span>Battery</span><span id="rBattery">-</span></div>
    <div class="row"><span>Signal</span><span id="rSignal">-</span></div>
  </div>
  <div class="card"><h2>Pairing</h2>
    <div class="row"><span>Status</span><span id="rPair">-</span></div>
    <p class="note">Press the button, then switch on the new remote while holding both of its buttons. You have 60 seconds. The old remote stops working once the new one is paired.</p>
    <button class="btn" id="pair">Pair new remote</button>
  </div>
  <details class="card"><summary>Radio details</summary><div id="radio"></div></details>
</section>

<section id="stats">
  <div class="card">
    <div class="row"><span>Starts</span><span id="sStarts">-</span></div>
    <div class="row"><span>Running time</span><span id="sRuntime">-</span></div>
  </div>
  <div class="card"><h2>Last rides</h2><div id="rides" class="note">No rides yet</div>
    <p class="note">Signal is the weakest value during the ride.</p></div>
  <button class="btn" id="reset">Reset stats and rides</button>
</section>
<section id="wifi">
  <div class="card"><h2>Wi-Fi password</h2>
    <div class="row"><span>Network</span><span>RiiWynch</span></div>
    <p class="warn" id="wifiWarn" hidden>The default password is still in use. Anyone nearby can change your settings.</p>
    <input class="wide" id="pass1" type="password" maxlength="63" autocomplete="new-password" placeholder="New password" aria-label="New password">
    <input class="wide" id="pass2" type="password" maxlength="63" autocomplete="new-password" placeholder="Repeat password" aria-label="Repeat password">
    <p class="note">8 to 63 characters, no umlauts. You then have to reconnect to the Wi-Fi.</p>
    <button class="btn" id="wifiSave">Change password</button>
    <p class="note">Forgotten? Hold Up + Down on the main unit while switching it on, for 3 seconds. The default password is then valid again.</p>
  </div>
</section>
<footer>Mit &#10084; vom Silvan und Fabio</footer>
</main>
<div id="bar"><div><span id="barText"></span><button class="btn" id="undo">Undo</button><button class="btn" id="save">Save</button></div></div>

<script>
// Allowed values. Times are in ms here and on the Main Unit, but shown in seconds.
const LIMITS = {
  stage1Speed: [5, 100], stage1Duration: [100, 30000, 's'], stage2Speed: [5, 100], stage2Duration: [100, 30000, 's'],
  stage3Duration: [100, 30000, 's'], gasIdleAngle: [0, 180], gasMaxAngle: [0, 180], chokeAngle: [0, 180], brakeAngle: [0, 180],
  starterRelayTime: [100, 10000, 's'], stopCooldownDuration: [500, 30000, 's'], remoteStopDelayMs: [0, 30000, 's']
};
const $ = id => document.getElementById(id);
let settings = null, tab = 'home', running = false, fails = 0, msgTimer = 0;

const fields = name => [...$(name).querySelectorAll('input[name]')];
const show = (name, ms) => LIMITS[name][2] ? String(ms / 1000) : String(ms);
function read(input) { // Value in ms, % or degrees, NaN if not allowed
  const text = input.value.trim().replace(',', '.'), [min, max, seconds] = LIMITS[input.name];
  if (!/^\d+(\.\d+)?$/.test(text)) return NaN;
  const value = seconds ? Math.round(text * 1000) : Number(text);
  return Number.isInteger(value) && value >= min && value <= max ? value : NaN;
}
const changes = () => settings ? fields(tab).filter(i => read(i) !== settings.values[i.name]) : [];

function message(text, bad) {
  $('msg').textContent = text;
  $('msg').className = bad ? 'on bad' : 'on';
  clearTimeout(msgTimer);
  msgTimer = setTimeout(() => $('msg').className = '', 6000);
}
async function request(url, values) {
  const options = { signal: AbortSignal.timeout ? AbortSignal.timeout(5000) : undefined };
  if (values) { options.method = 'POST'; options.body = new URLSearchParams(values); }
  const data = await (await fetch(url, options)).json();
  if (data.error) throw new Error(data.error);
  return data;
}
const act = job => async () => { try { await job(); } catch (e) { message(e.message || 'No answer from the main unit', true); } };

function update() {
  const inputs = fields(tab), changed = changes();
  for (const i of inputs) {
    i.classList.toggle('wrong', isNaN(read(i)));
    i.classList.toggle('changed', changed.includes(i));
  }
  let problem = '';
  const wrong = inputs.find(i => isNaN(read(i)));
  if (wrong) {
    const [min, max, seconds] = LIMITS[wrong.name], name = wrong.closest('label').firstElementChild.textContent;
    problem = name + ': ' + show(wrong.name, min) + ' to ' + show(wrong.name, max) + (seconds ? ' s' : '');
  } else if (tab === 'engine') {
    const [idle, max] = ['gasIdleAngle', 'gasMaxAngle'].map(n => inputs.find(i => i.name === n));
    if (read(max) < read(idle)) problem = 'Gas maximum must not be below gas idle';
  }
  if (running) problem = 'Engine running, no changes possible';
  $('bar').className = inputs.length ? 'on' : '';
  $('barText').textContent = problem || (changed.length ? changed.length + (changed.length > 1 ? ' unsaved changes' : ' unsaved change') : 'All saved');
  $('barText').className = problem ? 'bad' : changed.length ? 'warn' : 'dim';
  $('save').disabled = !changed.length || !!problem;
  $('undo').disabled = !changed.length;
  if (tab === 'profiles') drawCurve();
}
function fill(data) {
  settings = data;
  for (const i of document.querySelectorAll('input[name]')) i.value = show(i.name, data.values[i.name]);
  $('select').replaceChildren(...data.profiles.map(p => new Option(p.name, p.id, false, p.id === data.profile)));
  $('del').hidden = data.profiles.find(p => p.id === data.profile).builtIn;
  $('ramp').hidden = data.manual;
  $('noRamp').hidden = !data.manual;
  $('radio').innerHTML = data.radio.map(r => '<div class="row"><span>' + r[0] + '</span><span>' + r[1] + '</span></div>').join('') +
    '<div class="row"><span>Received / sent</span><span id="rCount">-</span></div><div class="row"><span>Errors received / sent</span><span id="rErrors">-</span></div>';
  update();
}
const mayLeave = () => !changes().length || confirm('Discard the unsaved changes?');

function open(name) {
  if (name !== tab && !mayLeave()) return;
  if (settings) fill(settings);
  $('msg').className = '';
  tab = $(name) && $(name).tagName === 'SECTION' ? name : 'home';
  for (const s of document.querySelectorAll('section')) s.classList.toggle('on', s.id === tab);
  for (const b of document.querySelectorAll('nav button')) b.classList.toggle('on', b.dataset.tab === tab);
  history.replaceState(null, '', '#' + tab);
  scrollTo(0, 0);
  update();
  if (tab === 'home' || tab === 'stats') loadStats();
}

// Throttle during the start, follows updateStartup() in the firmware
function drawCurve() {
  if (!settings) return;
  const value = name => { const v = read(document.querySelector('input[name=' + name + ']')); return isNaN(v) ? settings.values[name] : v; };
  const IDLE = 5, wait = settings.manual ? 0 : 300, starter = value('starterRelayTime'), speed = settings.setSpeed;
  const points = [[0, IDLE], [wait + starter, IDLE]];
  let t = wait + starter;
  if (!settings.manual) {
    points.push([t += value('stage1Duration'), value('stage1Speed')], [t += value('stage2Duration'), value('stage2Speed')]);
    t += value('stage3Duration');
  }
  points.push([t, speed]);
  const end = t * 1.12; // Show some riding after the start
  points.push([end, speed]);
  const X0 = 66, X1 = 590, Y0 = 250, Y1 = 14;
  const x = ms => X0 + ms / end * (X1 - X0), y = pct => Y0 - pct / 100 * (Y0 - Y1);
  let svg = '<rect x="' + x(wait) + '" y="' + Y1 + '" width="' + (x(wait + starter) - x(wait)) + '" height="' + (Y0 - Y1) + '" fill="#ff00ff" opacity=".25"/>';
  for (const pct of [0, 50, 100]) svg += '<path d="M' + X0 + ' ' + y(pct) + 'H' + X1 + '" stroke="#3a3a48"/><text x="58" y="' + (y(pct) + 7) + '" text-anchor="end">' + pct + '%</text>';
  let last = -100;
  for (const p of points.slice(0, -1)) {
    if (x(p[0]) - last < 62) continue; // No overlapping times
    last = x(p[0]);
    svg += '<text x="' + last + '" y="' + (Y0 + 27) + '" text-anchor="middle">' + (p[0] / 1000).toFixed(1) + 's</text>';
  }
  $('curve').innerHTML = svg + '<polyline fill="none" stroke="#00ffff" stroke-width="4" stroke-linejoin="round" points="' + points.map(p => x(p[0]) + ',' + y(p[1])).join(' ') + '"/>' +
    '<text x="' + X0 + '" y="318"><tspan fill="#ff00ff">Starter on</tspan>, then to the set speed (now ' + speed + '%)</text>';
}

const volts = mv => (mv / 1000).toFixed(2) + ' V';
function setText(id, text, className) { $(id).textContent = text; $(id).className = className || ''; }
function showLive(d) {
  if (running !== (d.state === 'RUN')) { // A ride has started or ended
    running = !running;
    update();
    loadStats();
  }
  const info = { READY: ['ok', 'A start will be accepted'], STOP: ['bad', 'Stop is pressed or the engine is being stopped'],
                 WAIT: ['warn', 'Cooldown, no start possible yet'], RUN: ['ok', 'The engine is running'] }[d.state];
  setText('state', d.state, 'big ' + info[0]);
  $('stateText').textContent = info[1];
  setText('pill', d.state, 'pill ' + info[0]);
  setText('hProfile', d.profileName);
  setText('hSpeed', d.setSpeed + ' %', d.setSpeed ? '' : 'warn');
  $('speedWarn').hidden = d.setSpeed > 0;
  const low = d.batteryMv > 0 && d.batteryMv < 3500;
  for (const id of ['hBattery', 'rBattery']) setText(id, d.batteryMv ? volts(d.batteryMv) + (low ? ' LOW' : '') : '-', low ? 'bad' : '');
  for (const id of ['hSignal', 'rSignal']) setText(id, d.connected ? (d.rssi === null ? '-' : d.rssi + ' dBm') : 'No remote', d.connected ? '' : 'dim');
  setText('rLink', d.connected ? 'Connected' : 'Not connected', d.connected ? 'ok' : 'bad');
  setText('rPair', d.pairingOpen ? 'Waiting for remote' : d.paired ? 'Paired' : 'Not paired', d.pairingOpen ? 'warn' : d.paired ? 'ok' : 'bad');
  if ($('rCount')) { $('rCount').textContent = d.rx + ' / ' + d.tx; $('rErrors').textContent = d.rxErrors + ' / ' + d.txFailures; }
  $('wifiWarn').hidden = !d.defaultPassword;
  document.querySelector('[data-tab=wifi]').classList.toggle('alert', d.defaultPassword);
}
async function poll() {
  try {
    const d = await request('/api/live');
    fails = 0;
    showLive(d);
    if (!settings) fill(await request('/api/settings'));
    else if (d.profile !== settings.profile && !changes().length) fill(await request('/api/settings'));
    else if (d.setSpeed !== settings.setSpeed) { settings.setSpeed = d.setSpeed; if (tab === 'profiles') drawCurve(); }
  } catch (e) {
    if (++fails === 2) {
      setText('pill', 'NO ANSWER', 'pill');
      setText('state', '...', 'big dim');
      $('stateText').textContent = 'No answer. Check the Wi-Fi connection.';
    }
  }
  setTimeout(poll, 1000);
}

const time = s => Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0');
const rideHtml = r => '<div class="ride"><div><b>' + r.number + ' &middot; ' + r.mode + '</b><b>' + (r.seconds === null ? '-' : time(r.seconds)) + '</b></div>' +
  '<div><span class="' + (r.normal ? '' : 'bad') + '">' + r.end + '</span><span>' + (r.rssi ? r.rssi + ' dBm' : '-') + ' &middot; ' + (r.batteryMv ? volts(r.batteryMv) : '-') + '</span></div>' +
  '<div><span>Started ' + (r.remote ? 'with the remote' : 'at the main unit') + '</span></div></div>';
async function loadStats() {
  try {
    const d = await request('/api/stats');
    $('sStarts').textContent = d.starts;
    $('sRuntime').textContent = Math.floor(d.runtime / 3600) + ' h ' + Math.floor(d.runtime % 3600 / 60) + ' min';
    $('rides').innerHTML = d.rides.map(rideHtml).join('') || 'No rides yet';
    $('lastRide').innerHTML = d.rides.length ? rideHtml(d.rides[0]) : 'No rides yet';
  } catch (e) { /* The next poll shows that there is no answer */ }
}

const profileAction = async (action, values, text) => {
  try { await request('/profile/' + action, values); message(text); }
  finally { fill(await request('/api/settings')); }
};
for (const b of document.querySelectorAll('nav button')) b.onclick = () => open(b.dataset.tab);
for (const i of document.querySelectorAll('input[name]')) { i.inputMode = LIMITS[i.name][2] ? 'decimal' : 'numeric'; i.autocomplete = 'off'; }
document.addEventListener('input', e => { if (e.target.name) update(); });
$('undo').onclick = () => fill(settings);
$('save').onclick = act(async () => {
  const values = {};
  for (const i of changes()) values[i.name] = read(i);
  if (tab === 'profiles') values.profile = settings.profile;
  fill(await request('/api/save', values));
  message('Saved');
});
$('select').onchange = act(async () => {
  const id = $('select').value;
  if (!mayLeave()) { $('select').value = settings.profile; return; }
  await profileAction('select', { id }, 'Profile selected');
});
$('add').onclick = act(async () => {
  if (!mayLeave()) return;
  await profileAction('add', { name: $('newName').value }, 'Profile added');
  $('newName').value = '';
});
$('del').onclick = act(async () => {
  const name = $('select').selectedOptions[0].text;
  if (confirm('Delete the profile ' + name + '?')) await profileAction('delete', { id: settings.profile }, name + ' deleted');
});
$('pair').onclick = act(async () => { await request('/pair', { start: 1 }); message('Pairing is open for 60 seconds'); });
$('reset').onclick = act(async () => {
  if (!confirm('Delete all rides and set starts and running time to zero? This cannot be undone.')) return;
  await request('/resetStats', { reset: 1 });
  loadStats();
});
$('wifiSave').onclick = act(async () => {
  const password = $('pass1').value;
  if (password !== $('pass2').value) throw new Error('The two passwords are different');
  if (!/^[ -~]{8,63}$/.test(password)) throw new Error('Use 8 to 63 characters, no umlauts');
  await request('/wifiPassword', { password });
  $('pass1').value = $('pass2').value = '';
  message('Password changed. Reconnect to the Wi-Fi with the new password.');
});
addEventListener('beforeunload', e => { if (changes().length) e.preventDefault(); });
open(location.hash.slice(1) || 'home');
poll();
</script>
</body>
</html>
)rawliteral";

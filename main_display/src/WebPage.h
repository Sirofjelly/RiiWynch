#pragma once
#include <pgmspace.h>

// The whole web interface. It is static: all values come from the JSON handlers in WebUI.cpp.
static const char WEB_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="theme-color" content="#0c0c11">
<title>RiiWynch</title>
<style>
/* Font: Orbitron, cut down to the basic characters, all weights. Copyright 2018 The Orbitron Project Authors
   (https://github.com/theleagueof/orbitron), SIL Open Font License 1.1, https://openfontlicense.org */
@font-face { font-family:Orbitron; font-weight:400 900; src:url(data:font/woff2;base64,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) format("woff2"); }
/* A machine plate with a display and keys. The display is filled while the engine runs or is stopped. */
:root { color-scheme:dark; --bg:#0c0c11; --card:#1b1b25; --line:#3a3a49; --text:#e8f7f7; --dim:#a3a3b3; --cyan:#00ffff; --pink:#ff00ff; --ok:#3dff8b; --bad:#ff5c5c; --warn:#ffc14d; }
* { box-sizing:border-box; } [hidden] { display:none !important; }
body { margin:0; padding:6px; background:var(--bg); color:var(--text); font:500 15px/1.5 Orbitron, sans-serif; }
h1, h2, nav button, .display b, .line, .v, input, select, .ride > b { font-family:inherit; font-weight:700; }
.plate { max-width:600px; margin:0 auto; padding:14px 14px 18px; border:2px solid var(--line); border-radius:16px;
  background:radial-gradient(circle at 15px 15px, var(--line) 4px, transparent 5px), radial-gradient(circle at calc(100% - 15px) 15px, var(--line) 4px, transparent 5px),
    radial-gradient(circle at 15px calc(100% - 15px), var(--line) 4px, transparent 5px), radial-gradient(circle at calc(100% - 15px) calc(100% - 15px), var(--line) 4px, transparent 5px); }
h1 { margin:0 0 10px; font-size:21px; line-height:1.2; text-align:center; color:var(--cyan); }
h2 { margin:34px 0 8px; font-size:18px; line-height:1.3; color:var(--pink); }
.stick { position:sticky; top:0; z-index:2; background:var(--bg); padding:4px 0 10px; }
.home .stick { position:static; }
.display { background:#000; border:2px solid var(--line); border-radius:10px; padding:5px; color:var(--dim); }
.display > div { border:1px solid currentColor; border-radius:6px; padding:10px 14px; display:flex; align-items:center; justify-content:space-between; }
.display b { order:-1; font-size:22px; line-height:1.15; } .display p, .display .power { display:none; }
.home .display > div { display:block; text-align:center; } .home .display b { display:block; font-size:clamp(44px, 15vw, 88px); margin:20px 0 8px; }
.home.OFFLINE .display b { font-size:clamp(34px, 11.5vw, 70px); }
.home .display p { display:block; margin:0 0 10px; } .home .display .power { display:flex; align-items:center; gap:8px; }
.line { display:flex; justify-content:space-between; gap:10px; font-size:14px; color:var(--text); }
.READY .display { color:var(--ok); } .WAIT .display { color:var(--warn); } .display p { color:var(--text); }
.RUN .display { background:var(--ok); } .STOP .display { background:var(--bad); } .RUN .display *, .STOP .display * { color:#000; }
nav { display:grid; grid-template-columns:repeat(3, 1fr); gap:8px; }
nav button { min-width:0; height:46px; padding:0 2px; font-size:clamp(12px, 3.5vw, 15px); color:var(--cyan); background:var(--card); border:0; border-bottom:4px solid var(--line); border-radius:7px; cursor:pointer; }
nav button.on { background:var(--pink); border-color:#a300a3; color:#000; }
nav button.alert::after { content:" !"; color:var(--warn); } nav button.on.alert::after { color:#000; }
section { display:none; } section.on { display:block; }
.row, .f { display:flex; justify-content:space-between; align-items:center; gap:12px; min-height:54px; border-bottom:1px solid var(--line); }
.v { font-size:16px; text-align:right; } .v.large { font-size:24px; } .signal { display:flex; align-items:center; gap:10px; }
.icon { width:27px; height:18px; flex:none; }
.ok { color:var(--ok); } .bad { color:var(--bad); } .warn { color:var(--warn); } .dim { color:var(--dim); }
p { margin:10px 0; } .note { color:var(--dim); font-size:13px; }
.alarm { border:2px solid var(--warn); border-radius:7px; color:var(--warn); padding:10px 12px; margin:16px 0 0; }
.gauge { height:22px; padding:4px; background:#000; border:2px solid var(--line); border-radius:5px; } .gauge i { display:block; height:100%; width:0; background:var(--cyan); }
.ticks { position:relative; height:34px; margin:0 6px; color:var(--dim); font-size:12px; } .ticks span { position:absolute; top:3px; transform:translateX(-50%); } .ticks span:first-child { transform:none; } .ticks span:last-child { right:0; transform:none; }
.ticks + .alarm { margin-top:6px; }
input, select { font-size:17px; color:var(--text); background:#000; border:2px solid var(--line); border-radius:7px; padding:0 10px; min-width:0; height:46px; }
input::placeholder { font-size:15px; font-weight:500; color:var(--dim); }
input:focus, select:focus, button:focus-visible, summary:focus-visible { outline:2px solid var(--cyan); outline-offset:1px; }
.u { position:relative; display:inline-block; } .u input { width:104px; text-align:right; padding-right:32px; }
.u i { position:absolute; right:11px; top:11px; font-style:normal; color:var(--dim); pointer-events:none; }
input.changed { border-color:var(--warn); } input.wrong { border-color:var(--bad); }
.stages { display:grid; grid-template-columns:1fr auto auto; gap:10px; align-items:center; } .stages input { width:clamp(84px, 26vw, 104px); padding:0 29px 0 4px; } .stages i { right:9px; } .stages .h { color:var(--dim); font-size:13px; }
.pair { display:flex; gap:10px; margin:0 0 10px; } .pair > :first-child { flex:1; }
#select { width:100%; height:56px; margin-top:20px; font-size:clamp(21px, 6.5vw, 26px); color:var(--cyan); } #select option { font-size:17px; color:var(--text); }
.wide { display:block; width:100%; margin:12px 0; }
.btn { font:700 15px/1.2 Orbitron, sans-serif; min-height:46px; color:var(--cyan); background:var(--card); border:0; border-bottom:4px solid var(--line); border-radius:7px; padding:4px 16px; cursor:pointer; }
.btn.red { color:var(--bad); } .btn.main { background:var(--pink); border-color:#a300a3; color:#000; }
.btn:disabled { background:var(--card); border-color:var(--line); color:var(--dim); cursor:default; }
details { margin-top:30px; border-top:1px solid var(--line); } summary { cursor:pointer; font-weight:700; padding:14px 0; }
#curve { width:100%; height:230px; display:block; margin-top:14px; } #curve text { fill:var(--dim); font-size:11.5px; }
.ride { display:grid; grid-template-columns:86px 1fr; padding:14px 0; border-bottom:1px solid var(--line); }
.ride > b { font-size:22px; line-height:1.15; } .ride p { margin:0; } .ride .note { margin-top:2px; }
#reset, #del { margin-top:26px; }
#bar, #msg { position:fixed; left:0; right:0; bottom:0; display:none; }
#bar { background:var(--card); border-top:2px solid var(--line); padding-bottom:env(safe-area-inset-bottom, 0); }
#bar.on, #msg.on { display:block; }
#bar div { max-width:600px; margin:0 auto; padding:9px 20px; display:flex; align-items:center; gap:10px; }
#undo { background:var(--bg); } #bar span { flex:1; font-size:13px; line-height:1.3; }
#msg { bottom:78px; z-index:3; width:calc(100% - 32px); max-width:560px; margin:0 auto; padding:12px 16px; border-radius:7px; background:var(--ok); color:#000; font-weight:700; } #msg.bad { background:var(--bad); }
#ask { position:fixed; inset:0; z-index:4; display:none; align-items:center; justify-content:center; padding:20px; background:rgba(0,0,0,.75); } #ask.on { display:flex; }
#ask > div { width:100%; max-width:380px; padding:18px; background:var(--card); border:2px solid var(--line); border-radius:12px; } #ask p { margin:0 0 18px; }
#ask .pair { margin:0; } #ask .btn { flex:1; } #askNo { background:var(--bg); }
footer { text-align:center; color:var(--dim); font-size:13px; padding:34px 20px 0; } .space { height:78px; }
</style>
</head>
<body class="home">
<div class="plate">
<h1>RiiWynch</h1>
<div class="stick"><div class="display"><div>
  <div class="line"><span id="hProfile">-</span><span class="power"><svg class="icon" viewBox="0 0 30 20" aria-hidden="true"></svg><span id="hBattery">-</span></span></div>
  <b id="state">...</b><p id="stateText">Connecting</p>
</div></div></div>
<nav>
  <button data-tab="home">Home</button><button data-tab="profiles">Profiles</button><button data-tab="engine">Engine</button><button data-tab="remote">Remote</button><button data-tab="stats">Stats</button><button data-tab="wifi">Wi-Fi</button>
</nav>
<main>

<section id="home">
  <div class="row" style="border:0"><span>Set speed</span><span class="v large" id="hSpeed">-</span></div>
  <div class="gauge"><i id="speedBar"></i></div>
  <div class="ticks"><span>0</span><span style="left:25%">25</span><span style="left:50%">50</span><span style="left:75%">75</span><span>100 %</span></div>
  <p class="alarm" id="speedWarn" hidden>The set speed is 0 %. After the start, the throttle goes down to 0 %. Set it with Up / Down or on the remote.</p>
  <div class="row"><span>Signal</span><span class="signal"><svg class="icon" viewBox="0 0 30 20" aria-hidden="true"></svg><span class="v" id="hSignal">-</span></span></div>
  <h2>Last ride</h2><div id="lastRide">No rides yet</div>
</section>

<section id="profiles">
  <select id="select" aria-label="Profile"></select>
  <svg id="curve" role="img" aria-label="Throttle during the start"></svg>
  <div id="ramp"><h2>Start ramp</h2>
    <div class="stages">
      <span></span><span class="h">Throttle</span><span class="h">Time</span>
      <span>Stage 1</span><span class="u"><input name="stage1Speed" aria-label="Stage 1 throttle"><i>%</i></span><span class="u"><input name="stage1Duration" aria-label="Stage 1 time"><i>s</i></span>
      <span>Stage 2</span><span class="u"><input name="stage2Speed" aria-label="Stage 2 throttle"><i>%</i></span><span class="u"><input name="stage2Duration" aria-label="Stage 2 time"><i>s</i></span>
      <span>To set speed</span><span></span><span class="u"><input name="stage3Duration" aria-label="Time to set speed"><i>s</i></span>
    </div>
  </div>
  <p id="noRamp">MANUAL has no start ramp. It goes straight to the set speed after the starter.</p>
  <details><summary>New profile</summary>
    <div class="pair"><input id="newName" maxlength="8" autocomplete="off" placeholder="Name" aria-label="Name"><button class="btn" id="add">Add</button></div>
    <p class="note">Up to 8 letters or numbers, up to 6 own profiles. It starts as a copy of the selected one.</p>
  </details>
  <button class="btn red" id="del">Delete this profile</button>
</section>

<section id="engine">
  <h2>Start and stop</h2>
  <label class="f"><span>Starter time</span><span class="u"><input name="starterRelayTime"><i>s</i></span></label>
  <label class="f"><span>Stop cooldown</span><span class="u"><input name="stopCooldownDuration"><i>s</i></span></label>
  <p class="note">During the cooldown the engine stop stays active and no start is possible, so it must be long enough to bring the engine to a halt.</p>
  <h2>Servo angles</h2>
  <label class="f"><span>Gas idle</span><span class="u"><input name="gasIdleAngle"><i>&deg;</i></span></label>
  <label class="f"><span>Gas maximum</span><span class="u"><input name="gasMaxAngle"><i>&deg;</i></span></label>
  <label class="f"><span>Choke</span><span class="u"><input name="chokeAngle"><i>&deg;</i></span></label>
  <label class="f"><span>Brake</span><span class="u"><input name="brakeAngle"><i>&deg;</i></span></label>
  <p class="note">Everything on this page applies to all profiles.</p>
</section>

<section id="remote">
  <h2>Hands-free</h2>
  <label class="f"><span>Stop delay</span><span class="u"><input name="remoteStopDelayMs"><i>s</i></span></label>
  <p class="note">How long the engine keeps running after both buttons are released. The rider switches it on for one ride by holding both buttons.</p>
  <h2>Connection</h2>
  <div class="row"><span>Remote</span><span class="v" id="rLink">-</span></div>
  <div class="row"><span>Battery</span><span class="v" id="rBattery">-</span></div>
  <div class="row"><span>Signal</span><span class="v" id="rSignal">-</span></div>
  <h2>Pairing</h2>
  <div class="row"><span>Status</span><span class="v" id="rPair">-</span></div>
  <p class="note">Press the button, then switch on the new remote while holding both of its buttons. You have 60 seconds. The old remote stops working once the new one is paired.</p>
  <button class="btn" id="pair">Pair new remote</button>
  <details><summary>Radio details</summary><div id="radio"></div></details>
</section>

<section id="stats">
  <div class="row"><span>Starts</span><span class="v large" id="sStarts">-</span></div>
  <div class="row"><span>Running time</span><span class="v large" id="sRuntime">-</span></div>
  <h2>Last rides</h2><div id="rides">No rides yet</div>
  <button class="btn red" id="reset">Reset stats and rides</button>
</section>

<section id="wifi">
  <p class="alarm" id="wifiWarn" hidden>The default password is still in use. Anyone nearby can change your settings.</p>
  <h2>Change the password</h2>
  <p>For the network RiiWynch. You then have to reconnect.</p>
  <input class="wide" id="pass1" type="password" maxlength="63" autocomplete="new-password" placeholder="New password" aria-label="New password">
  <input class="wide" id="pass2" type="password" maxlength="63" autocomplete="new-password" placeholder="Repeat password" aria-label="Repeat password">
  <p class="note">8 to 63 characters, no umlauts.</p>
  <button class="btn main" id="wifiSave">Change password</button>
  <h2>Forgotten?</h2>
  <p>Hold Up + Down on the main unit while switching it on, for 3 seconds. The default password is then valid again.</p>
</section>
</main>
<footer>Mit <span style="color:var(--pink)">&#10084;&#xFE0E;</span> vom Silvan und Fabio</footer>
</div>
<div class="space"></div>
<div id="msg" role="status"></div>
<div id="ask" role="alertdialog" aria-modal="true" aria-labelledby="askText"><div><p id="askText"></p><div class="pair"><button class="btn" id="askNo">Cancel</button><button class="btn red" id="askYes"></button></div></div></div>
<div id="bar"><div><span id="barText"></span><button class="btn" id="undo">Undo</button><button class="btn main" id="save">Save</button></div></div>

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
    const [min, max] = LIMITS[wrong.name], name = wrong.ariaLabel || wrong.closest('label').firstElementChild.textContent;
    problem = name + ': ' + show(wrong.name, min) + ' to ' + show(wrong.name, max) + ' ' + wrong.nextElementSibling.textContent;
  } else if (tab === 'engine') {
    const [idle, max] = ['gasIdleAngle', 'gasMaxAngle'].map(n => inputs.find(i => i.name === n));
    if (read(max) < read(idle)) problem = 'Gas maximum must not be below gas idle';
  }
  if (running) problem = 'Engine running, no changes possible';
  $('bar').className = changed.length || problem && inputs.length ? 'on' : '';
  $('barText').textContent = problem || (changed.length ? changed.length + (changed.length > 1 ? ' unsaved changes' : ' unsaved change') : '');
  $('barText').className = problem ? 'bad' : '';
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
  $('radio').innerHTML = data.radio.map(r => '<div class="row"><span>' + r[0] + '</span><span class="v">' + r[1] + '</span></div>').join('') +
    '<div class="row"><span>Received / sent</span><span class="v" id="rCount">-</span></div><div class="row"><span>Errors received / sent</span><span class="v" id="rErrors">-</span></div>';
  update();
}
const ask = (text, yes) => new Promise(done => { // Own box, because the sign-in window of a phone may not show confirm()
  const before = document.activeElement, close = answer => { $('ask').className = ''; before.focus(); done(answer); };
  $('askText').textContent = text;
  $('askYes').textContent = yes;
  $('askYes').onclick = () => close(true);
  $('askNo').onclick = () => close(false);
  $('ask').onkeydown = e => { if (e.key === 'Escape') close(false); };
  $('ask').className = 'on';
  $('askNo').focus();
});
const mayLeave = async () => !changes().length || ask('Discard the unsaved changes?', 'Discard');

async function open(name) {
  if (name !== tab && !await mayLeave()) return;
  if (settings) fill(settings);
  $('msg').className = '';
  tab = $(name) && $(name).tagName === 'SECTION' ? name : 'home';
  for (const s of document.querySelectorAll('section')) s.classList.toggle('on', s.id === tab);
  for (const b of document.querySelectorAll('nav button')) b.classList.toggle('on', b.dataset.tab === tab);
  document.body.classList.toggle('home', tab === 'home');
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
  const width = $('curve').clientWidth || 340, X0 = 44, X1 = width - 4, Y0 = 200, Y1 = 28;
  const x = ms => X0 + ms / end * (X1 - X0), y = pct => Y0 - pct / 100 * (Y0 - Y1);
  const line = points.map(p => x(p[0]).toFixed(1) + ' ' + y(p[1]).toFixed(1)).join('L');
  const text = (tx, ty, anchor, value) => '<text x="' + tx + '" y="' + ty + '" text-anchor="' + anchor + '">' + value + '</text>';
  let svg = '';
  for (const pct of [0, 50, 100]) svg += '<path d="M' + X0 + ' ' + y(pct) + 'H' + X1 + '" stroke="var(--line)"/>' + text(X0 - 6, y(pct) + 5, 'end', pct + ' %');
  svg += '<path fill="var(--cyan)" opacity=".14" d="M' + X0 + ' ' + Y0 + 'L' + line + 'V' + Y0 + 'Z"/>' +
    '<path fill="var(--pink)" opacity=".4" d="M' + x(wait) + ' ' + Y1 + 'H' + x(wait + starter) + 'V' + Y0 + 'H' + x(wait) + 'Z"/>' +
    text(x(wait), 18, 'start', 'Starter') + text(X1, 18, 'end', 'Set speed ' + speed + ' %');
  let last = -100;
  for (const p of points.slice(0, -1)) {
    if (x(p[0]) - last < 46) continue; // No overlapping times
    last = x(p[0]);
    svg += text(last, Y0 + 21, 'middle', (p[0] / 1000).toFixed(1) + ' s');
  }
  $('curve').innerHTML = svg + '<path fill="none" stroke="var(--cyan)" stroke-width="4" stroke-linejoin="round" d="M' + line + '"/>';
}

// The same symbols and levels as on the displays (UI.cpp)
const level = (value, levels) => levels.filter(l => value >= l).length;
const box = (x, y, w, h, on) => '<rect x="' + x + '" y="' + y + '" width="' + w + '" height="' + h + '" fill="' + (on ? 'currentColor' : 'var(--line)') + '"/>';
const signalIcon = d => [0, 1, 2, 3].map(i => box(7 * i, 14 - 4.5 * i, 5, 6 + 4.5 * i, d.connected && i < level(d.rssi === null ? -999 : d.rssi, [-113, -105, -95, -80]))).join('');
const batteryIcon = d => '<path fill="none" stroke="currentColor" stroke-width="2" d="M1 3h24v14H1z"/>' + box(26, 7, 3, 6, true) +
  [0, 1, 2, 3].map(i => i < level(d.batteryMv, [3500, 3700, 3850, 4000]) ? box(4 + 5 * i, 6, 3.5, 8, true) : '').join('');

const volts = mv => (mv / 1000).toFixed(2) + ' V';
function setText(id, text, className) { $(id).textContent = text; $(id).className = className || ''; }
function showState(state, text) {
  $('state').textContent = state;
  $('stateText').textContent = text;
  document.body.classList.remove('READY', 'STOP', 'WAIT', 'RUN', 'OFFLINE');
  document.body.classList.add(state);
}
function showLive(d) {
  if (running !== (d.state === 'RUN')) { // A ride has started or ended
    running = !running;
    update();
    loadStats();
  }
  showState(d.state, { READY: 'A start will be accepted', STOP: 'Stop is pressed or the engine is being stopped',
                       WAIT: 'Cooldown, no start possible yet', RUN: 'The engine is running' }[d.state]);
  const icons = document.querySelectorAll('.icon');
  icons[0].innerHTML = batteryIcon(d);
  icons[1].innerHTML = signalIcon(d);
  setText('hProfile', d.profileName);
  setText('hSpeed', d.setSpeed + ' %', 'v large' + (d.setSpeed ? '' : ' warn'));
  $('speedBar').style.width = d.setSpeed + '%';
  $('speedWarn').hidden = d.setSpeed > 0;
  const low = d.batteryMv > 0 && d.batteryMv < 3500;
  const battery = d.batteryMv ? volts(d.batteryMv) + (low ? ' LOW' : '') : '-';
  setText('hBattery', battery, low ? 'bad' : '');
  setText('rBattery', battery, low ? 'v bad' : 'v');
  for (const id of ['hSignal', 'rSignal']) setText(id, d.connected ? (d.rssi === null ? '-' : d.rssi + ' dBm') : 'No remote', d.connected ? 'v' : 'v dim');
  setText('rLink', d.connected ? 'Connected' : 'Not connected', d.connected ? 'v ok' : 'v bad');
  setText('rPair', d.pairingOpen ? 'Waiting for remote' : d.paired ? 'Paired' : 'Not paired', d.pairingOpen ? 'v warn' : d.paired ? 'v ok' : 'v bad');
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
      showState('OFFLINE', 'No answer. Check the Wi-Fi connection.');
    }
  }
  setTimeout(poll, 1000);
}

const time = s => Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0');
const rideHtml = r => '<div class="ride"><b>' + (r.seconds === null ? '-' : time(r.seconds)) + '</b><div><p>' + r.mode + ' <span class="dim">no. ' + r.number + '</span></p>' +
  '<p class="' + (r.normal ? '' : 'bad') + '">' + r.end + '</p><p class="note">Started ' + (r.remote ? 'with the remote' : 'at the main unit') +
  (r.rssi ? '<br>Weakest signal ' + r.rssi + ' dBm' : '') + (r.batteryMv ? '<br>Remote battery ' + volts(r.batteryMv) : '') + '</p></div></div>';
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
  if (!await mayLeave()) { $('select').value = settings.profile; return; }
  await profileAction('select', { id }, 'Profile selected');
});
$('add').onclick = act(async () => {
  if (!await mayLeave()) return;
  await profileAction('add', { name: $('newName').value }, 'Profile added');
  $('newName').value = '';
});
$('del').onclick = act(async () => {
  const name = $('select').selectedOptions[0].text;
  if (await ask('Delete the profile ' + name + '?', 'Delete')) await profileAction('delete', { id: settings.profile }, name + ' deleted');
});
$('pair').onclick = act(async () => { await request('/pair', { start: 1 }); message('Pairing is open for 60 seconds'); });
$('reset').onclick = act(async () => {
  if (!await ask('Delete all rides and set starts and running time to zero? This cannot be undone.', 'Delete')) return;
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
addEventListener('resize', () => { if (tab === 'profiles') drawCurve(); });
addEventListener('beforeunload', e => { if (changes().length) e.preventDefault(); });
open(location.hash.slice(1) || 'home');
poll();
</script>
</body>
</html>
)rawliteral";

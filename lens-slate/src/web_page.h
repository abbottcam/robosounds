#pragma once
// The edit page served to your phone in edit mode.
// Plain HTML/CSS/JS with no external files (the board has no internet).

static const char WEB_PAGE[] PROGMEM = R"rawliteral(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>Lens Slate</title>
<style>
  :root { --bg:#f4f4f2; --card:#fff; --ink:#111; --muted:#777; --line:#ddd; --accent:#111; }
  @media (prefers-color-scheme: dark) {
    :root { --bg:#111; --card:#1c1c1c; --ink:#f2f2f2; --muted:#999; --line:#333; --accent:#f2f2f2; }
  }
  * { box-sizing:border-box; }
  body { margin:0; font:16px -apple-system, system-ui, sans-serif; background:var(--bg); color:var(--ink);
         padding:16px 16px 110px; }
  h1 { font-size:22px; margin:4px 0 16px; letter-spacing:.04em; }
  h2 { font-size:13px; letter-spacing:.12em; color:var(--muted); margin:0 0 10px; font-weight:600; }
  .card { background:var(--card); border-radius:14px; padding:14px; margin-bottom:16px; }
  input, textarea { width:100%; font:inherit; color:var(--ink); background:transparent;
                    border:1px solid var(--line); border-radius:8px; padding:9px 8px; min-width:0; }
  textarea { min-height:180px; resize:vertical; }
  .row { display:grid; gap:6px; align-items:center; margin-bottom:6px; }
  .lens { grid-template-columns: 1.2fr 1fr 1.2fr 1fr 34px; }
  .chk { display:flex; gap:8px; align-items:center; margin-top:12px; color:var(--muted); font-size:15px; }
  .chk input { width:auto; }
  .sel { display:block; margin:14px 0 6px; color:var(--muted); font-size:15px; }
  select { width:100%; font:inherit; color:var(--ink); background:transparent;
           border:1px solid var(--line); border-radius:8px; padding:9px 8px; }
  .crew { grid-template-columns: 1fr 1.5fr 1.5fr 34px; }
  .cast { grid-template-columns: .6fr 1.5fr 1.8fr 34px; }
  .gap { display:flex; align-items:center; gap:8px; margin:4px 0 10px; color:var(--muted); font-size:13px; }
  .gap::before, .gap::after { content:""; flex:1; border-top:2px dashed var(--line); }
  .two { display:flex; gap:8px; }
  .hdr { font-size:12px; color:var(--muted); margin-bottom:4px; }
  .x { border:0; background:transparent; color:var(--muted); font-size:22px; width:34px; height:38px; padding:0; }
  .add { border:1px dashed var(--line); background:transparent; color:var(--ink); border-radius:8px;
         width:100%; padding:10px; font:inherit; margin-top:4px; }
  .add:disabled { opacity:.4; }
  .filebtn { display:block; text-align:center; cursor:pointer; }
  #dbBox summary { list-style:none; text-align:center; cursor:pointer; }
  #dbBox summary::-webkit-details-marker { display:none; }
  .db { display:grid; gap:8px; margin-top:8px; }
  #dbList { max-height:320px; overflow:auto; border:1px solid var(--line); border-radius:8px; padding:4px 8px; }
  .dbrow { display:flex; gap:8px; align-items:flex-start; padding:6px 0; border-bottom:1px solid var(--line); font-size:14px; }
  .dbrow:last-child { border-bottom:0; }
  .dbrow input { width:auto; margin-top:2px; }
  .tip a { color:inherit; }
  .tip.note { color:var(--ink); }
  .count { float:right; font-weight:400; }
  .bar { position:fixed; left:0; right:0; bottom:0; padding:12px 16px calc(12px + env(safe-area-inset-bottom));
         background:var(--bg); border-top:1px solid var(--line); display:flex; gap:12px; align-items:center; }
  .save { flex:1; background:var(--accent); color:var(--bg); border:0; border-radius:12px; padding:14px;
          font:600 17px -apple-system, system-ui, sans-serif; }
  #status { font-size:14px; color:var(--muted); min-width:90px; }
  .tip { font-size:13px; color:var(--muted); margin:6px 0 0; }
  .f { display:block; font-size:12px; color:var(--muted); }
  .f input { margin-top:3px; }
  .g2 { display:grid; grid-template-columns:1fr 1fr; gap:8px; margin-bottom:8px; }
  .g3 { display:grid; grid-template-columns:1fr 1fr 1fr; gap:8px; margin-bottom:8px; }
  .take { display:flex; gap:4px; margin-top:3px; }
  .take input { text-align:center; padding-left:2px; padding-right:2px; }
  .take #sTake { font-size:20px; font-weight:600; }
  .take #sDate { text-align:left; padding-left:8px; }
  .take button { min-width:64px; font-size:22px !important; }
  .take button, .today { border:1px solid var(--line); background:transparent; color:var(--ink);
         border-radius:8px; font:inherit; min-width:36px; }
  .take .today { margin-top:0; padding:0 14px; font-size:16px !important; min-width:0; }
  .seg { display:flex; border:1px solid var(--line); border-radius:8px; overflow:hidden; margin-top:3px; }
  .seg button { flex:1; border:0; background:transparent; color:var(--ink); font:600 14px -apple-system, system-ui, sans-serif;
         padding:10px 4px; }
  .seg button + button { border-left:1px solid var(--line); }
  .seg.off { visibility:hidden; }
  .seg button.on { background:var(--accent); color:var(--bg); }
  #slateFields[hidden] { display:none; }
</style>
</head>
<body>
<h1>LENS SLATE</h1>

<div class="card">
  <h2>LENS SET NAME</h2>
  <input id="set" maxlength="40" placeholder="Zero Optiks Leica R">
  <label class="chk"><input type="checkbox" id="flip"> Flip screen upside down</label>
  <label class="chk"><input type="checkbox" id="invert"> White text on black</label>
  <div id="tapBox" hidden>
    <label class="sel" for="tap">Tap the screen to change page</label>
    <select id="tap">
      <option value="off">Off (button only, battery lasts months)</option>
      <option value="single">Single tap</option>
      <option value="double">Double tap (fewer accidental flips)</option>
    </select>
    <p class="tip">With tapping on, the touch chip stays awake: expect roughly 2&ndash;3 weeks per charge.</p>
  </div>
</div>

<div class="card">
  <h2>LENSES <span class="count" id="lensCount"></span></h2>
  <div class="row lens hdr"><span>Lens</span><span>T/S</span><span>C/F</span><span>&Oslash;</span><span></span></div>
  <div id="lenses"></div>
  <button class="add" id="addLens">+ Add lens</button>
  <button class="add" id="copyDia" type="button">Use the first &Oslash; for every lens</button>
  <div class="two">
    <label class="add filebtn">Load ARRI lens files<input type="file" id="tabReplace" multiple hidden></label>
    <label class="add filebtn">Add lens files<input type="file" id="tabAdd" multiple hidden></label>
  </div>
  <p class="tip" id="tabMsg">Lens files (.tab) from a Hi-5 or WCU-4 fill in each lens, its close focus and, if the
  iris is mapped, its T-stop.
  &ldquo;Load&rdquo; replaces the list; &ldquo;Add&rdquo; keeps it.</p>
  <details id="dbBox">
    <summary class="add">Pick from the lens database</summary>
    <div class="db">
      <input id="dbSearch" placeholder="Search: brand, series or focal length" autocapitalize="off">
      <select id="dbSeries"><option value="">All series</option></select>
      <label class="chk"><input type="checkbox" id="dbMetric"> Close focus in metres</label>
      <div id="dbList"></div>
      <div class="two">
        <button class="add" id="dbTickAll" type="button">Tick all shown</button>
        <button class="add" id="dbAdd" type="button">Add ticked</button>
      </div>
      <button class="add" id="dbReplace" type="button">Replace the list with ticked</button>
      <button class="add" id="myRemove" type="button" hidden>Remove ticked from My lenses</button>
      <p class="tip" id="dbMsg"></p>
      <p class="tip">Lens data from <a href="https://github.com/Trunk-Studio-Production/camtag">CamTag</a>
      by Trunk Studio Production (GPL-3.0), taken from the lens makers&rsquo; data sheets.</p>
    </div>
  </details>
  <button class="add" id="mySave" type="button">Save this list to My lenses</button>
  <p class="tip" id="myMsg">My lenses is your own lens library on the slate: lenses from ARRI lens files go
  there by themselves, and this button saves the list as it is now, typed T-stops and &Oslash; included.</p>
  <p class="tip">If every lens has the same &Oslash; it's shown once, in one tall cell like a printed card.
  Leave &Oslash; empty to hide that column. Type 1/4, 1/2 or 3/4 and it becomes &frac14; &frac12; &frac34;.</p>
</div>

<div class="card">
  <h2>CAST <span class="count" id="castCount"></span></h2>
  <div class="row cast hdr"><span>ID</span><span>Character</span><span>Cast</span><span></span></div>
  <div id="cast"></div>
  <div class="two">
    <button class="add" id="addCast">+ Add actor</button>
    <button class="add" id="addGap">+ Add gap</button>
  </div>
  <p class="tip">A gap splits the list into groups, e.g. who's in which car.</p>
</div>

<div class="card">
  <h2>CREW <span class="count" id="crewCount"></span></h2>
  <div class="row crew hdr"><span>Role</span><span>Name</span><span>Phone</span><span></span></div>
  <div id="crew"></div>
  <button class="add" id="addCrew">+ Add crew member</button>
</div>

<div class="card">
  <h2>NOTES</h2>
  <textarea id="notes" maxlength="1500" placeholder="Anything you want on set..."></textarea>
</div>

<div class="card">
  <h2>INSERT SLATE</h2>
  <label class="chk" style="margin-top:0"><input type="checkbox" id="slatePage"> Show the slate page</label>
  <div id="slateFields">
    <label class="f" style="margin-top:12px">Production<input id="sProduction" maxlength="40"></label>
    <div class="g2" style="margin-top:8px">
      <label class="f">Roll<input id="sRoll" maxlength="8" placeholder="A001"></label>
      <label class="f">Scene<input id="sScene" maxlength="8" placeholder="42B"></label>
    </div>
    <div class="f" style="margin-bottom:8px">Take<div class="take">
      <button type="button" id="takeDown">&minus;</button>
      <input id="sTake" type="number" inputmode="numeric" min="1" max="999" value="1">
      <button type="button" id="takeUp">+</button></div></div>
    <div class="g2">
      <label class="f">Director<input id="sDirector" maxlength="32"></label>
      <label class="f">DOP<input id="sDop" maxlength="32"></label>
    </div>
    <div class="g2">
      <label class="f">Camera<input id="sCam" maxlength="3" placeholder="A" style="text-transform:uppercase"></label>
      <label class="f">FPS<input id="sFps" maxlength="8" placeholder="25"></label>
    </div>
    <div class="f" style="margin-bottom:8px">Date<div class="take"><input id="sDate" maxlength="16">
      <button type="button" class="today" id="sToday">Today</button></div></div>
    <div class="f" style="margin-bottom:4px">Show on the slate</div>
    <div style="display:flex;flex-wrap:wrap;gap:6px 18px;margin-bottom:8px">
      <label class="chk" style="margin-top:0;font-size:14px"><input type="checkbox" class="segShow" data-key="intExt"> INT/EXT</label>
      <label class="chk" style="margin-top:0;font-size:14px"><input type="checkbox" class="segShow" data-key="dayNight"> DAY/NIGHT</label>
      <label class="chk" style="margin-top:0;font-size:14px"><input type="checkbox" class="segShow" data-key="sound"> SYNC/MOS</label>
      <label class="chk" style="margin-top:0;font-size:14px"><input type="checkbox" id="showFps"> FPS</label>
    </div>
    <div class="g3">
      <div class="f"><div class="seg" data-key="intExt"><button type="button">INT</button><button type="button">EXT</button></div></div>
      <div class="f"><div class="seg" data-key="dayNight"><button type="button">DAY</button><button type="button">NIGHT</button></div></div>
      <div class="f"><div class="seg" data-key="sound"><button type="button">SYNC</button><button type="button">MOS</button></div></div>
    </div>
    <p class="tip">On the slate, hold the button for 1 second for the next take (a short press still changes page).
      Changing the scene here starts the takes again at 1.</p>
  </div>
</div>

<div class="bar">
  <span id="status">Loading...</span>
  <button class="save" id="save">Save to slate</button>
</div>

<script>
const MAX_LENSES = 12, MAX_CREW = 10, MAX_CAST = 14;
const $ = id => document.getElementById(id);

// The screen font has plain ASCII plus Latin-1 (so ¼ ½ ¾ Ø é etc. work).
// iPhones type curly quotes, so turn those back into feet/inch marks.
function clean(s) {
  return (s || '')
    .replace(/[‘’′]/g, "'").replace(/[“”″]/g, '"')
    .replace(/[–—]/g, '-').replace(/…/g, '...')
    .replace(/[^\x20-\x7E\n -ÿ]/g, '');
}
function fractions(s) {
  return s.replace(/(^|[^\d])1\/4/g, '$1¼').replace(/(^|[^\d])1\/2/g, '$1½')
          .replace(/(^|[^\d])3\/4/g, '$1¾');
}

function field(value, max, placeholder, mode) {
  const i = document.createElement('input');
  i.value = value || ''; i.maxLength = max; i.placeholder = placeholder || '';
  if (mode) i.inputMode = mode;
  i.autocapitalize = 'off';
  return i;
}

function removeBtn(row) {
  const b = document.createElement('button');
  b.className = 'x'; b.textContent = '×'; b.type = 'button';
  b.onclick = () => { row.remove(); refreshCounts(); };
  return b;
}

function addLens(l = {}) {
  const r = document.createElement('div'); r.className = 'row lens';
  r.append(field(l.f, 12, '35mm'), field(l.t, 8, 'T1.8'),
           field(l.cf, 14, "1' 8\""), field(l.d, 10, '95mm'), removeBtn(r));
  // where the row came from (lens file or database), used by My lenses
  if (l.name) r.dataset.name = l.name;
  if (l.serial) r.dataset.serial = l.serial;
  if (l.maker) r.dataset.maker = l.maker;
  $('lenses').append(r); refreshCounts();
}

function addCrew(c = {}) {
  const r = document.createElement('div'); r.className = 'row crew';
  const phone = field(c.phone, 24, '+00 000', 'tel'); phone.autocapitalize = 'off';
  const name = field(c.name, 40, 'Name'); name.autocapitalize = 'words';
  r.append(field(c.role, 16, '1st AC'), name, phone, removeBtn(r));
  $('crew').append(r); refreshCounts();
}

function addCast(c = {}) {
  const r = document.createElement('div');
  if (c.gap) {
    r.className = 'gap'; r.dataset.gap = '1';
    const label = document.createElement('span'); label.textContent = 'gap';
    r.append(label, removeBtn(r));
  } else {
    r.className = 'row cast';
    const actor = field(c.actor, 40, 'Actor name'); actor.autocapitalize = 'words';
    const ch = field(c.character, 24, 'CHARACTER'); ch.autocapitalize = 'characters';
    r.append(field(c.id, 4, '1'), ch, actor, removeBtn(r));
  }
  $('cast').append(r); refreshCounts();
}

function refreshCounts() {
  const nl = $('lenses').children.length, nc = $('crew').children.length;
  $('lensCount').textContent = nl + ' / ' + MAX_LENSES;
  $('crewCount').textContent = nc + ' / ' + MAX_CREW;
  $('addLens').disabled = nl >= MAX_LENSES;
  $('addCrew').disabled = nc >= MAX_CREW;
  const na = $('cast').children.length;
  $('castCount').textContent = na + ' / ' + MAX_CAST;
  $('addCast').disabled = $('addGap').disabled = na >= MAX_CAST;
}

function collect() {
  const vals = r => [...r.querySelectorAll('input')].map(i => clean(i.value).trim());
  return {
    set: clean($('set').value).trim(),
    flip: $('flip').checked,
    invert: $('invert').checked,
    tap: $('tap').value,
    lenses: [...$('lenses').children].map(vals)
      .filter(v => v[0]).map(([f, t, cf, d]) => ({ f, t, cf: fractions(cf), d })),
    cast: [...$('cast').children].map(r => {
      if (r.dataset.gap) return { gap: true };
      const [id, character, actor] = vals(r);
      return (id || character || actor) ? { id, character, actor } : null;
    }).filter(Boolean),
    crew: [...$('crew').children].map(vals)
      .filter(v => v[0] || v[1]).map(([role, name, phone]) => ({ role, name, phone })),
    notes: clean($('notes').value).replace(/\r/g, '').trim(),
    slatePage: $('slatePage').checked,
    slate: collectSlate(),
  };
}

// --- Insert slate ---
const SLATE_FIELDS = { production: 'sProduction', roll: 'sRoll', scene: 'sScene', director: 'sDirector',
                       dop: 'sDop', cam: 'sCam', fps: 'sFps', date: 'sDate' };
function todayText() {
  return new Date().toLocaleDateString('en-GB', { day: 'numeric', month: 'short', year: 'numeric' });
}
const SEG_SHOW = { intExt: 'showIntExt', dayNight: 'showDayNight', sound: 'showSound' };
function showSegs() {
  $('sFps').closest('label').style.visibility = $('showFps').checked ? '' : 'hidden';
  document.querySelectorAll('.segShow').forEach(c =>
    document.querySelector('.seg[data-key=' + c.dataset.key + ']').classList.toggle('off', !c.checked));
}
document.querySelectorAll('.segShow').forEach(c => c.onchange = showSegs);
$('showFps').onchange = showSegs;
function setTake(n) { $('sTake').value = Math.min(999, Math.max(1, parseInt(n, 10) || 1)); }
function collectSlate() {
  const o = {};
  for (const [k, id] of Object.entries(SLATE_FIELDS)) o[k] = clean($(id).value).trim();
  o.cam = o.cam.toUpperCase();
  o.take = Math.min(999, Math.max(1, parseInt($('sTake').value, 10) || 1));
  document.querySelectorAll('.seg').forEach(seg => {
    const on = seg.querySelector('button.on');
    o[seg.dataset.key] = on ? on.textContent : '';
  });
  document.querySelectorAll('.segShow').forEach(c => o[SEG_SHOW[c.dataset.key]] = c.checked);
  o.showFps = $('showFps').checked;
  return o;
}
function fillSlate(s) {
  s = s || {};
  for (const [k, id] of Object.entries(SLATE_FIELDS)) $(id).value = s[k] || '';
  setTake(s.take || 1);
  document.querySelectorAll('.seg').forEach(seg => seg.querySelectorAll('button').forEach(b =>
    b.classList.toggle('on', b.textContent === s[seg.dataset.key])));
  document.querySelectorAll('.segShow').forEach(c => c.checked = s[SEG_SHOW[c.dataset.key]] !== false);
  $('showFps').checked = s.showFps !== false;
  showSegs();
}
document.querySelectorAll('.seg button').forEach(b => b.onclick = () => {
  const was = b.classList.contains('on');
  b.parentNode.querySelectorAll('button').forEach(x => x.classList.remove('on'));
  if (!was) b.classList.add('on');  // tap the chosen one again to clear it
});
$('takeUp').onclick = () => setTake((parseInt($('sTake').value, 10) || 0) + 1);
$('takeDown').onclick = () => setTake((parseInt($('sTake').value, 10) || 2) - 1);
$('sScene').addEventListener('change', () => setTake(1));
$('sToday').onclick = () => { $('sDate').value = todayText(); };
$('slatePage').onchange = () => { $('slateFields').hidden = !$('slatePage').checked; };

$('addLens').onclick = () => addLens();
$('addCrew').onclick = () => addCrew();
$('addCast').onclick = () => addCast();
$('addGap').onclick = () => addCast({ gap: true });
// --- ARRI lens files (.tab) from a Hi-5 / WCU-4 ---------------------------
// Layout (worked out from Canon FD and Tribe7 files): focal length as a 16-bit
// number at byte 0x22; then 0x01 and three text fields (lens name, serial,
// maker); then one or more calibration tables. Each table has a 10-byte
// header (type, 0x0f, ...) and records as 4-bit codes: 'f' + record type
// (0 first, 9/7 after; a second 0 ends the table) + 4 digits of motor
// position + the scale mark. Marks: digits, 'a' = decimal point, 'b' = feet
// (digits after it are inches), 'd' = padding. Table type 2 is focus (the
// last mark is close focus), 3 is iris (the widest mark is the T-stop).
// Front diameter isn't in the files.
function parseLensFile(buf) {
  const d = new Uint8Array(buf);
  if (d.length < 0x30 || d[0] !== 0x0e || d[1] !== 0x5b) throw new Error('not an ARRI lens file');
  const focal = (d[0x22] << 8) | d[0x23];
  let i = 0x25;
  const text = [];
  for (let k = 0; k < 3; k++) {
    let s = '';
    while (i < d.length && d[i] !== 0) s += String.fromCharCode(d[i++]);
    text.push(s.trim());
    i++;
  }
  let close = null, tstop = null, tables = 0;
  for (; i + 13 <= d.length; i++) {
    const isTable = d[i] >= 1 && d[i] <= 8 && d[i + 1] === 0x0f && d[i + 10] === 0xf0 &&
                    d[i + 11] === 0 && d[i + 12] === d[i + 6];
    if (!isTable) continue;
    tables++;
    const type = d[i], nib = [];
    for (let k = i + 10; k < d.length; k++) nib.push(d[k] >> 4, d[k] & 15);
    let p = 0, first = true;
    const marks = [];
    while (p + 6 <= nib.length && nib[p] === 15) {
      const rt = nib[p + 1];
      if ((rt === 0 && !first) || (rt !== 0 && rt !== 7 && rt !== 9)) break;
      first = false;
      p += 6;
      const m = [];
      while (p < nib.length && nib[p] !== 15) m.push(nib[p++]);
      if (m.length && m[m.length - 1] === 13) m.pop();
      if (m.length) marks.push(m);
    }
    if (type === 2) {
      for (const m of marks) {
        const b = m.indexOf(11);
        if (b < 0 || m.some((n, j) => j !== b && n > 9)) continue;   // not feet/inches
        close = { ft: +(m.slice(0, b).join('') || 0), inch: +(m.slice(b + 1).join('') || 0) };
      }
    } else if (type === 3) {
      const stops = marks.filter(m => m.every(n => n <= 10))
        .map(m => parseFloat(m.map(n => n === 10 ? '.' : n).join(''))).filter(v => v > 0);
      if (stops.length) tstop = Math.min(...stops);
    }
    i += 12;
  }
  if (!tables) throw new Error('no calibration tables found');
  let name = text[0];
  if (text[1] && name.endsWith(' ' + text[1])) name = name.slice(0, -text[1].length - 1);
  return { name, serial: text[1], maker: text[2], focal, close, tstop };
}

function feetInches(m) {
  if (!m) return '';
  const total = m.ft * 12 + m.inch, ft = Math.floor(total / 12), inch = total % 12;
  if (!ft) return inch + '"';
  return ft + "'" + (inch ? ' ' + inch + '"' : '');
}

function lensRows() { return [...$('lenses').children]; }
function rowInputs(r) { return r.querySelectorAll('input'); }

async function importLensFiles(files, replace) {
  const read = [], failed = [];
  for (const f of files) {
    try { read.push(parseLensFile(await f.arrayBuffer())); }
    catch (e) { failed.push(f.name + ' (' + e.message + ')'); }
  }
  read.sort((a, b) => a.focal - b.focal);
  if (replace && read.length) $('lenses').innerHTML = '';
  let added = 0, updated = 0, skipped = 0;
  for (const l of read) {
    const f = l.focal + 'mm', cf = feetInches(l.close), t = l.tstop ? 'T' + l.tstop : '';
    const same = lensRows().find(r => parseFloat(rowInputs(r)[0].value) === l.focal);
    if (same) {
      const inp = rowInputs(same);
      if (!same.dataset.name) Object.assign(same.dataset, { name: l.name, serial: l.serial || '', maker: l.maker || '' });
      if (cf) inp[2].value = cf;
      if (t && !inp[1].value.trim()) inp[1].value = t;   // never overwrite a typed T-stop
      updated++;
      continue;
    }
    if (lensRows().length >= MAX_LENSES) { skipped++; continue; }
    addLens({ f, t, cf, d: '', name: l.name, serial: l.serial, maker: l.maker });
    added++;
  }
  // keep the list in focal-length order
  lensRows().sort((a, b) => (parseFloat(rowInputs(a)[0].value) || 1e9) - (parseFloat(rowInputs(b)[0].value) || 1e9))
    .forEach(r => $('lenses').append(r));
  // name the set after what the lenses have in common, e.g. "Canon FD"
  if (read.length && (replace || !$('set').value.trim())) {
    $('set').value = commonSetName(read);
  }
  refreshCounts();
  const parts = [];
  if (added) parts.push(`added ${added}`);
  if (updated) parts.push(`updated ${updated}`);
  if (skipped) parts.push(`${skipped} didn't fit (${MAX_LENSES} lenses max)`);
  const noIris = read.filter(l => !l.tstop).length;
  let msg = read.length ? `Read ${read.length} lens file${read.length > 1 ? 's' : ''}: ${parts.join(', ')}. ` +
    (noIris === read.length ? 'None has the iris mapped, so add the T-stops by hand. '
      : noIris ? `${noIris} ${noIris === 1 ? 'has' : 'have'} no iris mapping, so add ${noIris === 1 ? 'that T-stop' : 'those T-stops'} by hand. `
      : 'T-stops came from the iris mapping. ') +
    'Add \u00D8 if you use it.' : '';
  if (failed.length) msg += (msg ? ' ' : '') + 'Couldn’t read: ' + failed.join('; ') + '.';
  // keep them in My lenses on the slate, so the files aren't needed again
  if (read.length) {
    try {
      await loadMyLenses();
      read.forEach(l => upsertMy({ name: l.name, serial: l.serial, maker: l.maker, f: l.focal + 'mm',
                                   t: l.tstop ? 'T' + l.tstop : '', cf: feetInches(l.close), d: '' }));
      await saveMyLenses();
      msg += ' Saved to My lenses.';
    } catch (e) { msg += ' (Couldn’t save to My lenses: ' + e.message + ')'; }
  }
  $('tabMsg').textContent = msg;
  $('tabMsg').classList.add('note');
}

$('tabReplace').onchange = e => { importLensFiles([...e.target.files], true); e.target.value = ''; };
$('tabAdd').onchange = e => { importLensFiles([...e.target.files], false); e.target.value = ''; };

// --- Lens database (from CamTag) -------------------------------------------
// Served by the slate at /lensdb.json. Each lens: [series index, name, type,
// focal (or zoom min), zoom max or 0, T-stop, T-stop at long end or 0,
// "T" or "f", close focus in metres, front diameter in mm, squeeze].
let lensDb = null;
const DB_SHOWN = 80;

async function loadLensDb() {
  if (lensDb) return;
  $('dbList').textContent = 'Loading the lens database...';
  const r = await fetch('/lensdb.json');
  if (!r.ok) throw new Error('HTTP ' + r.status);
  lensDb = await r.json();
  const order = lensDb.series.map((s, i) => i)
    .sort((a, b) => (lensDb.series[a][0] + ' ' + lensDb.series[a][1]).localeCompare(lensDb.series[b][0] + ' ' + lensDb.series[b][1]));
  await loadMyLenses();
  const mine = document.createElement('option');
  mine.value = 'my';
  $('dbSeries').append(mine);
  refreshMyOption();
  for (const i of order) {
    const o = document.createElement('option');
    o.value = i; o.textContent = lensDb.series[i][0] + ' ' + lensDb.series[i][1];
    $('dbSeries').append(o);
  }
  renderLensDb();
}

function closeFocusText(m) {
  if (m == null) return '';
  if ($('dbMetric').checked) return (Math.round(m * 100) / 100) + 'm';
  const inches = Math.round(m * 39.37);
  return feetInches({ ft: 0, inch: inches });
}

function dbFields(l) {
  const [, , , focal, focalMax, t, tLong, stopType, mod, front, squeeze] = l;
  let f = (focalMax ? focal + '-' + focalMax : focal) + 'mm';
  if (squeeze) f += ' \u00D7' + squeeze;
  const stop = v => (stopType === 'f' ? 'f' : 'T') + v;
  return { f, t: stop(t) + (tLong ? '-' + tLong : ''), cf: closeFocusText(mod), d: front ? front + 'mm' : '' };
}

function dbMatches() {
  const sel = $('dbSeries').value, words = $('dbSearch').value.toLowerCase().split(/\s+/).filter(Boolean);
  return lensDb.lenses.filter(l => {
    if (sel !== '' && l[0] !== +sel) return false;
    const s = lensDb.series[l[0]];
    const hay = (s[0] + ' ' + s[1] + ' ' + s[2] + ' ' + l[1] + ' ' + l[3] + 'mm').toLowerCase();
    return words.every(w => hay.includes(w));
  }).sort((a, b) => a[0] - b[0] || a[3] - b[3]);
}

// --- My lenses: a lens library kept on the slate ---------------------------
// Lenses read from ARRI lens files are saved here automatically, and "Save
// this list" stores the list as it is (with typed T-stops and diameters).
// Each entry: { name, serial, maker, f, t, cf, d }.
let myLenses = null;
const MY_MAX = 150;

async function loadMyLenses() {
  if (myLenses) return;
  try {
    const r = await fetch('/mylenses');
    myLenses = r.ok ? ((await r.json()).lenses || []) : [];
  } catch (e) { myLenses = []; }
}

async function saveMyLenses() {
  const r = await fetch('/mylenses', { method: 'POST', headers: { 'Content-Type': 'application/json' },
                                       body: JSON.stringify({ lenses: myLenses }) });
  if (!r.ok) throw new Error((await r.text()) || 'HTTP ' + r.status);
  refreshMyOption();
}

const myKey = e => (e.name + '|' + (e.serial || '')).toLowerCase();

// Adds a lens, or updates the saved one with the same name and serial:
// values given replace the stored ones, empty ones leave them as they are.
function upsertMy(e) {
  const found = myLenses.find(m => myKey(m) === myKey(e));
  if (found) {
    for (const k of ['f', 't', 'cf', 'd', 'maker']) if (e[k]) found[k] = e[k];
    return true;
  }
  if (myLenses.length >= MY_MAX) return false;
  myLenses.push({ name: e.name, serial: e.serial || '', maker: e.maker || '',
                  f: e.f || '', t: e.t || '', cf: e.cf || '', d: e.d || '' });
  return true;
}

function refreshMyOption() {
  const o = $('dbSeries').querySelector('option[value="my"]');
  if (o && myLenses) o.textContent = `My lenses (${myLenses.length})`;
}

// The set name for some lenses: the words their names share ("Canon FD"),
// else their makers ("Canon / BW").
function commonSetName(items) {
  const words = items.map(i => (i.name || '').split(' '));
  const common = [];
  for (let k = 0; words.length > 1 && k < words[0].length && words.every(w => w[k] === words[0][k]); k++) common.push(words[0][k]);
  if (common.length) return common.join(' ');
  return [...new Set(items.map(i => i.maker).filter(Boolean))].join(' / ');
}

// What the picker currently lists, from the database or from My lenses.
let shownItems = [];
function pickerItems() {
  const sel = $('dbSeries').value, words = $('dbSearch').value.toLowerCase().split(/\s+/).filter(Boolean);
  if (sel === 'my') {
    return myLenses.map((m, i) => ({
      my: i, label: m.name + (m.serial ? ' (' + m.serial + ')' : ''),
      fields: { f: m.f, t: m.t, cf: m.cf, d: m.d, name: m.name, serial: m.serial, maker: m.maker },
      focal: parseFloat(m.f), zoom: /\d-\d/.test(m.f), name: m.name, maker: m.maker, series: null,
    })).filter(it => words.every(w => (it.label + ' ' + it.fields.f + ' ' + (it.maker || '')).toLowerCase().includes(w)))
      .sort((a, b) => a.name.localeCompare(b.name) || a.focal - b.focal);
  }
  return dbMatches().map(l => {
    const s = lensDb.series[l[0]];
    return { label: l[1], fields: { ...dbFields(l), name: l[1], maker: s[0] }, focal: l[3], zoom: !!l[4],
             name: l[1], maker: s[0], series: s[0] + ' ' + s[1] };
  });
}

function renderLensDb() {
  if (!lensDb) return;
  const list = $('dbList'), mine = $('dbSeries').value === 'my';
  $('myRemove').hidden = !mine;
  shownItems = pickerItems();
  list.innerHTML = '';
  if (!shownItems.length) {
    list.textContent = mine && !myLenses.length
      ? 'Nothing saved yet. Lenses from ARRI lens files are saved here, and so is the list when you tap \u201CSave this list to My lenses\u201D.'
      : 'No lenses match.';
    return;
  }
  shownItems.slice(0, DB_SHOWN).forEach((it, k) => {
    const v = it.fields, row = document.createElement('label');
    row.className = 'dbrow';
    const box = document.createElement('input');
    box.type = 'checkbox'; box.itemIndex = k;
    const txt = document.createElement('span');
    txt.textContent = it.label + '  \u00B7  ' + [v.f, v.t, v.cf && 'CF ' + v.cf, v.d && '\u00D8 ' + v.d].filter(Boolean).join(', ');
    row.append(box, txt);
    list.append(row);
  });
  if (shownItems.length > DB_SHOWN) {
    const more = document.createElement('p');
    more.className = 'tip';
    more.textContent = `Showing ${DB_SHOWN} of ${shownItems.length}: pick a series or type more to narrow it down.`;
    list.append(more);
  }
}

function tickedLenses() {
  return [...$('dbList').querySelectorAll('input:checked')].map(b => shownItems[b.itemIndex]);
}

function addFromDb(replace) {
  const picked = tickedLenses();
  if (!picked.length) { $('dbMsg').textContent = 'Tick some lenses first.'; return; }
  if (replace) $('lenses').innerHTML = '';
  let added = 0, filled = 0, skipped = 0;
  for (const it of picked) {
    const v = it.fields;
    const same = !it.zoom && lensRows().find(r => parseFloat(rowInputs(r)[0].value) === it.focal);
    if (same) {   // fill only what's empty: never overwrite typed or lens-file values
      const inp = rowInputs(same);
      [v.t, v.cf, v.d].forEach((val, k) => { if (val && !inp[k + 1].value.trim()) inp[k + 1].value = val; });
      filled++;
      continue;
    }
    if (lensRows().length >= MAX_LENSES) { skipped++; continue; }
    addLens(v);
    added++;
  }
  lensRows().sort((a, b) => (parseFloat(rowInputs(a)[0].value) || 1e9) - (parseFloat(rowInputs(b)[0].value) || 1e9))
    .forEach(r => $('lenses').append(r));
  if (replace || !$('set').value.trim()) {
    const series = [...new Set(picked.map(i => i.series))];
    $('set').value = series.length === 1 && series[0] ? series[0] : commonSetName(picked);
  }
  refreshCounts();
  const parts = [];
  if (added) parts.push(`added ${added}`);
  if (filled) parts.push(`filled in the gaps on ${filled} already in the list`);
  if (skipped) parts.push(`${skipped} didn't fit (${MAX_LENSES} lenses max)`);
  $('dbMsg').textContent = parts.join(', ') + '.' + (picked.some(i => i.my == null)
    ? ' Check them against your actual lenses: rehoused or rental units can differ.' : '');
}

async function removeFromMy() {
  const picked = tickedLenses().filter(i => i.my != null);
  if (!picked.length) { $('dbMsg').textContent = 'Tick the lenses to remove first.'; return; }
  const gone = new Set(picked.map(i => i.my));
  const before = myLenses;
  myLenses = myLenses.filter((m, i) => !gone.has(i));
  try { await saveMyLenses(); $('dbMsg').textContent = `Removed ${gone.size} from My lenses.`; }
  catch (e) { myLenses = before; $('dbMsg').textContent = 'Couldn\u2019t save: ' + e.message; }
  renderLensDb();
}

async function saveListToMy() {
  await loadMyLenses();
  const set = clean($('set').value).trim();
  let saved = 0, full = 0;
  for (const r of lensRows()) {
    const inp = rowInputs(r), f = clean(inp[0].value).trim();
    if (!f) continue;
    const ok = upsertMy({
      name: r.dataset.name || ((set ? set + ' ' : '') + f), serial: r.dataset.serial || '',
      maker: r.dataset.maker || '', f, t: clean(inp[1].value).trim(),
      cf: fractions(clean(inp[2].value).trim()), d: clean(inp[3].value).trim(),
    });
    ok ? saved++ : full++;
  }
  try {
    await saveMyLenses();
    $('myMsg').textContent = `Saved ${saved} lens${saved === 1 ? '' : 'es'} to My lenses` +
      (full ? `; ${full} didn't fit (${MY_MAX} max).` : '.');
  } catch (e) { $('myMsg').textContent = 'Couldn\u2019t save to My lenses: ' + e.message; }
  renderLensDb();
}

$('dbBox').addEventListener('toggle', () => {
  if ($('dbBox').open) loadLensDb().catch(e => { $('dbList').textContent = 'Couldn\u2019t load the lens database (' + e.message + ').'; });
});
$('dbSearch').oninput = renderLensDb;
$('dbSeries').onchange = renderLensDb;
$('dbMetric').onchange = renderLensDb;
$('dbTickAll').onclick = () => $('dbList').querySelectorAll('input[type=checkbox]').forEach(b => b.checked = true);
$('dbAdd').onclick = () => addFromDb(false);
$('dbReplace').onclick = () => addFromDb(true);
$('myRemove').onclick = removeFromMy;
$('mySave').onclick = saveListToMy;

$('copyDia').onclick = () => {
  const rows = [...$('lenses').children];
  if (!rows.length) return;
  const d = rows[0].querySelectorAll('input')[3].value;
  rows.forEach(r => r.querySelectorAll('input')[3].value = d);
};

$('save').onclick = async () => {
  $('save').disabled = true; $('status').textContent = 'Saving...';
  try {
    const res = await fetch('/save', { method: 'POST',
      headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(collect()) });
    if (!res.ok) throw new Error(await res.text());
    $('status').textContent = 'Saved ✓';
    $('save').textContent = 'Done - the slate is updating';
  } catch (e) {
    $('status').textContent = 'Failed';
    alert('Could not save: ' + e.message);
    $('save').disabled = false;
  }
};

fetch('/data').then(r => r.json()).then(d => {
  $('set').value = d.set || '';
  $('flip').checked = !!d.flip;
  $('invert').checked = !!d.invert;
  $('tap').value = d.tap || 'double';
  $('tapBox').hidden = !d.hasTouch;
  (d.lenses || []).forEach(addLens);
  (d.cast || []).forEach(addCast);
  (d.crew || []).forEach(addCrew);
  $('notes').value = d.notes || '';
  $('slatePage').checked = d.slatePage !== false;
  $('slateFields').hidden = !$('slatePage').checked;
  fillSlate(d.slate);
  if (!$('sDate').value) $('sDate').value = todayText();
  refreshCounts();
  $('status').textContent = '';
}).catch(() => { $('status').textContent = 'Offline?'; refreshCounts(); });
</script>
</body>
</html>
)rawliteral";

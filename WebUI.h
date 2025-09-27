#pragma once

// Minimal responsive UI (no external libs). Polls /api/state and sends actions.
// Stored in RAM for portability. If you need more flash/RAM efficiency, we can
// move it to PROGMEM and use client.write_P on AVR, etc.
static const char INDEX_HTML[] =
R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8" />
<meta name="viewport" content="width=device-width, initial-scale=1" />
<title>opta_tower_controller</title>
<style>
  :root { font-family: system-ui, sans-serif; }
  body { margin: 0; padding: 1rem; background: #0b0e14; color: #e6e6e6; }
  h1 { margin: 0 0 0.5rem; font-size: 1.25rem; }
  .bar { display:flex; gap:.5rem; align-items:center; flex-wrap: wrap; margin-bottom: .75rem; }
  .pill { padding:.4rem .7rem; border-radius: 999px; border:1px solid #2a2f3a; cursor:pointer; }
  .pill:hover { background:#1a1f2a; }
  table { width: 100%; border-collapse: collapse; }
  th, td { padding: .5rem; border-bottom: 1px solid #1f2430; text-align: left; }
  .ok { color: #27c93f; }
  .fault { color: #ff5f56; }
  .warn { color: #febc2e; }
  .btn { cursor:pointer; border:1px solid #2a2f3a; background:#151922; color:#e6e6e6; padding:.35rem .6rem; border-radius:.5rem; }
  .btn:hover { background:#1a1f2a; }
  input { background:#0f1320; color:#e6e6e6; border:1px solid #2a2f3a; border-radius:.35rem; padding:.3rem .4rem; width:7rem; }
  small { opacity:.7; }
</style>
</head>
<body>
  <h1>opta_tower_controller</h1>
  <div class="bar">
    <strong>Presets:</strong>
    <button class="pill" onclick="applyPreset(0)">Slow</button>
    <button class="pill" onclick="applyPreset(1)">Med</button>
    <button class="pill" onclick="applyPreset(2)">Fast</button>
    <small id="ver"></small>
  </div>

  <table>
    <thead>
      <tr>
        <th>Tower</th>
        <th>Status</th>
        <th>Contactor</th>
        <th>Speed</th>
        <th>Interval (ms)</th>
        <th>Apply</th>
        <th>Last Pulse (ms ago)</th>
      </tr>
    </thead>
    <tbody id="rows"></tbody>
  </table>

<script>
const rows = document.getElementById('rows');
const ver  = document.getElementById('ver');

async function fetchState(){
  const r = await fetch('/api/state');
  const j = await r.json();
  ver.textContent = `v${j.version}`;
  rows.innerHTML = '';
  j.towers.forEach((t, i) => {
    const tr = document.createElement('tr');
    const statusCls = t.fault ? 'fault' : (t.contactor_on ? 'ok' : 'warn');
    const statusTxt = t.fault ? 'FAULT' : (t.contactor_on ? 'RUNNING' : 'STOPPED');
    tr.innerHTML = `
      <td>#${i+1}</td>
      <td class="${statusCls}">${statusTxt}</td>
      <td>
        <button class="btn" onclick="toggle(${i}, ${t.contactor_on?0:1})">${t.contactor_on?'Turn OFF':'Turn ON'}</button>
        ${t.fault?` <button class="btn" onclick="ack(${i})">Ack</button>`:''}
      </td>
      <td><input id="s_${i}" type="number" step="0.1" value="${t.speed.toFixed(1)}"></td>
      <td><input id="i_${i}" type="number" step="1" value="${t.interval_ms}"></td>
      <td><button class="btn" onclick="apply(${i})">Apply</button></td>
      <td>${t.ms_since_edge}</td>
    `;
    rows.appendChild(tr);
  });
}

async function toggle(i, on){
  await fetch(`/api/contactor?i=${i}&on=${on}`);
  fetchState();
}

async function apply(i){
  const s = parseFloat(document.getElementById(`s_${i}`).value);
  const m = parseInt(document.getElementById(`i_${i}`).value,10);
  await fetch(`/api/config?i=${i}&speed=${s}&interval=${m}`);
  fetchState();
}

async function ack(i){
  await fetch(`/api/ack?t=${i}`);
  fetchState();
}

async function applyPreset(p){
  await fetch(`/api/preset?p=${p}`);
  fetchState();
}

setInterval(fetchState, 1000);
fetchState();
</script>
</body>
</html>)HTML";

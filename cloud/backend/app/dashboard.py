DASHBOARD_HTML = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Ascension Cloud — Telemetry, Leaderboard &amp; Live Tuning</title>
<style>
  :root {
    --bg: #070b12;
    --panel: #0e1624;
    --panel-alt: #121d2e;
    --border: #1e314b;
    --text: #e8eef7;
    --muted: #8ea3bf;
    --cyan: #24e6ff;
    --orange: #ff6e26;
    --green: #38e59a;
    --red: #ff4b4b;
  }
  * { box-sizing: border-box; }
  body {
    margin: 0;
    font-family: 'Segoe UI', system-ui, -apple-system, sans-serif;
    background: radial-gradient(circle at top right, #0f1d31 0%, var(--bg) 55%);
    color: var(--text);
    line-height: 1.45;
  }
  .wrap { max-width: 1280px; margin: 0 auto; padding: 24px; }
  header {
    display: flex; flex-wrap: wrap; justify-content: space-between; align-items: center;
    gap: 16px; border-bottom: 1px solid var(--border); padding-bottom: 18px; margin-bottom: 22px;
  }
  .brand h1 { margin: 0; font-size: 1.55rem; letter-spacing: 0.08em; text-transform: uppercase; }
  .brand span { color: var(--cyan); }
  .subtitle { color: var(--muted); font-size: 0.9rem; margin-top: 4px; }
  .pills { display: flex; flex-wrap: wrap; gap: 8px; }
  .pill {
    background: var(--panel); border: 1px solid var(--border); border-radius: 999px;
    padding: 6px 12px; font-size: 0.82rem; color: var(--muted);
  }
  .pill strong { color: var(--text); }
  .pill.live strong { color: var(--green); }
  .grid-4 { display: grid; grid-template-columns: repeat(auto-fit, minmax(200px, 1fr)); gap: 14px; margin-bottom: 20px; }
  .card {
    background: var(--panel); border: 1px solid var(--border); border-radius: 10px; padding: 16px;
  }
  .kpi-label { font-size: 0.78rem; color: var(--muted); text-transform: uppercase; letter-spacing: 0.08em; }
  .kpi-value { font-size: 1.85rem; font-weight: 700; margin-top: 6px; color: var(--cyan); }
  .kpi-value.orange { color: var(--orange); }
  .kpi-value.green { color: var(--green); }
  .two-col { display: grid; grid-template-columns: 1.15fr 1fr; gap: 18px; margin-bottom: 20px; }
  @media (max-width: 960px) { .two-col { grid-template-columns: 1fr; } }
  h2 { margin: 0 0 12px 0; font-size: 1.05rem; text-transform: uppercase; letter-spacing: 0.06em; color: #dce7f7; }
  .preset-bar { display: flex; flex-wrap: wrap; gap: 8px; margin-bottom: 14px; }
  button {
    cursor: pointer; border: 1px solid var(--border); background: var(--panel-alt); color: var(--text);
    padding: 8px 14px; border-radius: 7px; font-weight: 600; font-size: 0.85rem; transition: 0.15s;
  }
  button:hover { border-color: var(--cyan); transform: translateY(-1px); }
  button.active { background: rgba(36, 230, 255, 0.14); border-color: var(--cyan); color: var(--cyan); }
  button.orange { background: rgba(255, 110, 38, 0.14); border-color: var(--orange); color: #ffb088; }
  .sliders { display: grid; grid-template-columns: repeat(auto-fit, minmax(220px, 1fr)); gap: 12px; margin-top: 8px; }
  .slider-box label { display: flex; justify-content: space-between; font-size: 0.84rem; color: var(--muted); margin-bottom: 4px; }
  .slider-box strong { color: var(--cyan); }
  input[type=range] { width: 100%; accent-color: var(--orange); }
  .actions { display: flex; gap: 10px; align-items: center; margin-top: 14px; flex-wrap: wrap; }
  .status-msg { font-size: 0.85rem; color: var(--green); }
  table { width: 100%; border-collapse: collapse; font-size: 0.88rem; }
  th, td { text-align: left; padding: 9px 10px; border-bottom: 1px solid #18273c; }
  th { color: var(--muted); font-size: 0.76rem; text-transform: uppercase; letter-spacing: 0.06em; }
  tr:hover td { background: rgba(255,255,255,0.02); }
  .badge {
    display: inline-block; padding: 2px 8px; border-radius: 5px; font-size: 0.75rem;
    background: #17273f; color: var(--cyan); border: 1px solid #233c61;
  }
  .badge.died { color: var(--red); border-color: rgba(255,75,75,0.4); background: rgba(255,75,75,0.08); }
  .badge.boss { color: var(--orange); border-color: rgba(255,110,38,0.4); background: rgba(255,110,38,0.08); }
  .links { display: flex; gap: 14px; margin-top: 10px; font-size: 0.84rem; }
  .links a { color: var(--cyan); text-decoration: none; }
  .links a:hover { text-decoration: underline; }
</style>
</head>
<body>
<div class="wrap">
  <header>
    <div class="brand">
      <h1><span>ASCENSION</span> CLOUD OPS &amp; TELEMETRY</h1>
      <div class="subtitle">Real-time UE 5.8 Speedrun Leaderboard, Checkpoint Analytics &amp; Kubernetes Live-Tuning Service</div>
    </div>
    <div class="pills">
      <div class="pill live">Status: <strong id="pill-health">ONLINE</strong></div>
      <div class="pill">Serving Pod: <strong id="pill-pod">loading...</strong></div>
      <div class="pill">Storage: <strong id="pill-store">loading...</strong></div>
      <div class="pill">Preset: <strong id="pill-preset">standard</strong></div>
    </div>
  </header>

  <section class="grid-4">
    <div class="card">
      <div class="kpi-label">Completed Boss Runs</div>
      <div class="kpi-value green" id="kpi-runs">0</div>
    </div>
    <div class="card">
      <div class="kpi-label">Fastest Clear Time</div>
      <div class="kpi-value" id="kpi-best">--</div>
    </div>
    <div class="card">
      <div class="kpi-label">Telemetry Events Ingested</div>
      <div class="kpi-value" id="kpi-events">0</div>
    </div>
    <div class="card">
      <div class="kpi-label">Player Deaths Logged</div>
      <div class="kpi-value orange" id="kpi-deaths">0</div>
    </div>
  </section>

  <section class="card" style="margin-bottom: 20px;">
    <h2>Live Cloud Game Tuning (Propagates to UE 5.8 Client)</h2>
    <div class="preset-bar">
      <button onclick="applyPreset('standard')" id="btn-standard">Standard Demo</button>
      <button onclick="applyPreset('low_gravity_chaos')" id="btn-low_gravity_chaos">Low-G Aerial Chaos</button>
      <button onclick="applyPreset('hyper_speed')" id="btn-hyper_speed">Hyper Speedrun</button>
      <button onclick="applyPreset('boss_nightmare')" id="btn-boss_nightmare">Aegis Nightmare</button>
    </div>
    <div class="sliders">
      <div class="slider-box">
        <label>Gravity Multiplier <strong id="val-grav">1.00x</strong></label>
        <input type="range" id="in-grav" min="0.4" max="2.0" step="0.05" value="1.0" oninput="syncLabels()">
      </div>
      <div class="slider-box">
        <label>Parkour Speed Multiplier <strong id="val-spd">1.00x</strong></label>
        <input type="range" id="in-spd" min="0.6" max="2.0" step="0.05" value="1.0" oninput="syncLabels()">
      </div>
      <div class="slider-box">
        <label>Boss HP Multiplier <strong id="val-hp">1.00x</strong></label>
        <input type="range" id="in-hp" min="0.4" max="2.5" step="0.05" value="1.0" oninput="syncLabels()">
      </div>
      <div class="slider-box">
        <label>Boss Cadence Multiplier <strong id="val-cad">1.00x</strong></label>
        <input type="range" id="in-cad" min="0.6" max="1.8" step="0.05" value="1.0" oninput="syncLabels()">
      </div>
    </div>
    <div class="actions">
      <button class="orange" onclick="applyCustomTuning()">Push Custom Tuning to Cluster</button>
      <button onclick="simulateSampleRun()">Simulate Complete UE Run</button>
      <span class="status-msg" id="tuning-status"></span>
    </div>
    <div class="links">
      <a href="/metrics" target="_blank">Prometheus /metrics</a>
      <a href="/api/v1/leaderboard" target="_blank">JSON Leaderboard</a>
      <a href="/api/v1/stats" target="_blank">JSON Stats &amp; Funnel</a>
      <a href="/healthz" target="_blank">Health Probe</a>
      <a href="/readyz" target="_blank">Readiness Probe</a>
    </div>
  </section>

  <section class="two-col">
    <div class="card">
      <h2>Top Speedruns (Boss Arena Clears)</h2>
      <table>
        <thead>
          <tr><th>#</th><th>Runner</th><th>Time</th><th>Deaths</th><th>Preset</th></tr>
        </thead>
        <tbody id="tb-leaderboard"></tbody>
      </table>
    </div>
    <div class="card">
      <h2>Recent Telemetry Events Stream</h2>
      <table>
        <thead>
          <tr><th>Event</th><th>Checkpoint / Cause</th><th>Split</th><th>Speed</th></tr>
        </thead>
        <tbody id="tb-events"></tbody>
      </table>
    </div>
  </section>
</div>

<script>
function syncLabels() {
  document.getElementById('val-grav').textContent = parseFloat(document.getElementById('in-grav').value).toFixed(2) + 'x';
  document.getElementById('val-spd').textContent = parseFloat(document.getElementById('in-spd').value).toFixed(2) + 'x';
  document.getElementById('val-hp').textContent = parseFloat(document.getElementById('in-hp').value).toFixed(2) + 'x';
  document.getElementById('val-cad').textContent = parseFloat(document.getElementById('in-cad').value).toFixed(2) + 'x';
}

async function applyPreset(name) {
  const res = await fetch('/api/v1/tuning', {
    method: 'PUT',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify({preset_name: name})
  });
  if (res.ok) {
    document.getElementById('tuning-status').textContent = 'Applied preset: ' + name + ' (UE clients pick this up on next run/poll)';
    refreshAll();
  }
}

async function applyCustomTuning() {
  const payload = {
    gravity_multiplier: parseFloat(document.getElementById('in-grav').value),
    speed_multiplier: parseFloat(document.getElementById('in-spd').value),
    boss_health_multiplier: parseFloat(document.getElementById('in-hp').value),
    boss_cadence_multiplier: parseFloat(document.getElementById('in-cad').value),
  };
  const res = await fetch('/api/v1/tuning', {
    method: 'PUT',
    headers: {'Content-Type': 'application/json'},
    body: JSON.stringify(payload)
  });
  if (res.ok) {
    document.getElementById('tuning-status').textContent = 'Custom tuning pushed to cluster!';
    refreshAll();
  }
}

async function simulateSampleRun() {
  const runId = 'sim-' + Math.random().toString(36).slice(2, 10);
  const clearTime = (96 + Math.random() * 44).toFixed(2);
  await fetch('/api/v1/events', {
    method: 'POST', headers: {'Content-Type': 'application/json'},
    body: JSON.stringify({run_id: runId, player_name: 'DevOpsTester', event_type: 'checkpoint_reached', zone_or_checkpoint: 'DEMO_CKPT_Z5_ArenaThreshold', split_time_sec: (clearTime * 0.58), player_speed_cms: 1240})
  });
  await fetch('/api/v1/runs', {
    method: 'POST', headers: {'Content-Type': 'application/json'},
    body: JSON.stringify({run_id: runId, player_name: 'DevOpsTester', duration_sec: parseFloat(clearTime), deaths: Math.floor(Math.random()*2), checkpoints_reached: 4, boss_defeated: true, preset_name: document.getElementById('pill-preset').textContent})
  });
  refreshAll();
}

async function refreshAll() {
  try {
    const [statsRes, lbRes, evtRes, tuneRes] = await Promise.all([
      fetch('/api/v1/stats'),
      fetch('/api/v1/leaderboard?limit=12'),
      fetch('/api/v1/events?limit=12'),
      fetch('/api/v1/tuning')
    ]);
    const stats = await statsRes.json();
    const lb = await lbRes.json();
    const evts = await evtRes.json();
    const tune = await tuneRes.json();

    document.getElementById('pill-pod').textContent = stats.serving_pod || 'local';
    document.getElementById('pill-store').textContent = stats.storage_backend || 'SQLite';
    document.getElementById('pill-preset').textContent = tune.preset_name;
    document.getElementById('kpi-runs').textContent = stats.total_completed_runs;
    document.getElementById('kpi-best').textContent = stats.best_clear_time_sec ? stats.best_clear_time_sec.toFixed(2) + 's' : '--';
    document.getElementById('kpi-events').textContent = stats.total_events;
    document.getElementById('kpi-deaths').textContent = stats.total_deaths;

    ['standard','low_gravity_chaos','hyper_speed','boss_nightmare'].forEach(p => {
      const b = document.getElementById('btn-' + p);
      if (b) b.className = (tune.preset_name === p) ? 'active' : '';
    });

    if (document.activeElement.type !== 'range') {
      document.getElementById('in-grav').value = tune.gravity_multiplier;
      document.getElementById('in-spd').value = tune.speed_multiplier;
      document.getElementById('in-hp').value = tune.boss_health_multiplier;
      document.getElementById('in-cad').value = tune.boss_cadence_multiplier;
      syncLabels();
    }

    const lbBody = document.getElementById('tb-leaderboard');
    lbBody.innerHTML = lb.length ? lb.map(r =>
      `<tr><td><strong>#${r.rank}</strong></td><td>${r.player_name}</td><td><strong>${r.duration_sec.toFixed(2)}s</strong></td><td>${r.deaths}</td><td><span class="badge">${r.preset_name}</span></td></tr>`
    ).join('') : '<tr><td colspan="5" style="color:#8ea3bf">No runs completed yet — play Ascension or click Simulate Complete UE Run.</td></tr>';

    const evBody = document.getElementById('tb-events');
    evBody.innerHTML = evts.length ? evts.map(e => {
      const cls = e.event_type === 'player_died' ? 'badge died' : (e.event_type.includes('boss') ? 'badge boss' : 'badge');
      return `<tr><td><span class="${cls}">${e.event_type}</span></td><td>${e.zone_or_checkpoint || e.cause || '-'}</td><td>${e.split_time_sec.toFixed(1)}s</td><td>${Math.round(e.player_speed_cms)}</td></tr>`;
    }).join('') : '<tr><td colspan="4" style="color:#8ea3bf">Waiting for telemetry events...</td></tr>';
  } catch (err) {
    document.getElementById('pill-health').textContent = 'RECONNECTING';
  }
}

refreshAll();
setInterval(refreshAll, 3000);
</script>
</body>
</html>
"""

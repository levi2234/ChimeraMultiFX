export function Header({ connection, daisyOnline, cpuUsage, busy, settingsOpen, onRefresh, onSettings }) {
  const cpu = Number.isFinite(cpuUsage) ? Math.round(cpuUsage) : 42;
  const bpm = 124;
  const transportClass = daisyOnline ? (connection === 'offline' ? 'http' : connection) : 'offline';

  return (
    <header class="app-header">
      <div class="brand-mark" aria-label="Preset 1A"><strong>1</strong><span>A</span></div>
      <div class="brand-copy"><small>van Es</small><h1>CHIMERA MULTI FX</h1></div>
      <div class="header-status" aria-label="System status">
        <span class={`transport ${transportClass}`}><i aria-hidden="true" />{daisyOnline ? 'Online' : 'Offline'}</span>
        <span class="status-readout">CPU {cpu}% <b>·</b> BPM: {bpm}</span>
        <button class="refresh-action" type="button" onClick={onRefresh} disabled={busy} aria-label="Refresh DSP state">↻</button>
      </div>
      <div class="mode-label">↗ TAP</div>
      <button
        class={`settings-action ${settingsOpen ? 'is-active' : ''}`}
        type="button"
        onClick={onSettings}
        aria-label="Open settings"
        aria-pressed={settingsOpen}
      >
        <span aria-hidden="true">⚙</span>
      </button>
    </header>
  );
}

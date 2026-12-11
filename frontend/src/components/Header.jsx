import { TempoControl } from './TempoControl.jsx';

export function Header({
  connection,
  daisyOnline,
  cpuUsage,
  tempo,
  busy,
  activePreset,
  looperOpen,
  presetsOpen,
  settingsOpen,
  onTapTempo,
  onSetTempo,
  onPresets,
  onLooper,
  onRefresh,
  onSettings,
}) {
  const cpu = Number.isFinite(cpuUsage) ? Math.round(cpuUsage) : 42;
  const transportClass = daisyOnline ? (connection === 'offline' ? 'http' : connection) : 'offline';

  return (
    <header class="app-header">
      <button
        class={`brand-mark ${presetsOpen ? 'is-active' : ''}`}
        type="button"
        onClick={onPresets}
        aria-label={`Open presets; current preset ${activePreset?.id || 'unsaved'}`}
        aria-pressed={presetsOpen}
      >
        <strong>{activePreset?.bank || 1}</strong><span>{activePreset?.slot || 'A'}</span>
      </button>
      <div class="brand-copy"><small>van Es</small><h1>{activePreset?.name || 'CHIMERA MULTI FX'}</h1></div>
      <div class="header-status" aria-label="System status">
        <span class={`transport ${transportClass}`}><i aria-hidden="true" />{daisyOnline ? 'Online' : 'Offline'}</span>
        <span class="status-readout">CPU {cpu}%</span>
        <button class="refresh-action" type="button" onClick={onRefresh} disabled={busy} aria-label="Refresh DSP state">↻</button>
      </div>
      <TempoControl
        tempo={tempo}
        disabled={!daisyOnline || busy}
        onTap={onTapTempo}
        onSet={onSetTempo}
      />
      <button
        class={`looper-action ${looperOpen ? 'is-active' : ''}`}
        type="button"
        onClick={onLooper}
        title="Open three track looper"
        aria-label="Open three track looper"
        aria-pressed={looperOpen}
      >
        <span aria-hidden="true">∞</span>
      </button>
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

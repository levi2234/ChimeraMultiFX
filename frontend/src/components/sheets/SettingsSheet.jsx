import { useEffect, useState } from 'preact/hooks';
import { getSystemStatus, restartDaisy, restartEsp32 } from '../../protocol/SystemApi.js';
import { loadExpressionCalibration, saveExpressionCalibration } from '../../expressionCalibration.js';
import { Sheet, SheetCloseButton } from './Sheet.jsx';

function SettingsCategoryIcon({ type }) {
  const paths = {
    system: <><rect x="7" y="7" width="10" height="10" rx="2" /><path d="M9 2v3M15 2v3M9 19v3M15 19v3M2 9h3M2 15h3M19 9h3M19 15h3" /></>,
    maintenance: <><path d="M14.7 6.3a4 4 0 0 0-5 5L3 18l3 3 6.7-6.7a4 4 0 0 0 5-5l-2.5 2.5-3-3z" /></>,
    expression: <><path d="M3 12h4l2-6 4 12 3-8 2 2h3" /></>,
    interface: <><rect x="3" y="4" width="18" height="13" rx="2" /><path d="M8 21h8M12 17v4" /></>,
    footswitches: <><rect x="3" y="4" width="18" height="16" rx="4" /><circle cx="8" cy="12" r="2" /><circle cx="16" cy="12" r="2" /></>,
    storage: <><ellipse cx="12" cy="5" rx="8" ry="3" /><path d="M4 5v7c0 1.7 3.6 3 8 3s8-1.3 8-3V5M4 12v7c0 1.7 3.6 3 8 3s8-1.3 8-3v-7" /></>,
    about: <><circle cx="12" cy="12" r="9" /><path d="M12 11v6M12 7h.01" /></>,
  };

  return <svg viewBox="0 0 24 24" aria-hidden="true">{paths[type]}</svg>;
}

function SettingRow({ icon, title, description, value, status, control, disabled = false }) {
  return (
    <div class={`setting-row${disabled ? ' is-disabled' : ''}`}>
      <span class="setting-icon" aria-hidden="true">{icon}</span>
      <div class="setting-copy">
        <strong>{title}</strong>
        <span>{description}</span>
      </div>
      <div class="setting-value">
        {control || <span>{value}</span>}
        {status && <small>{status}</small>}
      </div>
    </div>
  );
}

function formatUptime(milliseconds) {
  if (!Number.isFinite(milliseconds)) return 'Unavailable';
  const totalMinutes = Math.floor(milliseconds / 60000);
  const days = Math.floor(totalMinutes / 1440);
  const hours = Math.floor((totalMinutes % 1440) / 60);
  const minutes = totalMinutes % 60;
  return days ? `${days}d ${hours}h` : `${hours}h ${minutes}m`;
}

function formatBytes(bytes) {
  if (!Number.isFinite(bytes)) return 'Unavailable';
  if (bytes < 1024 * 1024) return `${Math.round(bytes / 1024)} KB`;
  if (bytes < 1024 * 1024 * 1024) return `${(bytes / (1024 * 1024)).toFixed(1)} MB`;
  return `${(bytes / (1024 * 1024 * 1024)).toFixed(1)} GB`;
}

function storageDescription(device, unavailableText) {
  if (!device?.mounted) return device?.last_error ? `${unavailableText} · ${device.last_error.replaceAll('_', ' ')}` : unavailableText;
  return `${formatBytes(device.used_bytes)} used of ${formatBytes(device.total_bytes)}`;
}

function storageUsage(device) {
  if (!device?.mounted || !device.total_bytes) return 'Unavailable';
  return `${Math.round((device.used_bytes / device.total_bytes) * 100)}% used`;
}

function PreferenceSelect({ label, value, options, onChange }) {
  return (
    <select aria-label={label} value={value} onChange={(event) => onChange(event.currentTarget.value)}>
      {options.map(([option, text]) => <option value={option} key={option}>{text}</option>)}
    </select>
  );
}

const wait = (milliseconds) => new Promise((resolve) => window.setTimeout(resolve, milliseconds));

export function SettingsSheet({
  connection,
  daisyOnline,
  sampleRate,
  cpuUsage,
  onExpressionRead,
  uiPreferences,
  onUiPreference,
  onDaisyReconnect,
  onClose,
}) {
  const [selectedSection, setSelectedSection] = useState('system');
  const [query, setQuery] = useState('');
  const [system, setSystem] = useState(null);
  const [systemError, setSystemError] = useState('');
  const [action, setAction] = useState('');
  const [expressionReading, setExpressionReading] = useState(null);
  const [expressionError, setExpressionError] = useState('');
  const [expressionCalibration, setExpressionCalibration] = useState(loadExpressionCalibration);
  const [calibrationMessage, setCalibrationMessage] = useState('');

  const refreshSystem = async () => {
    try {
      setSystem(await getSystemStatus());
      setSystemError('');
      return true;
    } catch (problem) {
      setSystemError(problem?.message || 'System status unavailable');
      return false;
    }
  };

  useEffect(() => {
    refreshSystem();
    const timer = window.setInterval(refreshSystem, 5000);
    return () => window.clearInterval(timer);
  }, []);

  useEffect(() => {
    if (selectedSection !== 'expression') return undefined;
    let active = true;
    let timer;
    const poll = async () => {
      try {
        const reading = await onExpressionRead();
        const raw = Number(reading?.raw);
        if (!Number.isFinite(raw)) throw new Error('Expression reading unavailable');
        if (active) {
          setExpressionReading({ raw: Math.max(0, Math.min(1, raw)), adc: Number(reading.adc) });
          setExpressionError('');
        }
      } catch (problem) {
        if (active) setExpressionError(problem?.message || 'Expression ADC unavailable');
      }
      if (active) timer = window.setTimeout(poll, 120);
    };
    poll();
    return () => { active = false; window.clearTimeout(timer); };
  }, [selectedSection, onExpressionRead]);

  const saveCalibration = (next) => {
    const saved = saveExpressionCalibration(next);
    setExpressionCalibration(saved);
    setCalibrationMessage('Calibration stored in this browser');
  };
  const captureExpressionEnd = (end) => {
    if (!Number.isFinite(expressionReading?.raw)) return;
    const next = { ...expressionCalibration, [end]: expressionReading.raw };
    const other = end === 'heel' ? 'toe' : 'heel';
    if (Number.isFinite(next[other]) && Math.abs(next.heel - next.toe) < 0.015) {
      setCalibrationMessage('Move the pot farther before capturing the other end');
      return;
    }
    saveCalibration(next);
  };
  const resetExpressionCalibration = () => {
    saveCalibration({ heel: null, toe: null });
    setCalibrationMessage('Calibration reset');
  };

  const confirmRestart = async (target) => {
    const isDaisy = target === 'daisy';
    const label = isDaisy ? 'Daisy DSP' : 'ESP32 controller';
    if (!window.confirm(`Restart the ${label}? Audio and controls will be briefly unavailable.`)) return;

    setAction(target);
    setSystemError('');
    try {
      if (isDaisy) {
        await restartDaisy();
        await wait(1800);
        await onDaisyReconnect?.();
      } else {
        await restartEsp32();
        await wait(1800);
        let connected = false;
        for (let attempt = 0; attempt < 12 && !connected; attempt += 1) {
          connected = await refreshSystem();
          if (!connected) await wait(1000);
        }
        if (!connected) throw new Error('ESP32 is still reconnecting');
      }
      await refreshSystem();
    } catch (problem) {
      setSystemError(problem?.message || `${label} restart failed`);
    } finally {
      setAction('');
    }
  };

  const connectionLabel = daisyOnline
    ? (connection === 'websocket' ? 'WebSocket' : 'HTTP')
    : 'Offline';
  const bridge = system?.bridge || {};
  const storage = system?.storage || {};
  const littleFs = storage.littlefs || (storage.type === 'littlefs' ? storage : {});
  const esp32Sd = storage.esp32_sd || {};
  const daisySd = storage.daisy_sd || {};
  const wifi = system?.wifi || {};

  const sections = [
    {
      id: 'system', icon: 'system', title: 'System', description: 'Live device and bridge health',
      settings: [
        { icon: '●', title: 'Daisy DSP', description: 'Current audio-engine connection', value: connectionLabel, status: daisyOnline ? 'LIVE' : 'OFFLINE' },
        { icon: '%', title: 'DSP CPU', description: 'Current audio processing load', value: Number.isFinite(cpuUsage) ? `${Math.round(cpuUsage)}%` : 'Unavailable', status: 'LIVE' },
        { icon: 'ƒ', title: 'Sample rate', description: 'Fixed DSP processing frequency', value: sampleRate ? `${sampleRate / 1000} kHz` : 'Unavailable', status: 'READ ONLY' },
        { icon: '◷', title: 'ESP32 uptime', description: 'Time since the controller last started', value: formatUptime(system?.uptime_ms), status: 'LIVE' },
        { icon: '⌁', title: 'Network', description: wifi.ip ? `IP ${wifi.ip}` : 'Controller network state', value: wifi.connected ? `${wifi.rssi_dbm} dBm` : 'Offline', status: wifi.connected ? 'CONNECTED' : 'CHECK' },
        { icon: '↔', title: 'Bridge health', description: `${bridge.commands ?? 0} commands · ${bridge.replies ?? 0} replies`, value: `${bridge.timeouts ?? 0} timeouts`, status: `${bridge.recoveries ?? 0} RECOVERIES` },
      ],
    },
    {
      id: 'maintenance', icon: 'maintenance', title: 'Maintenance', description: 'Controlled device restart actions',
      settings: [
        {
          icon: '↻', title: 'Restart Daisy', description: 'Restart the audio engine and reload its runtime state', disabled: !daisyOnline || Boolean(action),
          control: <button type="button" class="setting-action" disabled={!daisyOnline || Boolean(action)} onClick={() => confirmRestart('daisy')}>{action === 'daisy' ? 'RESTARTING…' : 'RESTART'}</button>,
          status: daisyOnline ? 'CONFIRMATION' : 'DSP OFFLINE',
        },
        {
          icon: '⏻', title: 'Restart ESP32', description: 'Restart networking, the bridge, and this interface', disabled: Boolean(action),
          control: <button type="button" class="setting-action danger-action" disabled={Boolean(action)} onClick={() => confirmRestart('esp32')}>{action === 'esp32' ? 'RECONNECTING…' : 'RESTART'}</button>,
          status: 'CONFIRMATION',
        },
      ],
    },
    {
      id: 'expression', icon: 'expression', title: 'Expression', description: 'Input 1 live signal and travel calibration', settings: [],
      content: (() => {
        const raw = expressionReading?.raw;
        const calibrated = Number.isFinite(raw)
          && Number.isFinite(expressionCalibration.heel)
          && Number.isFinite(expressionCalibration.toe)
          && Math.abs(expressionCalibration.toe - expressionCalibration.heel) >= 0.015;
        const position = calibrated
          ? Math.max(0, Math.min(1, (raw - expressionCalibration.heel) / (expressionCalibration.toe - expressionCalibration.heel)))
          : null;
        const meter = position ?? raw ?? 0;
        return (
          <div class="expression-calibration">
            <div class="expression-readout">
              <strong>{calibrated ? 'Calibrated travel' : 'Live ADC input'}</strong>
              <span>{raw == null ? 'Waiting for Daisy' : `${(raw * 3.3).toFixed(2)} V · ${(raw * 100).toFixed(1)}% ADC`}</span>
            </div>
            <div class="expression-meter" role="meter" aria-label={calibrated ? 'Calibrated expression travel' : 'Raw expression ADC level'} aria-valuemin="0" aria-valuemax="100" aria-valuenow={Math.round(meter * 100)}>
              <span style={{ width: `${meter * 100}%` }} />
            </div>
            <div class="expression-calibration-meta">
              <span>{calibrated ? `Position ${(position * 100).toFixed(0)}%` : 'Capture heel and toe to show calibrated travel'}</span>
              <span>{Number.isFinite(expressionCalibration.heel) ? `Heel ${(expressionCalibration.heel * 100).toFixed(1)}%` : 'Heel not set'} · {Number.isFinite(expressionCalibration.toe) ? `Toe ${(expressionCalibration.toe * 100).toFixed(1)}%` : 'Toe not set'}</span>
            </div>
            <div class="expression-calibration-actions">
              <button type="button" class="setting-action" disabled={raw == null} onClick={() => captureExpressionEnd('heel')}>CAPTURE HEEL</button>
              <button type="button" class="setting-action" disabled={raw == null} onClick={() => captureExpressionEnd('toe')}>CAPTURE TOE</button>
              <button type="button" class="expression-reset" onClick={resetExpressionCalibration}>RESET</button>
            </div>
            <div class="expression-calibration-note" role="status">
              {expressionError || calibrationMessage || 'Move the pot to each end and capture it. Values are kept in this browser.'}
              {Number.isFinite(expressionReading?.adc) && <span>ADC {expressionReading.adc}</span>}
            </div>
          </div>
        );
      })(),
    },
    {
      id: 'interface', icon: 'interface', title: 'Interface', description: 'Preferences stored only in this browser',
      settings: [
        {
          icon: '◐', title: 'Theme', description: 'Choose a palette for the control surface',
          control: <PreferenceSelect label="Theme" value={uiPreferences.theme} onChange={(value) => onUiPreference('theme', value)} options={[["system", "System"], ["light", "Light"], ["dark", "Dark · Graphite"], ["navy", "Navy"], ["aquamarine", "Aquamarine"], ["desert", "Desert"]]} />,
          status: 'THIS BROWSER',
        },
        {
          icon: '≈', title: 'Motion', description: 'Control transitions and drag animations',
          control: <PreferenceSelect label="Motion" value={uiPreferences.motion} onChange={(value) => onUiPreference('motion', value)} options={[["system", "System"], ["normal", "Normal"], ["reduced", "Reduced"]]} />,
          status: 'THIS BROWSER',
        },
        {
          icon: '▦', title: 'Density', description: 'Choose comfortable or compact settings spacing',
          control: <PreferenceSelect label="Density" value={uiPreferences.density} onChange={(value) => onUiPreference('density', value)} options={[["comfortable", "Comfortable"], ["compact", "Compact"]]} />,
          status: 'THIS BROWSER',
        },
      ],
    },
    {
      id: 'storage', icon: 'storage', title: 'Storage', description: 'Optional storage health and assigned content roles',
      settings: [
        { icon: '◆', title: 'ESP32 internal storage', description: storageDescription(littleFs, 'Frontend storage unavailable'), value: storageUsage(littleFs), status: littleFs.mounted ? 'LITTLEFS · WEB UI' : 'UNAVAILABLE' },
        { icon: '▤', title: 'ESP32 SD card', description: storageDescription(esp32Sd, 'Optional controller storage is offline'), value: storageUsage(esp32Sd), status: esp32Sd.mounted ? `${esp32Sd.filesystem?.toUpperCase() || 'FAT'} · ${esp32Sd.writable ? 'READ / WRITE' : 'READ ONLY'}` : 'OPTIONAL' },
        { icon: '▣', title: 'Daisy SD card', description: storageDescription(daisySd, 'Optional audio storage is offline'), value: storageUsage(daisySd), status: daisySd.mounted ? `${daisySd.filesystem?.toUpperCase() || 'EXFAT'} · ${daisySd.writable ? 'READ / WRITE' : 'READ ONLY'}` : 'OPTIONAL' },
        { icon: '♫', title: 'Audio assets', description: 'Samples, loops, and impulse responses are assigned to Daisy SD', value: daisySd.mounted ? 'Ready' : 'Unavailable', status: 'OPTIONAL', disabled: !daisySd.mounted },
        { icon: '⇩', title: 'Presets and backups', description: 'Presets, backups, logs, and managed assets are assigned to ESP32 SD', value: esp32Sd.mounted ? 'Storage ready' : 'Unavailable', status: 'FILES API PLANNED', disabled: true },
      ],
    },
    {
      id: 'about', icon: 'about', title: 'About', description: 'Software identity and compatibility',
      settings: [
        { icon: 'C', title: 'Product', description: 'Chimera MultiFX control surface', value: system?.device_name || 'Chimera MultiFX', status: 'DEVICE' },
        { icon: 'E', title: 'ESP32 firmware', description: system?.build ? `Built ${system.build}` : 'Bridge controller software', value: system?.firmware_version || 'Unavailable', status: 'FIRMWARE' },
        { icon: 'D', title: 'Daisy firmware', description: 'Audio-engine version reporting is not implemented yet', value: daisyOnline ? 'Connected' : 'Unavailable', status: 'READ ONLY' },
        { icon: 'A', title: 'Settings API', description: 'Versioned system status and maintenance interface', value: system?.api_version ? `v${system.api_version}` : 'v1', status: 'SCHEMA 1' },
      ],
    },
  ];
  const normalizedQuery = query.trim().toLowerCase();
  const visibleSections = normalizedQuery
    ? sections.map((section) => ({
      ...section,
      settings: section.settings.filter((setting) => `${setting.title} ${setting.description}`.toLowerCase().includes(normalizedQuery)),
    })).filter((section) => section.settings.length || (section.content && `${section.title} ${section.description}`.toLowerCase().includes(normalizedQuery)))
    : sections.filter((section) => section.id === selectedSection);

  return (
    <Sheet
      title="Settings"
      eyebrow="CHIMERA SYSTEM"
      onClose={onClose}
      className="settings-sheet"
      actions={<SheetCloseButton onClick={onClose} label="Close settings" />}
    >
      <div class="settings-workspace">
        <aside class="settings-sidebar">
          <label class="settings-search">
            <span aria-hidden="true">⌕</span>
            <input type="search" value={query} onInput={(event) => setQuery(event.currentTarget.value)} placeholder="Search settings" aria-label="Search settings" />
          </label>
          <nav aria-label="Settings categories">
            {sections.map((section) => (
              <button
                type="button"
                class={section.id === selectedSection && !normalizedQuery ? 'is-selected' : ''}
                onClick={() => { setSelectedSection(section.id); setQuery(''); }}
                aria-current={section.id === selectedSection && !normalizedQuery ? 'page' : undefined}
                key={section.id}
              >
                <span class="settings-category-icon"><SettingsCategoryIcon type={section.icon} /></span>
                <div><strong>{section.title}</strong></div>
                <b aria-hidden="true">›</b>
              </button>
            ))}
          </nav>
        </aside>
        <div class="settings-content">
          {systemError && <div class="settings-alert" role="status">{systemError}</div>}
          {visibleSections.map((section) => (
            <section class="settings-group" aria-labelledby={`${section.id}-settings-title`} key={section.id}>
              <header><span class="settings-category-icon"><SettingsCategoryIcon type={section.icon} /></span><div><h3 id={`${section.id}-settings-title`}>{section.title}</h3><p>{section.description}</p></div></header>
              {section.settings.map((setting) => <SettingRow {...setting} key={setting.title} />)}
              {section.content}
            </section>
          ))}
          {!visibleSections.length && <div class="settings-empty"><strong>No settings found</strong><span>Try a different search term.</span></div>}
        </div>
      </div>
    </Sheet>
  );
}

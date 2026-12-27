import { useEffect, useRef, useState } from 'preact/hooks';
import { CustomSelect } from '../CustomSelect.jsx';
import { useConfirmDialog } from '../ConfirmDialog.jsx';
import { getFootswitchLiveStatus, getSystemStatus, restartDaisy, restartEsp32 } from '../../protocol/SystemApi.js';
import { loadExpressionCalibration } from '../../expressionCalibration.js';
import { Sheet, SheetCloseButton } from './Sheet.jsx';

function SettingsCategoryIcon({ type }) {
  const paths = {
    system: <><rect x="7" y="7" width="10" height="10" rx="2" /><path d="M9 2v3M15 2v3M9 19v3M15 19v3M2 9h3M2 15h3M19 9h3M19 15h3" /></>,
    maintenance: <><path d="M14.7 6.3a4 4 0 0 0-5 5L3 18l3 3 6.7-6.7a4 4 0 0 0 5-5l-2.5 2.5-3-3z" /></>,
    expression: <><path d="M3 12h4l2-6 4 12 3-8 2 2h3" /></>,
    inputs: <><circle cx="6" cy="6" r="2.5" /><circle cx="18" cy="6" r="2.5" /><path d="M6 8.5v8a3 3 0 0 0 6 0v-3a3 3 0 0 1 6 0v2" /></>,
    interface: <><rect x="3" y="4" width="18" height="13" rx="2" /><path d="M8 21h8M12 17v4" /></>,
    footswitches: <><rect x="3" y="4" width="18" height="16" rx="4" /><circle cx="8" cy="12" r="2" /><circle cx="16" cy="12" r="2" /></>,
    storage: <><ellipse cx="12" cy="5" rx="8" ry="3" /><path d="M4 5v7c0 1.7 3.6 3 8 3s8-1.3 8-3V5M4 12v7c0 1.7 3.6 3 8 3s8-1.3 8-3v-7" /></>,
    about: <><circle cx="12" cy="12" r="9" /><path d="M12 11v6M12 7h.01" /></>,
  };

  return <svg viewBox="0 0 24 24" aria-hidden="true">{paths[type]}</svg>;
}

function SettingRow({ group, icon, title, description, value, status, control, disabled = false }) {
  return (
    <>
      {group && <h4 class="settings-subgroup-heading">{group}</h4>}
      <div class={`setting-row${disabled ? ' is-disabled' : ''}`}>
        <span class="setting-icon" aria-hidden="true">{icon}</span>
        <div class="setting-copy">
          <strong>{title}</strong>
          {description && <span>{description}</span>}
        </div>
        <div class="setting-value">
          {control || <span>{value}</span>}
          {status && <small>{status}</small>}
        </div>
      </div>
    </>
  );
}

function ExpressionPedalVisual({ number, raw, calibrated, meter }) {
  const level = Number.isFinite(meter) ? Math.max(0, Math.min(1, meter)) : 0;
  const angle = (level - 0.5) * 16;
  const positionText = calibrated ? `position ${Math.round(level * 100)} percent` : `raw level ${Math.round(level * 100)} percent`;

  return (
    <div class={`expression-pedal-visual${raw == null ? ' is-waiting' : ''}`} role="img" aria-label={`Expression pedal ${number}, ${raw == null ? 'waiting for Daisy' : positionText}`}>
      <svg viewBox="0 0 320 116" aria-hidden="true" focusable="false">
        <path class="expression-pedal-base" d="M48 101H272" />
        <path class="expression-pedal-support" d="m145 101 15-19 15 19" />
        <g class="expression-pedal-rocker" transform={`rotate(${angle} 160 82)`}>
          <path class="expression-pedal-rocker-shape" d="M58 73 73 62Q77 59 84 59H236Q243 59 249 66L262 73Q263 82 254 82H74Q65 82 58 73Z" />
        </g>
        <circle class="expression-pedal-hinge" cx="160" cy="82" r="5" />
      </svg>
    </div>
  );
}

function AudioJackPort({ label }) {
  return (
    <div class="audio-jack-port" role="img" aria-label={`${label} audio jack socket`}>
      <svg viewBox="0 0 112 74" aria-hidden="true" focusable="false">
        <path class="audio-jack-body" d="M17 17h78q8 0 8 8v27q0 8-8 8H17q-8 0-8-8V25q0-8 8-8Z" />
        <path class="audio-jack-bezel" d="M31 22h50q8 0 8 8v17q0 8-8 8H31q-8 0-8-8V30q0-8 8-8Z" />
        <ellipse class="audio-jack-socket" cx="56" cy="38.5" rx="17" ry="16" />
        <ellipse class="audio-jack-contact" cx="56" cy="38.5" rx="7" ry="8" />
        <path class="audio-jack-highlight" d="M36 26h40" />
      </svg>
      <span>{label}</span>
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

function describeFootswitchReadError(code) {
  if (code >= 1 && code <= 5) {
    return ({
      1: 'I²C transmit buffer error',
      2: 'I²C address not acknowledged',
      3: 'I²C data not acknowledged',
      4: 'I²C bus error',
      5: 'I²C transaction timed out',
    })[code];
  }
  if (code >= 10 && code < 20) return `I²C read returned ${code - 10} bytes`;
  if (code === 20) return 'I²C read returned no data';
  return 'No I²C failure captured yet';
}

function PreferenceSelect({ label, value, options, onChange }) {
  return (
    <CustomSelect ariaLabel={label} value={value} onChange={onChange} options={options} />
  );
}

const wait = (milliseconds) => new Promise((resolve) => window.setTimeout(resolve, milliseconds));
const EXPRESSION_DRAFTS_KEY = 'chimera.expression.calibration.v2';

function loadCalibrationDrafts() {
  const empty = { heel: null, toe: null };
  try {
    const saved = JSON.parse(window.localStorage.getItem(EXPRESSION_DRAFTS_KEY) || 'null');
    if (Array.isArray(saved)) return [saved[0] || empty, saved[1] || empty];
  } catch { /* Use the existing first-pedal calibration as the migration source. */ }
  return [loadExpressionCalibration(), empty];
}

export function SettingsSheet({
  connection,
  daisyOnline,
  sampleRate,
  cpuUsage,
  onExpressionRead,
  expressions,
  onExpressionCalibration,
  onExpressionCalibrationReset,
  uiPreferences,
  onUiPreference,
  onDaisyReconnect,
  onClose,
}) {
  const requestConfirm = useConfirmDialog();
  const [selectedSection, setSelectedSection] = useState('inputs');
  const [query, setQuery] = useState('');
  const [system, setSystem] = useState(null);
  const [systemError, setSystemError] = useState('');
  const [footswitchStatus, setFootswitchStatus] = useState(null);
  const [footswitchError, setFootswitchError] = useState('');
  const [action, setAction] = useState('');
  const [expressionReadings, setExpressionReadings] = useState([null, null]);
  const [expressionError, setExpressionError] = useState('');
  const [calibrationDrafts, setCalibrationDrafts] = useState(loadCalibrationDrafts);
  const [calibrationMessage, setCalibrationMessage] = useState('');
  const calibrationMigrationDone = useRef(false);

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
    if (selectedSection !== 'inputs') return undefined;
    let active = true;
    let timer;
    const poll = async () => {
      let delay = 120;
      try {
        const status = await getFootswitchLiveStatus();
        if (active) {
          setFootswitchStatus(status);
          setFootswitchError('');
          if (!status.available) delay = 600;
        }
      } catch (problem) {
        if (active) setFootswitchError(problem?.message || 'Footswitch status unavailable');
        delay = 800;
      }
      if (active) timer = window.setTimeout(poll, delay);
    };
    poll();
    return () => { active = false; window.clearTimeout(timer); };
  }, [selectedSection]);

  useEffect(() => {
    if (selectedSection !== 'inputs') return undefined;
    let active = true;
    let timer;
    const poll = async () => {
      try {
        const reading = await onExpressionRead();
        const readings = Array.isArray(reading?.pedals)
          ? reading.pedals
          : [{ pedal: 0, raw: reading?.raw, adc: reading?.adc }];
        if (!readings.some((item) => Number.isFinite(Number(item.raw)))) throw new Error('Expression reading unavailable');
        if (active) {
          setExpressionReadings(Array.from({ length: 2 }, (_, pedal) => {
            const item = readings.find((candidate) => Number(candidate.pedal) === pedal);
            const raw = Number(item?.raw);
            return Number.isFinite(raw)
              ? { raw: Math.max(0, Math.min(1, raw)), adc: Number(item.adc) }
              : null;
          }));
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

  useEffect(() => {
    if (!daisyOnline || !expressions?.calibrations?.length || calibrationMigrationDone.current) return;
    calibrationMigrationDone.current = true;
    const firstCalibration = expressions.calibrations.find((item) => item.pedal === 0);
    const legacy = calibrationDrafts[0];
    if (!firstCalibration?.configured && Number.isFinite(legacy?.heel) && Number.isFinite(legacy?.toe)
      && Math.abs(legacy.toe - legacy.heel) >= 0.015) {
      onExpressionCalibration?.(0, legacy.heel, legacy.toe)
        .then(() => setCalibrationMessage('Expression 1 calibration restored'))
        .catch(() => {});
    }
  }, [daisyOnline, expressions?.calibrations, calibrationDrafts, onExpressionCalibration]);

  useEffect(() => {
    if (!expressions?.calibrations?.length) return;
    setCalibrationDrafts((current) => {
      const next = [...current];
      expressions.calibrations.forEach((calibration) => {
        if (calibration.configured) next[calibration.pedal] = { heel: calibration.heel, toe: calibration.toe };
        else if (next[calibration.pedal] === undefined) next[calibration.pedal] = { heel: null, toe: null };
      });
      return next;
    });
  }, [expressions?.calibrations]);

  const saveCalibrationDrafts = (next) => {
    setCalibrationDrafts(next);
    window.localStorage.setItem(EXPRESSION_DRAFTS_KEY, JSON.stringify(next));
  };
  const captureExpressionEnd = async (pedal, end) => {
    const raw = expressionReadings[pedal]?.raw;
    if (!Number.isFinite(raw)) return;
    const next = { ...calibrationDrafts[pedal], [end]: raw };
    const other = end === 'heel' ? 'toe' : 'heel';
    if (Number.isFinite(next[other]) && Math.abs(next.heel - next.toe) < 0.015) {
      setCalibrationMessage('Move the pot farther before capturing the other end');
      return;
    }
    const updated = [...calibrationDrafts];
    updated[pedal] = next;
    saveCalibrationDrafts(updated);
    if (Number.isFinite(next.heel) && Number.isFinite(next.toe)) {
      try {
        await onExpressionCalibration?.(pedal, next.heel, next.toe);
        setCalibrationMessage(`Expression ${pedal + 1} calibration saved`);
      } catch {
        setCalibrationMessage('Calibration could not be saved to the controller');
      }
    } else {
      setCalibrationMessage(`Capture the ${other} position to finish calibration`);
    }
  };
  const resetExpressionCalibration = async (pedal) => {
    const next = [...calibrationDrafts];
    next[pedal] = { heel: null, toe: null };
    saveCalibrationDrafts(next);
    try {
      await onExpressionCalibrationReset?.(pedal);
      setCalibrationMessage(`Expression ${pedal + 1} calibration reset`);
    } catch {
      setCalibrationMessage('Calibration could not be reset on the controller');
    }
  };

  const confirmRestart = async (target) => {
    const isDaisy = target === 'daisy';
    const label = isDaisy ? 'Daisy DSP' : 'ESP32 controller';
    if (!await requestConfirm({
      title: `Restart the ${label}?`,
      message: 'Audio and controls will be briefly unavailable while it restarts.',
      confirmLabel: 'Restart',
    })) return;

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

  const expressionContent = (() => {
    const pedals = [0, 1].map((pedal) => {
      const reading = expressionReadings[pedal];
      const calibration = calibrationDrafts[pedal] || { heel: null, toe: null };
      const raw = reading?.raw;
      const hasHeel = Number.isFinite(calibration.heel);
      const hasToe = Number.isFinite(calibration.toe);
      const hasCalibration = hasHeel && hasToe && Math.abs(calibration.toe - calibration.heel) >= 0.015;
      const isCalibrating = (hasHeel || hasToe) && !hasCalibration;
      const calibrated = Number.isFinite(raw) && hasCalibration;
      const position = calibrated
        ? Math.max(0, Math.min(1, (raw - calibration.heel) / (calibration.toe - calibration.heel)))
        : null;
      return { pedal, reading, calibration, raw, calibrated, hasCalibration, isCalibrating, position, meter: position ?? raw ?? 0 };
    });
    return (
      <div class="expression-calibrations">
        {pedals.map(({ pedal, reading, calibration, raw, calibrated, hasCalibration, isCalibrating, position, meter }) => (
          <section class="expression-calibration" key={pedal} aria-labelledby={`expression-title-${pedal}`}>
            <header class="expression-readout">
              <strong id={`expression-title-${pedal}`}>EXPRESSION {pedal + 1}</strong>
            </header>
            <ExpressionPedalVisual number={pedal + 1} raw={raw} calibrated={calibrated} meter={meter} />
            <div class="expression-live-stats">
              <strong>{calibrated ? `Position ${(position * 100).toFixed(0)}%` : raw == null ? 'Waiting for Daisy' : `Raw ${(raw * 100).toFixed(1)}%`}</strong>
              <span>{raw == null ? '—' : `${(raw * 3.0).toFixed(2)} V · ADC ${reading?.adc ?? '—'}`}</span>
            </div>
            <div class="expression-calibration-meta">
              <span>{Number.isFinite(calibration.heel) ? `Heel ${(calibration.heel * 100).toFixed(1)}%` : 'Heel —'}</span>
              <span>{Number.isFinite(calibration.toe) ? `Toe ${(calibration.toe * 100).toFixed(1)}%` : 'Toe —'}</span>
            </div>
            <div class="expression-calibration-actions">
              <button type="button" class="setting-action" disabled={raw == null} onClick={() => captureExpressionEnd(pedal, 'heel')}>HEEL</button>
              <button type="button" class="setting-action" disabled={raw == null} onClick={() => captureExpressionEnd(pedal, 'toe')}>TOE</button>
              {hasCalibration
                ? <button type="button" class="expression-reset" onClick={() => resetExpressionCalibration(pedal)}>RESET</button>
                : isCalibrating && <span class="expression-calibration-progress" role="status">CALIBRATING…</span>}
            </div>
          </section>
        ))}
        {(expressionError || calibrationMessage) && <div class="expression-calibration-status" role="status">{expressionError || calibrationMessage}</div>}
      </div>
    );
  })();

  const footswitchContent = (() => {
    const pressedMask = Number(footswitchStatus?.pressedMask || 0);
    const available = footswitchStatus?.available === true;
    const consecutiveErrors = Number(footswitchStatus?.consecutiveErrors || 0);
    const readErrors = Number(footswitchStatus?.readErrors || 0);
    const message = !footswitchStatus
      ? (footswitchError || 'Checking footswitch connection…')
      : !available
        ? 'Footswitch input is unavailable. Check the switch expander connection.'
        : consecutiveErrors > 0
          ? `Footswitch bus is failing · ${consecutiveErrors} consecutive read errors`
          : readErrors > 0
            ? `Footswitches responding · ${readErrors} read errors since ESP32 start`
            : 'Input online · Press each physical switch to confirm it responds.';
    return (
      <div class="footswitch-test">
        <div class="footswitch-test-grid">
          {Array.from({ length: 4 }, (_, button) => {
            const pressed = available && Boolean(pressedMask & (1 << button));
            return (
              <div class={`footswitch-test-key${pressed ? ' is-pressed' : ''}${available ? '' : ' is-unavailable'}`} role="img" aria-label={`Footswitch ${button + 1}: ${pressed ? 'pressed' : available ? 'released' : 'unavailable'}`} key={button}>
                <span class="footswitch-switch" aria-hidden="true">
                  <span class="footswitch-test-led" />
                  <strong>{button + 1}</strong>
                </span>
                <span>FOOTSWITCH</span>
                <small>{pressed ? 'PRESSED' : available ? 'READY' : 'NO SIGNAL'}</small>
              </div>
            );
          })}
        </div>
        <div class={`footswitch-test-status${available && consecutiveErrors === 0 ? ' is-online' : ''}${consecutiveErrors > 0 ? ' has-errors' : ''}`} role="status">
          <span class="footswitch-test-status-led" aria-hidden="true" />
          {message}
        </div>
        {footswitchStatus && <div class="footswitch-test-detail">
          {`Successful reads ${footswitchStatus.successfulReads ?? 0} · Failures ${readErrors} · Latest: ${describeFootswitchReadError(Number(footswitchStatus.lastErrorCode || 0))}`}
        </div>}
      </div>
    );
  })();

  const sections = [
    {
      id: 'system', icon: 'system', title: 'System', description: 'Live device and bridge health',
      settings: [
        { icon: '●', title: 'Daisy DSP', value: connectionLabel, status: daisyOnline ? 'LIVE' : 'OFFLINE' },
        { icon: '%', title: 'DSP CPU', value: Number.isFinite(cpuUsage) ? `${Math.round(cpuUsage)}%` : 'Unavailable', status: 'LIVE' },
        { icon: 'ƒ', title: 'Sample rate', value: sampleRate ? `${sampleRate / 1000} kHz` : 'Unavailable', status: 'READ ONLY' },
        { icon: '◷', title: 'ESP32 uptime', value: formatUptime(system?.uptime_ms), status: 'LIVE' },
        { icon: '⌁', title: 'Network', value: wifi.connected
          ? `${wifi.ip || 'Online'}${Number.isFinite(wifi.rssi_dbm) ? ` · ${wifi.rssi_dbm} dBm` : ''}`
          : wifi.ip || 'Offline', status: wifi.connected ? 'CONNECTED' : 'CHECK' },
        { icon: '↔', title: 'Bridge health', value: `${bridge.commands ?? 0} cmd · ${bridge.replies ?? 0} replies`, status: `${bridge.timeouts ?? 0} timeout · ${bridge.recoveries ?? 0} recovery` },
      ],
    },
    {
      id: 'maintenance', icon: 'maintenance', title: 'Maintenance', description: 'Controlled device restart actions',
      settings: [
        {
          icon: '↻', title: 'Restart Daisy', disabled: !daisyOnline || Boolean(action),
          control: <button type="button" class="setting-action" disabled={!daisyOnline || Boolean(action)} onClick={() => confirmRestart('daisy')}>{action === 'daisy' ? 'RESTARTING…' : 'RESTART'}</button>,
          status: daisyOnline ? '' : 'DSP OFFLINE',
        },
        {
          icon: '⏻', title: 'Restart ESP32', disabled: Boolean(action),
          control: <button type="button" class="setting-action danger-action" disabled={Boolean(action)} onClick={() => confirmRestart('esp32')}>{action === 'esp32' ? 'RECONNECTING…' : 'RESTART'}</button>,
        },
      ],
    },
    {
      id: 'inputs', icon: 'inputs', title: 'Inputs', description: 'Expression pedals, footswitches, and audio jacks', settings: [],
      content: (
        <div class="settings-input-panels">
          <section class="settings-input-section" aria-labelledby="settings-expression-heading">
            <h4 id="settings-expression-heading">Expression</h4>
            {expressionContent}
          </section>
          <section class="settings-input-section" aria-labelledby="settings-footswitch-heading">
            <h4 id="settings-footswitch-heading">Footswitches</h4>
            {footswitchContent}
          </section>
          <section class="settings-input-section settings-audio-jacks" aria-labelledby="settings-audio-jacks-heading">
            <h4 id="settings-audio-jacks-heading">Audio jacks</h4>
            <div class="audio-jack-groups">
              <div class="audio-jack-group">
                <strong>INPUT</strong>
                <div><AudioJackPort label="IN 1" /><AudioJackPort label="IN 2" /></div>
              </div>
              <div class="audio-jack-group">
                <strong>OUTPUT</strong>
                <div><AudioJackPort label="OUT 1" /><AudioJackPort label="OUT 2" /></div>
              </div>
            </div>
          </section>
        </div>
      ),
    },
    {
      id: 'interface', icon: 'interface', title: 'Interface', description: 'Preferences stored only in this browser',
      settings: [
        {
          icon: '◐', title: 'Theme',
          control: <PreferenceSelect label="Theme" value={uiPreferences.theme} onChange={(value) => onUiPreference('theme', value)} options={[["system", "System"], ["light", "Light"], ["dark", "Dark · Graphite"], ["navy", "Navy"], ["aquamarine", "Aquamarine"], ["desert", "Desert"]]} />,
        },
        {
          icon: '▤', title: 'Interface style',
          control: <PreferenceSelect label="Interface style" value={uiPreferences.style} onChange={(value) => onUiPreference('style', value)} options={[["classic", "Classic"], ["neo-brutalist", "Neo-Brutalist"]]} />,
        },
        {
          icon: '≈', title: 'Motion',
          control: <PreferenceSelect label="Motion" value={uiPreferences.motion} onChange={(value) => onUiPreference('motion', value)} options={[["system", "System"], ["normal", "Normal"], ["reduced", "Reduced"]]} />,
        },
        {
          icon: '▦', title: 'Density',
          control: <PreferenceSelect label="Density" value={uiPreferences.density} onChange={(value) => onUiPreference('density', value)} options={[["comfortable", "Comfortable"], ["compact", "Compact"]]} />,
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
  const sectionsById = Object.fromEntries(sections.map((section) => [section.id, section]));
  const mergedSystemSettings = [
    ...sectionsById.system.settings,
    ...sectionsById.maintenance.settings.map((setting, index) => ({ ...setting, group: index === 0 ? 'Maintenance' : undefined })),
    ...sectionsById.storage.settings.map((setting, index) => ({ ...setting, group: index === 0 ? 'Storage' : undefined })),
  ];
  const menuSections = [
    sectionsById.inputs,
    sectionsById.interface,
    { ...sectionsById.system, settings: mergedSystemSettings },
    sectionsById.about,
  ];
  const normalizedQuery = query.trim().toLowerCase();
  const visibleSections = normalizedQuery
    ? menuSections.map((section) => ({
      ...section,
      settings: section.settings.filter((setting) => `${setting.group || ''} ${setting.title} ${setting.description || ''}`.toLowerCase().includes(normalizedQuery)),
    })).filter((section) => section.settings.length || (section.content && `${section.title} ${section.description || ''}`.toLowerCase().includes(normalizedQuery)))
    : menuSections.filter((section) => section.id === selectedSection);

  return (
    <Sheet
      title="Settings"
      onClose={onClose}
      className="settings-sheet"
      actions={<SheetCloseButton onClick={onClose} label="Close settings" />}
    >
      <div class="settings-workspace">
        <aside class="settings-sidebar">
          <h2 class="settings-sidebar-title">Settings</h2>
          <label class="settings-search">
            <span aria-hidden="true">⌕</span>
            <input type="search" value={query} onInput={(event) => setQuery(event.currentTarget.value)} placeholder="Search settings" aria-label="Search settings" />
          </label>
          <nav aria-label="Settings categories">
            {menuSections.map((section) => (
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
            <section class={`settings-group${section.id === 'inputs' ? ' settings-input-group' : ''}`} aria-labelledby={`${section.id}-settings-title`} key={section.id}>
              <header><span class="settings-category-icon"><SettingsCategoryIcon type={section.icon} /></span><div><h3 id={`${section.id}-settings-title`}>{section.title}</h3></div></header>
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

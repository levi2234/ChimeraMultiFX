import { effectColor, effectGlyph, effectLabel, groupEffectsByType } from '../effects.js';
import { ParameterKnob } from './ParameterKnob.jsx';
import { useEffect, useState } from 'preact/hooks';
import { assignFootswitch, getFootswitches, getSystemStatus, restartDaisy, restartEsp32 } from '../protocol/SystemApi.js';

function Sheet({ title, eyebrow, onClose, children, className = '', style, actions = null }) {
  const layerClass = className.includes('cortex-library-sheet')
    ? 'sheet-layer is-left-drawer'
    : `sheet-layer${className.includes('settings-sheet') ? ' is-full-screen' : ''}`;

  return (
    <div class={layerClass} role="presentation">
      <button class="sheet-backdrop" type="button" onClick={onClose} aria-label="Close panel" />
      <section class={`bottom-sheet ${className}`} style={style} role="dialog" aria-modal="true" aria-label={title}>
        <header class="sheet-header">
          <div><small>{eyebrow}</small><h2>{title}</h2></div>
          {actions && <div class="sheet-header-actions">{actions}</div>}
        </header>
        {children}
      </section>
    </div>
  );
}

function SettingsCategoryIcon({ type }) {
  const paths = {
    system: <><rect x="7" y="7" width="10" height="10" rx="2" /><path d="M9 2v3M15 2v3M9 19v3M15 19v3M2 9h3M2 15h3M19 9h3M19 15h3" /></>,
    maintenance: <><path d="M14.7 6.3a4 4 0 0 0-5 5L3 18l3 3 6.7-6.7a4 4 0 0 0 5-5l-2.5 2.5-3-3z" /></>,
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
  uiPreferences,
  lanes,
  onUiPreference,
  onDaisyReconnect,
  onClose,
}) {
  const [selectedSection, setSelectedSection] = useState('system');
  const [query, setQuery] = useState('');
  const [system, setSystem] = useState(null);
  const [systemError, setSystemError] = useState('');
  const [footswitches, setFootswitches] = useState(null);
  const [savingFootswitch, setSavingFootswitch] = useState(null);
  const [action, setAction] = useState('');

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

  const refreshFootswitches = async () => {
    try {
      setFootswitches(await getFootswitches());
    } catch (problem) {
      setSystemError(problem?.message || 'Footswitch settings unavailable');
    }
  };

  useEffect(() => {
    refreshSystem();
    refreshFootswitches();
    const timer = window.setInterval(refreshSystem, 5000);
    return () => window.clearInterval(timer);
  }, []);

  const saveFootswitch = async (button, target) => {
    const [lane, slot] = target === 'off' ? [-1, -1] : target.split(':').map(Number);
    setSavingFootswitch(button);
    setSystemError('');
    try {
      await assignFootswitch(button, lane, slot);
      await refreshFootswitches();
    } catch (problem) {
      setSystemError(problem?.message || 'Could not save footswitch assignment');
    } finally {
      setSavingFootswitch(null);
    }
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
  const effectTargets = (lanes || []).flatMap((lane) => lane.effects.map((effect) => ({
    value: `${lane.lane}:${effect.slot}`,
    label: `Lane ${lane.lane + 1} · ${effectLabel(effect.name)} (${effect.enabled ? 'on' : 'bypassed'})`,
  })));
  const assignmentFor = (button) => footswitches?.assignments?.find((item) => item.button === button);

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
      id: 'footswitches', icon: 'footswitches', title: 'Footswitches', description: 'Assign each MCP23017 button to toggle one effect',
      settings: Array.from({ length: 4 }, (_, button) => {
        const assigned = assignmentFor(button);
        const selectedValue = assigned?.lane >= 0 && assigned?.slot >= 0 ? `${assigned.lane}:${assigned.slot}` : 'off';
        const targetExists = selectedValue === 'off' || effectTargets.some((target) => target.value === selectedValue);
        return {
          icon: String(button + 1),
          title: `Footswitch ${button + 1}`,
          description: targetExists ? 'Press once to toggle the assigned effect on or bypassed' : 'The assigned effect slot no longer exists; choose a new target',
          control: (
            <select
              aria-label={`Footswitch ${button + 1} assignment`}
              value={selectedValue}
              disabled={savingFootswitch !== null}
              onChange={(event) => saveFootswitch(button, event.currentTarget.value)}
            >
              <option value="off">Unassigned</option>
              {!targetExists && <option value={selectedValue}>Missing: lane {assigned.lane + 1}, slot {assigned.slot + 1}</option>}
              {effectTargets.map((target) => <option value={target.value} key={target.value}>{target.label}</option>)}
            </select>
          ),
          status: savingFootswitch === button ? 'SAVING…' : footswitches?.available ? `MCP23017 · 0x${Number(footswitches.address).toString(16).padStart(2, '0').toUpperCase()}` : 'HARDWARE OFFLINE',
          disabled: !footswitches,
        };
      }),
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
      id: 'interface', icon: 'interface', title: 'Interface', description: 'Preferences stored only in this browser',
      settings: [
        {
          icon: '◐', title: 'Theme', description: 'Follow the device or choose a light or dark appearance',
          control: <PreferenceSelect label="Theme" value={uiPreferences.theme} onChange={(value) => onUiPreference('theme', value)} options={[["system", "System"], ["light", "Light"], ["dark", "Dark"]]} />,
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
    })).filter((section) => section.settings.length)
    : sections.filter((section) => section.id === selectedSection);

  return (
    <Sheet
      title="Settings"
      eyebrow="CHIMERA SYSTEM"
      onClose={onClose}
      className="settings-sheet"
      actions={<button type="button" class="settings-done" onClick={onClose}>DONE</button>}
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
                <div><strong>{section.title}</strong><small>{section.settings.length} settings</small></div>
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
            </section>
          ))}
          {!visibleSections.length && <div class="settings-empty"><strong>No settings found</strong><span>Try a different search term.</span></div>}
          <p class="settings-note">Unavailable hardware features remain visible and are marked planned.</p>
        </div>
      </div>
    </Sheet>
  );
}

export function EffectLibrarySheet({ lane, effects, onChoose, onClose }) {
  const groupedEffects = groupEffectsByType(effects);
  const [selectedType, setSelectedType] = useState(groupedEffects[0]?.id);
  const selectedGroup = groupedEffects.find((group) => group.id === selectedType) || groupedEffects[0];

  return (
    <Sheet title="Effects" eyebrow={`LANE ${lane + 1}`} onClose={onClose} className="library-sheet cortex-library-sheet">
      <div class="cortex-library">
        <nav class="cortex-category-rail" aria-label="Effect categories">
          {groupedEffects.map((group) => (
            <button
              type="button"
              class={`cortex-category ${group.id === selectedGroup?.id ? 'is-selected' : ''}`}
              style={{ '--effect-color': effectColor(group.effects[0]) }}
              onClick={() => setSelectedType(group.id)}
              aria-label={group.label}
              aria-pressed={group.id === selectedGroup?.id}
              key={group.id}
            >
              <span aria-hidden="true">{effectGlyph(group.effects[0])}</span>
            </button>
          ))}
        </nav>
        <section class="cortex-effect-browser" aria-label={`${selectedGroup?.label || 'Effect'} list`}>
          <header class="cortex-tabs">
            <button type="button" class="is-selected">{selectedGroup?.label || 'Effects'}</button>
          </header>
          <div class="cortex-effect-list">
            {selectedGroup?.effects.map((name) => (
              <button type="button" class="cortex-effect-option" style={{ '--effect-color': effectColor(name) }} onClick={() => onChoose(name)} key={name}>
                <span>{effectLabel(name)}</span>
              </button>
            ))}
          </div>
        </section>
      </div>
    </Sheet>
  );
}

export function ParameterSheet({ selection, effect, metadata, onSet, onBypass, onRemove, onClose }) {
  if (!effect) return null;
  const params = effect.params || {};
  return (
    <Sheet
      title={effectLabel(effect.name)}
      eyebrow={`LANE ${selection.lane + 1} · SLOT ${selection.slot + 1}`}
      onClose={onClose}
      className="parameter-sheet"
      style={{ '--effect-color': effectColor(effect.name) }}
      actions={(
        <div class="sheet-actions">
          <button type="button" class={effect.enabled ? 'active-action' : ''} onClick={() => onBypass(!effect.enabled)}>
            {effect.enabled ? 'BYPASS' : 'ENABLE'}
          </button>
          <button type="button" class="danger-action" onClick={onRemove}>REMOVE</button>
        </div>
      )}
    >
      {!metadata && <div class="sheet-loading">Loading parameters…</div>}
      <div class="parameter-grid">
        {Object.entries(metadata?.params || {}).map(([name, info]) => (
          <ParameterKnob
            key={name}
            name={name}
            value={params[name] ?? info.default}
            info={info}
            onCommit={onSet}
          />
        ))}
      </div>
    </Sheet>
  );
}

function routeLabel(value) {
  if (value === 'mix') return 'Input mix';
  if (value === 'both') return 'Both outputs';
  if (value === 'none') return 'No output';
  const match = value.match(/^(in|out|lane)(\d+)$/);
  if (!match) return value;
  const [, type, index] = match;
  if (type === 'in') return `Input ${index}`;
  if (type === 'out') return `Output ${index}`;
  return `Lane ${Number(index) + 1}`;
}

function ChoiceGroup({ label, hint, values, selected, onSelect }) {
  return (
    <fieldset class="choice-group">
      <legend>{label}</legend>
      <p>{hint}</p>
      <div class="route-choices">
        {values.map((value) => (
          <button
            type="button"
            class={value === selected ? 'is-selected' : ''}
            onClick={() => onSelect(value)}
            aria-pressed={value === selected}
            key={value}
          >
            <span>{routeLabel(value)}</span>
            {value === selected && <b aria-hidden="true">✓</b>}
          </button>
        ))}
      </div>
    </fieldset>
  );
}

function LaneLevel({ value, onLevel }) {
  const [draft, setDraft] = useState(Number(value));
  useEffect(() => setDraft(Number(value)), [value]);
  const percentage = Math.round(draft * 100);

  return (
    <section class="lane-level" aria-labelledby="lane-level-title">
      <header>
        <div>
          <strong id="lane-level-title">Lane level</strong>
          <span>Unity gain is 100%</span>
        </div>
        <output>{percentage}%</output>
      </header>
      <div class="level-control">
        <span aria-hidden="true">0%</span>
        <input
          type="range"
          min="0"
          max="1.5"
          step="0.01"
          value={draft}
          style={{ '--level-progress': `${(draft / 1.5) * 100}%` }}
          onInput={(event) => setDraft(Number(event.currentTarget.value))}
          onChange={(event) => onLevel(event.currentTarget.value)}
          aria-label="Lane output level"
        />
        <span aria-hidden="true">150%</span>
      </div>
      <button type="button" class="unity-action" onClick={() => { setDraft(1); onLevel(1); }}>SET TO 100%</button>
    </section>
  );
}

export function RouteSheet({ lane, info, onRoute, onLevel, onClear, onClose }) {
  return (
    <Sheet
      title={`Lane ${lane.lane + 1}`}
      eyebrow="SIGNAL ROUTING"
      onClose={onClose}
      className="route-sheet"
      actions={<button type="button" class="route-done" onClick={onClose}>DONE</button>}
    >
      <div class="route-layout">
        <div class="route-flow">
          <ChoiceGroup
            label="1 · Source"
            hint="Choose what feeds this lane"
            values={info.inputs}
            selected={lane.input}
            onSelect={(input) => onRoute(input, lane.output)}
          />
          <div class="route-flow-arrow" aria-hidden="true">→</div>
          <ChoiceGroup
            label="2 · Destination"
            hint="Choose where this lane is heard"
            values={info.outputs}
            selected={lane.output}
            onSelect={(output) => onRoute(lane.input, output)}
          />
        </div>
        <LaneLevel value={lane.level} onLevel={onLevel} />
        <div class="clear-lane-zone">
          <div><strong>Clear effects</strong><span>Remove every effect from this lane.</span></div>
          <button type="button" class="clear-lane danger-action" onClick={onClear}>CLEAR LANE</button>
        </div>
      </div>
    </Sheet>
  );
}

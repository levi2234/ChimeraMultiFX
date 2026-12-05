import { effectColor, effectGlyph, effectLabel, groupEffectsByType } from '../effects.js';
import { ParameterKnob } from './ParameterKnob.jsx';
import { useEffect, useState } from 'preact/hooks';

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
    audio: <><path d="M3 12h3l2-6 4 12 3-9 2 3h4" /></>,
    control: <><path d="M4 6h7M15 6h5M4 12h3M11 12h9M4 18h10M18 18h2" /><circle cx="13" cy="6" r="2" /><circle cx="9" cy="12" r="2" /><circle cx="16" cy="18" r="2" /></>,
    interface: <><rect x="3" y="4" width="18" height="13" rx="2" /><path d="M8 21h8M12 17v4" /></>,
    device: <><rect x="7" y="7" width="10" height="10" rx="2" /><path d="M9 2v3M15 2v3M9 19v3M15 19v3M2 9h3M2 15h3M19 9h3M19 15h3" /></>,
  };

  return <svg viewBox="0 0 24 24" aria-hidden="true">{paths[type]}</svg>;
}

function SettingRow({ icon, title, description, value, status }) {
  return (
    <div class="setting-row">
      <span class="setting-icon" aria-hidden="true">{icon}</span>
      <div class="setting-copy">
        <strong>{title}</strong>
        <span>{description}</span>
      </div>
      <div class="setting-value">
        <span>{value}</span>
        {status && <small>{status}</small>}
      </div>
    </div>
  );
}

export function SettingsSheet({ connection, daisyOnline, sampleRate, onClose }) {
  const [selectedSection, setSelectedSection] = useState('audio');
  const [query, setQuery] = useState('');
  const connectionLabel = daisyOnline
    ? (connection === 'websocket' ? 'WebSocket' : 'HTTP')
    : 'Offline';
  const sections = [
    {
      id: 'audio', icon: 'audio', title: 'Audio', description: 'Engine quality and response',
      settings: [
        { icon: '◫', title: 'Sample rate', description: 'DSP processing frequency', value: sampleRate ? `${sampleRate / 1000} kHz` : '48 kHz', status: 'DEVICE' },
        { icon: '≈', title: 'Latency mode', description: 'Balance response and stability', value: 'Low', status: 'PLANNED' },
      ],
    },
    {
      id: 'control', icon: 'control', title: 'Control', description: 'Pedal and external control',
      settings: [
        { icon: '↗', title: 'Tap tempo', description: 'Global tempo source', value: 'Pedal', status: 'PLANNED' },
        { icon: '⌁', title: 'MIDI channel', description: 'Incoming control channel', value: 'Omni', status: 'PLANNED' },
      ],
    },
    {
      id: 'interface', icon: 'interface', title: 'Interface', description: 'Display and interaction',
      settings: [
        { icon: '☼', title: 'Brightness', description: 'Pedal and display intensity', value: '80%', status: 'PLANNED' },
        { icon: '◉', title: 'Wake lock', description: 'Keep the control surface awake', value: 'On', status: 'PLANNED' },
      ],
    },
    {
      id: 'device', icon: 'device', title: 'Device', description: 'Connection and maintenance',
      settings: [
        { icon: '●', title: 'DSP connection', description: 'Current transport status', value: connectionLabel, status: daisyOnline ? 'LIVE' : 'CHECK' },
        { icon: 'i', title: 'System info', description: 'Firmware, storage and diagnostics', value: 'View', status: 'PLANNED' },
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
          {visibleSections.map((section) => (
            <section class="settings-group" aria-labelledby={`${section.id}-settings-title`} key={section.id}>
              <header><span class="settings-category-icon"><SettingsCategoryIcon type={section.icon} /></span><div><h3 id={`${section.id}-settings-title`}>{section.title}</h3><p>{section.description}</p></div></header>
              {section.settings.map((setting) => <SettingRow {...setting} key={setting.title} />)}
            </section>
          ))}
          {!visibleSections.length && <div class="settings-empty"><strong>No settings found</strong><span>Try a different search term.</span></div>}
          <p class="settings-note">Settings marked planned are an interface preview and do not change the device yet.</p>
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

import { effectColor, effectGlyph, effectLabel, groupEffectsByType } from '../effects.js';
import { ParameterKnob } from './ParameterKnob.jsx';
import { useEffect, useState } from 'preact/hooks';

function Sheet({ title, eyebrow, onClose, children, className = '', style, actions = null }) {
  const layerClass = className.includes('cortex-library-sheet') ? 'sheet-layer is-left-drawer' : 'sheet-layer';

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

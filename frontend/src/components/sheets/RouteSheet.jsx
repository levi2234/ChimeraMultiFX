import { useEffect, useState } from 'preact/hooks';
import { Sheet } from './Sheet.jsx';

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

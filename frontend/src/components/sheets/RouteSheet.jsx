import { useEffect, useState } from 'preact/hooks';
import { Sheet } from './Sheet.jsx';
import { endpointRouteLabel, inputFeedsEarlierLane, routeChoiceLabel } from '../../routing.js';

const LANE_ACCENTS = ['#ff7773', '#edcb45', '#6395aa', '#55b795'];

function choiceLabel(value, side) {
  if (value === 'none') return side === 'input' ? 'No input' : 'Internal only';
  if (value === 'in1') return 'Input 1';
  if (value === 'in2') return 'Input 2';
  if (value === 'mix') return 'Input 1 & 2';
  if (value === 'out1') return 'Output 1';
  if (value === 'out2') return 'Output 2';
  if (value === 'both') return 'Outputs 1 & 2';
  return routeChoiceLabel(value, side);
}

function ChoiceGroup({ index, label, values, selected, side, onSelect }) {
  return (
    <section class="route-section">
      <header class="route-section-heading">
          <span aria-hidden="true">{index}</span><strong>{label}</strong>
      </header>
      <div class="route-choices" role="group" aria-label={label}>
        {values.map((value) => (
          <button
            type="button"
            class={`route-choice${value === selected ? ' is-selected' : ''}`}
            onClick={() => onSelect(value)}
            aria-pressed={value === selected}
            key={value}
          >
            <span class="route-choice-label">{choiceLabel(value, side)}</span>
            {value === selected && <b aria-hidden="true">✓</b>}
          </button>
        ))}
      </div>
    </section>
  );
}

function outputLabel(output) {
  return output === 'none' ? 'Internal only' : endpointRouteLabel('output', output);
}

function SplitSummary({ lane, pairedLane }) {
  if (pairedLane) {
    const shared = lane.split_slot === 0 ? 'SPLIT AT INPUT' : `SHARED THROUGH ${lane.split_slot} EFFECT${lane.split_slot === 1 ? '' : 'S'}`;
    return (
      <div class="route-split-summary" aria-label={`Shared signal through ${shared}; FX ${lane.lane + 1} to ${outputLabel(lane.output)}, FX ${pairedLane.lane + 1} to ${outputLabel(pairedLane.output)}`}>
        <span>{shared}:</span>
        <div><strong>FX {lane.lane + 1}</strong><i aria-hidden="true">→</i><b>{outputLabel(lane.output)}</b></div>
        <div><strong>FX {pairedLane.lane + 1}</strong><i aria-hidden="true">→</i><b>{outputLabel(pairedLane.output)}</b></div>
      </div>
    );
  }
  return null;
}

function SplitControl({ lane, branchLane, onSplit, onUnsplit }) {
  const enabled = lane.split_slot >= 0;
  const initialSlot = Math.min(3, lane.effects.length);
  return (
    <section class={`parallel-routing ${enabled ? 'is-enabled' : ''}`} aria-labelledby="parallel-routing-title">
      <header>
        <div>
          <strong id="parallel-routing-title">Split to FX {branchLane.lane + 1}</strong>
        </div>
        {enabled
          ? <button type="button" class="parallel-toggle is-enabled" onClick={onUnsplit}>REMOVE</button>
          : <button type="button" class="parallel-toggle" onClick={() => onSplit(initialSlot)}>ADD SPLIT</button>}
      </header>
      {enabled && (
        <label class="split-position">
          <span>Shared effects</span>
          <select value={lane.split_slot} onChange={(event) => onSplit(Number(event.currentTarget.value))}>
            {Array.from({ length: lane.effects.length + 1 }, (_, slot) => (
              <option value={slot} key={slot}>
                {slot === 0 ? 'None · split at input' : `${slot} effect${slot === 1 ? '' : 's'}`}
              </option>
            ))}
          </select>
        </label>
      )}
    </section>
  );
}

function SharedSource({ parentLane, onEditSplit }) {
  return (
    <div class="shared-source">
      <strong>Shared from FX {parentLane + 1}</strong>
      <button type="button" onClick={onEditSplit}>EDIT SPLIT</button>
    </div>
  );
}

function LaneGain({ index, label, value, maximum, onChange }) {
  const [draft, setDraft] = useState(Number(value));
  useEffect(() => setDraft(Number(value)), [value]);
  const percentage = Math.round(draft * 100);
  return (
    <section class="lane-level">
      <header class="route-section-heading">
        <div><span>{index}</span><strong>{label}</strong></div>
        <output>{percentage}%</output>
      </header>
      <div class="route-volume-slider">
        <input
          type="range"
          min="0"
          max={maximum}
          step="0.01"
          value={draft}
          style={{ '--level-progress': `${(draft / maximum) * 100}%` }}
          onInput={(event) => setDraft(Number(event.currentTarget.value))}
          onChange={(event) => onChange(Number(event.currentTarget.value))}
          aria-label={label}
          aria-valuetext={`${percentage}%`}
        />
      </div>
    </section>
  );
}

function ClearLane({ lane, onClear }) {
  return <button type="button" class="clear-lane danger-action" onClick={onClear} aria-label={`Clear all effects in FX ${lane + 1}`}>CLEAR FX {lane + 1}</button>;
}

export function InputSheet({ lane, allLanes, info, onRoute, onInputLevel, onEditPair, onClose }) {
  const inputs = (info.inputs || []).filter((input) => inputFeedsEarlierLane(input, lane.lane));
  const splitParent = lane.lane % 2 === 1 && allLanes[lane.lane - 1]?.split_slot >= 0
    ? lane.lane - 1
    : -1;
  return (
    <Sheet
      title={`FX ${lane.lane + 1} Input`}
      eyebrow={`FX ${lane.lane + 1}`}
      onClose={onClose}
      className="route-sheet input-route-sheet"
      style={{ '--route-accent': LANE_ACCENTS[lane.lane] }}
      actions={<button type="button" class="route-done" onClick={onClose}>DONE</button>}
    >
      <div class="route-layout compact-route-layout">
        <div class="route-control-stack">
          {splitParent >= 0
            ? <SharedSource parentLane={splitParent} onEditSplit={() => onEditPair(splitParent)} />
            : <ChoiceGroup
              index="01"
              label="Input source"
              side="input"
              values={inputs}
              selected={lane.input}
              onSelect={onRoute}
            />}
          <LaneGain
            index="02"
            label="Input volume"
            value={lane.input_level ?? 1}
            maximum={2}
            onChange={onInputLevel}
          />
        </div>
      </div>
    </Sheet>
  );
}

export function OutputSheet({ lane, allLanes, info, onRoute, onSplit, onUnsplit, onLevel, onClear, onClose }) {
  const branchLane = lane.lane % 2 === 0 ? allLanes[lane.lane + 1] : null;
  return (
    <Sheet
      title={`FX ${lane.lane + 1} Output`}
      eyebrow={`FX ${lane.lane + 1}`}
      onClose={onClose}
      className="route-sheet output-route-sheet"
      style={{ '--route-accent': LANE_ACCENTS[lane.lane] }}
      actions={<button type="button" class="route-done" onClick={onClose}>DONE</button>}
    >
      <div class="route-layout compact-route-layout">
        <div class="route-control-stack">
          <ChoiceGroup
            index="01"
            label="Output destination"
            side="output"
            values={info.outputs}
            selected={lane.output}
            onSelect={onRoute}
          />
          <LaneGain
            index="02"
            label="Output volume"
            value={lane.level}
            maximum={1.5}
            onChange={onLevel}
          />
        </div>
        {lane.lane % 2 === 0 && branchLane && (
          <SplitControl
            lane={lane}
            branchLane={branchLane}
            onSplit={onSplit}
            onUnsplit={onUnsplit}
          />
        )}
        {lane.lane % 2 === 0 && lane.split_slot >= 0 && branchLane && (
          <SplitSummary lane={lane} pairedLane={branchLane} />
        )}
        <div class="route-sheet-actions"><ClearLane lane={lane.lane} onClear={onClear} /></div>
      </div>
    </Sheet>
  );
}

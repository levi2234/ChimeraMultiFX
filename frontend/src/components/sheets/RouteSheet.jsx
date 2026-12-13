import { useEffect, useState } from 'preact/hooks';
import { Sheet, SheetCloseButton } from './Sheet.jsx';
import { inputFeedsEarlierLane, routeChoiceLabel } from '../../routing.js';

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

function ChoiceGroup({ label, values, selected, side, onSelect }) {
  return (
    <section class="route-section">
      <header class="route-section-heading">
        <strong>{label}</strong>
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
            {value === selected && <b aria-hidden="true"></b>}
          </button>
        ))}
      </div>
    </section>
  );
}

function SharedSource({ parentLane }) {
  return (
    <div class="shared-source">
      <strong>Shared from Lane {parentLane + 1}</strong>
    </div>
  );
}

function LaneGain({ label, value, maximum, onChange }) {
  const [draft, setDraft] = useState(Number(value));
  useEffect(() => setDraft(Number(value)), [value]);
  const percentage = Math.round(draft * 100);
  return (
    <section class="lane-level">
      <header class="route-section-heading">
        <strong>{label}</strong>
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
  return (
    <button type="button" class="clear-lane" onClick={onClear} aria-label={`Clear all effects in Lane ${lane + 1}`}>
      <svg viewBox="0 0 20 20" aria-hidden="true"><path d="M4 6h12m-10 0 .7 10h6.6L14 6M8 6V4h4v2m-3 3v4m2-4v4" /></svg>
      <span>Clear lane {lane + 1}</span>
    </button>
  );
}

export function InputSheet({ lane, allLanes, info, onRoute, onInputLevel, onClose }) {
  const inputs = (info.inputs || []).filter((input) => inputFeedsEarlierLane(input, lane.lane));
  const splitParent = lane.lane % 2 === 1 && allLanes[lane.lane - 1]?.split_slot >= 0
    ? lane.lane - 1
    : -1;
  return (
    <Sheet
      title={`Lane ${lane.lane + 1} Input`}
      onClose={onClose}
      className="route-sheet input-route-sheet"
      style={{ '--route-accent': LANE_ACCENTS[lane.lane] }}
      actions={<SheetCloseButton onClick={onClose} label={`Close lane ${lane.lane + 1} input`} />}
    >
      <div class="route-layout compact-route-layout">
        <div class="route-control-stack">
          {splitParent >= 0
            ? <SharedSource parentLane={splitParent} />
            : <ChoiceGroup
              label="Input source"
              side="input"
              values={inputs}
              selected={lane.input}
              onSelect={onRoute}
            />}
          <LaneGain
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

export function OutputSheet({ lane, info, onRoute, onLevel, onClear, onClose }) {
  return (
    <Sheet
      title={`Lane ${lane.lane + 1} Output`}
      onClose={onClose}
      className="route-sheet output-route-sheet"
      style={{ '--route-accent': LANE_ACCENTS[lane.lane] }}
      actions={<SheetCloseButton onClick={onClose} label={`Close lane ${lane.lane + 1} output`} />}
    >
      <div class="route-layout compact-route-layout">
        <div class="route-control-stack">
          <ChoiceGroup
            label="Output destination"
            side="output"
            values={info.outputs}
            selected={lane.output}
            onSelect={onRoute}
          />
          <LaneGain
            label="Output volume"
            value={lane.level}
            maximum={1.5}
            onChange={onLevel}
          />
        </div>
        <div class="route-sheet-actions"><ClearLane lane={lane.lane} onClear={onClear} /></div>
      </div>
    </Sheet>
  );
}

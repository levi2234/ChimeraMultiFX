import { useEffect, useState } from 'preact/hooks';
import { Sheet } from './Sheet.jsx';
import { endpointRouteLabel, inputFeedsEarlierLane, routeChoiceLabel } from '../../routing.js';

function ChoiceGroup({ label, hint, values, selected, side, onSelect }) {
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
            <span>{routeChoiceLabel(value, side)}</span>
            {value === selected && <b aria-hidden="true">✓</b>}
          </button>
        ))}
      </div>
    </fieldset>
  );
}

function outputLabel(output) {
  return output === 'none' ? 'Internal only' : endpointRouteLabel('output', output);
}

function RouteSummary({ lane, allLanes, side }) {
  const splitParent = lane.lane % 2 === 1 && allLanes[lane.lane - 1]?.split_slot >= 0
    ? lane.lane - 1
    : -1;
  const pairedLane = lane.lane % 2 === 0 ? allLanes[lane.lane + 1] : null;

  if (side === 'input') {
    const source = splitParent >= 0 ? `SPLIT FROM FX ${splitParent + 1}` : endpointRouteLabel('input', lane.input);
    return (
      <div class="route-summary" aria-label={`Signal input: ${source} into FX ${lane.lane + 1}`}>
        <span>{source}</span><i aria-hidden="true">→</i><strong>FX {lane.lane + 1} INPUT</strong>
      </div>
    );
  }

  if (lane.lane % 2 === 0 && lane.split_slot >= 0 && pairedLane) {
    const shared = lane.split_slot === 0 ? 'SPLIT AT INPUT' : `SHARED THROUGH ${lane.split_slot} EFFECT${lane.split_slot === 1 ? '' : 'S'}`;
    return (
      <div class="route-summary is-parallel" aria-label={`Shared signal through ${shared}; FX ${lane.lane + 1} to ${outputLabel(lane.output)}, FX ${pairedLane.lane + 1} to ${outputLabel(pairedLane.output)}`}>
        <span>{shared}</span>
        <div><strong>FX {lane.lane + 1}</strong><i aria-hidden="true">→</i><b>{outputLabel(lane.output)}</b></div>
        <div><strong>FX {pairedLane.lane + 1}</strong><i aria-hidden="true">→</i><b>{outputLabel(pairedLane.output)}</b></div>
      </div>
    );
  }

  const source = splitParent >= 0 ? `FROM FX ${splitParent + 1} SPLIT` : `FX ${lane.lane + 1}`;
  return (
    <div class="route-summary" aria-label={`Signal output: ${source} to ${outputLabel(lane.output)}`}>
      <strong>{source}</strong><i aria-hidden="true">→</i><span>{outputLabel(lane.output)}</span>
    </div>
  );
}

function SplitControl({ lane, branchLane, onSplit, onUnsplit }) {
  const enabled = lane.split_slot >= 0;
  const initialSlot = Math.min(3, lane.effects.length);
  return (
    <section class={`parallel-routing ${enabled ? 'is-enabled' : ''}`} aria-labelledby="parallel-routing-title">
      <header>
        <div>
          <strong id="parallel-routing-title">Split to FX {branchLane.lane + 1}</strong>
          <span>Share effects before the split; route each side separately.</span>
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
      <div><strong>Shared from FX {parentLane + 1}</strong><span>This lane starts after its paired split point.</span></div>
      <button type="button" onClick={onEditSplit}>EDIT SPLIT</button>
    </div>
  );
}

function LaneGain({ label, hint, value, maximum, onChange }) {
  const [draft, setDraft] = useState(Number(value));
  useEffect(() => setDraft(Number(value)), [value]);
  const percentage = Math.round(draft * 100);
  const maximumPercentage = Math.round(maximum * 100);
  const reset = () => {
    setDraft(1);
    onChange(1);
  };

  return (
    <section class="lane-level" aria-label={label}>
      <header>
        <div><strong>{label}</strong><span>{hint}</span></div>
        <output>{percentage}%</output>
      </header>
      <div class="level-control">
        <span>0%</span>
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
        />
        <span>{maximumPercentage}%</span>
      </div>
      {percentage !== 100 && <button type="button" class="unity-action" onClick={reset}>RESET TO 100%</button>}
    </section>
  );
}

function ClearLane({ lane, onClear }) {
  return (
    <div class="clear-lane-zone">
      <div><strong>Clear effects</strong><span>Remove every effect from FX {lane + 1}.</span></div>
      <button type="button" class="clear-lane danger-action" onClick={onClear}>CLEAR</button>
    </div>
  );
}

export function InputSheet({ lane, allLanes, info, onRoute, onInputLevel, onEditPair, onClose }) {
  const inputs = (info.inputs || []).filter((input) => inputFeedsEarlierLane(input, lane.lane));
  const splitParent = lane.lane % 2 === 1 && allLanes[lane.lane - 1]?.split_slot >= 0
    ? lane.lane - 1
    : -1;
  return (
    <Sheet
      title={`FX ${lane.lane + 1} Input`}
      eyebrow="SIGNAL SOURCE"
      onClose={onClose}
      className="route-sheet input-route-sheet"
      actions={<button type="button" class="route-done" onClick={onClose}>DONE</button>}
    >
      <div class="route-layout compact-route-layout">
        <RouteSummary lane={lane} allLanes={allLanes} side="input" />
        <div class="route-control-stack">
          {splitParent >= 0
            ? <SharedSource parentLane={splitParent} onEditSplit={() => onEditPair(splitParent)} />
            : <ChoiceGroup
              label="Input source"
              hint="Choose a hardware input or an earlier FX lane."
              side="input"
              values={inputs}
              selected={lane.input}
              onSelect={onRoute}
            />}
          <LaneGain
            label="Input volume"
            hint="Before this lane’s effects · unity is 100%."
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
  const branchParent = lane.lane % 2 === 1 && allLanes[lane.lane - 1]?.split_slot >= 0
    ? lane.lane - 1
    : -1;
  const branchLane = lane.lane % 2 === 0 ? allLanes[lane.lane + 1] : null;
  return (
    <Sheet
      title={`FX ${lane.lane + 1} Output`}
      eyebrow="DESTINATION & LEVEL"
      onClose={onClose}
      className="route-sheet output-route-sheet"
      actions={<button type="button" class="route-done" onClick={onClose}>DONE</button>}
    >
      <div class="route-layout compact-route-layout">
        <RouteSummary lane={lane} allLanes={allLanes} side="output" />
        <ChoiceGroup
          label="Output destination"
          hint="Choose where this lane sends its processed signal."
          side="output"
          values={info.outputs}
          selected={lane.output}
          onSelect={onRoute}
        />
        {lane.lane % 2 === 0 && branchLane && (
          <SplitControl
            lane={lane}
            branchLane={branchLane}
            onSplit={onSplit}
            onUnsplit={onUnsplit}
          />
        )}
        {branchParent >= 0 && (
          <div class="branch-output-note">This output is the FX {lane.lane + 1} side of the FX {branchParent + 1}/{lane.lane + 1} split.</div>
        )}
        <LaneGain
          label="Output volume"
          hint="After this lane’s effects · unity is 100%."
          value={lane.level}
          maximum={1.5}
          onChange={onLevel}
        />
        <ClearLane lane={lane.lane} onClear={onClear} />
      </div>
    </Sheet>
  );
}

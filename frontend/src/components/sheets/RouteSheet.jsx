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

function RoutePreview({ lane, branchLane, branchParent }) {
  if (branchParent >= 0) {
    return (
      <div class="route-preview is-branch" aria-label={`Signal flow: shared from FX ${branchParent + 1} into FX ${lane.lane + 1} to ${outputLabel(lane.output)}`}>
        <span>Shared from FX {branchParent + 1}</span><i aria-hidden="true">→</i>
        <strong>FX {lane.lane + 1}</strong><i aria-hidden="true">→</i><span>{outputLabel(lane.output)}</span>
      </div>
    );
  }

  if (lane.split_slot >= 0 && branchLane) {
    return (
      <div class="route-preview is-split" aria-label={`Signal flow: ${endpointRouteLabel('input', lane.input)} to a shared prefix, then lanes FX ${lane.lane + 1} and FX ${branchLane.lane + 1} to separate outputs`}>
        <div><span>{endpointRouteLabel('input', lane.input)}</span><i aria-hidden="true">→</i><strong>Shared prefix</strong></div>
        <div><small>A</small><i aria-hidden="true">→</i><strong>FX {lane.lane + 1}</strong><i aria-hidden="true">→</i><span>{outputLabel(lane.output)}</span></div>
        <div><small>B</small><i aria-hidden="true">→</i><strong>FX {branchLane.lane + 1}</strong><i aria-hidden="true">→</i><span>{outputLabel(branchLane.output)}</span></div>
      </div>
    );
  }

  const input = endpointRouteLabel('input', lane.input);
  const output = outputLabel(lane.output);
  return (
    <div class="route-preview" aria-label={`Signal flow: ${input} to FX ${lane.lane + 1} to ${output}`}>
      <span>{endpointRouteLabel('input', lane.input)}</span>
      <i aria-hidden="true">→</i>
      <strong>FX {lane.lane + 1}</strong>
      <i aria-hidden="true">→</i>
      <span>{output}</span>
    </div>
  );
}

function SplitControl({ lane, branchLane, onSplit, onUnsplit }) {
  const enabled = lane.split_slot >= 0;
  const initialSlot = Math.min(3, lane.effects.length);
  return (
    <section class="parallel-routing" aria-labelledby="parallel-routing-title">
      <header>
        <div>
          <strong id="parallel-routing-title">Split into FX {branchLane.lane + 1}</strong>
          <span>Effects before the split are shared; each lane after it runs independently.</span>
        </div>
        {enabled
          ? <button type="button" class="parallel-toggle is-enabled" onClick={onUnsplit}>REMOVE SPLIT</button>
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
    <fieldset class="choice-group shared-source">
      <legend>1 · Source</legend>
      <p>FX {parentLane + 1} shares its signal here after the split point.</p>
      <button type="button" onClick={onEditSplit}>EDIT FX {parentLane + 1} SPLIT</button>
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

export function RouteSheet({ lane, allLanes, info, onRoute, onSplit, onUnsplit, onEditPair, onLevel, onClear, onClose }) {
  const inputs = (info.inputs || []).filter((input) => inputFeedsEarlierLane(input, lane.lane));
  const branchParent = lane.lane % 2 === 1 && allLanes[lane.lane - 1]?.split_slot >= 0
    ? lane.lane - 1
    : -1;
  const branchLane = lane.lane % 2 === 0 ? allLanes[lane.lane + 1] : null;
  return (
    <Sheet
      title={`Lane ${lane.lane + 1}`}
      eyebrow="SIGNAL ROUTING"
      onClose={onClose}
      className="route-sheet"
      actions={<button type="button" class="route-done" onClick={onClose}>DONE</button>}
    >
      <div class="route-layout">
        <RoutePreview lane={lane} branchLane={branchLane} branchParent={branchParent} />
        <div class="route-flow">
          {branchParent >= 0
            ? <SharedSource parentLane={branchParent} onEditSplit={() => onEditPair(branchParent)} />
            : <ChoiceGroup
              label="1 · Source"
              hint="Choose a hardware input or an earlier FX lane"
              side="input"
              values={inputs}
              selected={lane.input}
              onSelect={(input) => onRoute(input, lane.output)}
            />}
          <div class="route-flow-arrow" aria-hidden="true">→</div>
          <ChoiceGroup
            label="2 · Destination"
            hint="Choose an output, or keep this lane available internally"
            side="output"
            values={info.outputs}
            selected={lane.output}
            onSelect={(output) => onRoute(lane.input, output)}
          />
        </div>
        {lane.lane % 2 === 0 && branchLane && (
          <SplitControl lane={lane} branchLane={branchLane} onSplit={onSplit} onUnsplit={onUnsplit} />
        )}
        <LaneLevel value={lane.level} onLevel={onLevel} />
        <div class="clear-lane-zone">
          <div><strong>Clear effects</strong><span>Remove every effect from this lane.</span></div>
          <button type="button" class="clear-lane danger-action" onClick={onClear}>CLEAR LANE</button>
        </div>
      </div>
    </Sheet>
  );
}

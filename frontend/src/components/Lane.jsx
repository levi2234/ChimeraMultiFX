import { EffectNode } from './EffectNode.jsx';

function DropZone({ lane, slot, showAdd, onAdd }) {
  return (
    <span class="drop-zone" data-lane={lane} data-slot={slot}>
      {showAdd && (
        <button
          type="button"
          class="insert-node"
          onClick={() => onAdd(lane, slot)}
          aria-label={`Add effect at position ${slot + 1} in lane ${lane + 1}`}
        >+</button>
      )}
    </span>
  );
}

function endpointLabel(side, value) {
  if (typeof value !== 'string') return '-';
  const route = value.trim().toLowerCase();
  if (side === 'input') {
    if (route === 'in1') return 'IN 1';
    if (route === 'in2') return 'IN 2';
    if (route === 'mix') return 'IN 1 & 2';
    const laneMatch = /^lane([0-3])$/.exec(route);
    if (laneMatch) return `FX ${Number(laneMatch[1]) + 1}`;
    return '-';
  }

  if (route === 'out1') return 'OUT 1';
  if (route === 'out2') return 'OUT 2';
  if (route === 'both') return 'OUT 1 & 2';
  return '-';
}

function Endpoint({ side, value, onPress }) {
  const isInput = side === 'input';
  const label = endpointLabel(side, value);
  const direction = isInput ? 'input' : 'output';
  const connection = label === '-' ? 'not connected' : label;
  return (
    <button
      type="button"
      class={`endpoint endpoint-${side}`}
      onClick={onPress}
      aria-label={`Lane ${direction}: ${connection}. Open routing.`}
      title={`Lane ${direction}: ${connection}`}
    >
      <strong>{label}</strong>
      {isInput && <span class="endpoint-accent" aria-hidden="true" />}
    </button>
  );
}

export function Lane({ lane, metadata, telemetry, onOpenEffect, quickEdit, selection, footswitches, onQuickEdit, onQuickBypass, onQuickRemove, onFootswitchLearn, onFootswitchUnassign, onAdd, onRoute }) {
  const primary = lane.lane === 0;
  return (
    <section class={`lane-row ${primary ? 'is-primary' : ''} ${lane.active ? 'is-active' : ''}`} aria-label={`Lane ${lane.lane + 1}`}>
      <Endpoint side="input" value={lane.input} onPress={() => onRoute(lane.lane)} />
      <div class="chain-scroll">
        <div class="signal-line" aria-hidden="true" />
        <div class="chain-content">
          {lane.effects.map((effect, index) => (
            <span class="effect-position" key={`${effect.name}-${effect.slot}`}>
              <DropZone lane={lane.lane} slot={index} showAdd={index > 0} onAdd={onAdd} />
              <EffectNode
                effect={effect}
                lane={lane.lane}
                metadata={metadata[effect.name]}
                telemetry={telemetry?.[`${lane.lane}:${effect.slot}`]}
                onOpen={onOpenEffect}
                quickEdit={quickEdit?.lane === lane.lane && quickEdit?.slot === effect.slot}
                selected={selection?.lane === lane.lane && selection?.slot === effect.slot}
                footswitches={footswitches}
                onQuickEdit={onQuickEdit}
                onQuickBypass={onQuickBypass}
                onQuickRemove={onQuickRemove}
                onFootswitchLearn={onFootswitchLearn}
                onFootswitchUnassign={onFootswitchUnassign}
              />
            </span>
          ))}
          <DropZone lane={lane.lane} slot={lane.effects.length} />
          <button type="button" class="add-node" onClick={() => onAdd(lane.lane)} aria-label={`Add effect to end of lane ${lane.lane + 1}`}>+</button>
        </div>
      </div>
      <Endpoint side="output" value={lane.output} onPress={() => onRoute(lane.lane)} />
    </section>
  );
}

import { EffectNode } from './EffectNode.jsx';
import { endpointRouteLabel } from '../routing.js';

function DropZone({ lane, slot }) {
  return <span class="drop-zone" data-lane={lane} data-slot={slot} />;
}

function Endpoint({ side, value, splitFrom = -1, connectionTarget = false, lane, onPress }) {
  const isInput = side === 'input';
  const label = isInput && splitFrom >= 0 ? `FX ${splitFrom + 1}` : endpointRouteLabel(side, value);
  const direction = isInput ? 'input' : 'output';
  const connection = isInput && splitFrom >= 0
    ? `shared from FX ${splitFrom + 1}`
    : label === '-' ? 'not connected' : label;
  return (
    <button
      type="button"
      class={`endpoint endpoint-${side}`}
      data-connection-target-lane={connectionTarget ? lane : undefined}
      data-connection-target-slot={connectionTarget ? -1 : undefined}
      onClick={onPress}
      aria-label={`Lane ${direction}: ${connection}. Open routing.`}
      title={`Lane ${direction}: ${connection}`}
    >
      <strong>{label}</strong>
      {isInput && <span class="endpoint-accent" aria-hidden="true" />}
    </button>
  );
}

function ConnectionPort({ side, lane, slot, effectName, connected = false, onDisconnect }) {
  const isOutput = side === 'output';
  return (
    <button
      type="button"
      data-connection-source-lane={isOutput ? lane : undefined}
      data-connection-source-slot={isOutput ? slot : undefined}
      data-connection-target-lane={!isOutput ? lane : undefined}
      data-connection-target-slot={!isOutput ? slot : undefined}
      class={`connection-port ${isOutput ? 'is-output' : 'is-input'} ${connected ? 'is-patched' : ''}`}
      onClick={!isOutput && connected ? () => onDisconnect(lane, slot) : undefined}
      aria-label={isOutput
        ? `Drag the output of ${effectName} in FX ${lane + 1}`
        : connected
          ? `Disconnect the input of ${effectName} in FX ${lane + 1}`
          : `Connect the input of ${effectName} in FX ${lane + 1}`}
      title={isOutput ? 'Drag this output to any later effect' : connected ? 'Click to restore the serial input' : 'Drop an effect output here'}
    ><span aria-hidden="true">{connected ? '×' : ''}</span></button>
  );
}

function SplitMarker() {
  return <span class="parallel-split-marker" aria-label="Signal splits into paired lanes">↘</span>;
}

export function Lane({ lane, branchFrom = -1, metadata, telemetry, onOpenEffect, quickEdit, selection, footswitches, onQuickEdit, onQuickBypass, onQuickRemove, onFootswitchLearn, onFootswitchUnassign, onAdd, onRoute, onDisconnectEffect }) {
  const primary = lane.lane === 0;
  const emptyBranchTarget = lane.lane % 2 === 1 && lane.effects.length === 0;
  return (
    <section class={`lane-row ${primary ? 'is-primary' : ''} ${lane.active ? 'is-active' : ''}`} data-lane-index={lane.lane} aria-label={`Lane ${lane.lane + 1}`}>
      <Endpoint side="input" value={lane.input} lane={lane.lane} splitFrom={branchFrom} connectionTarget={emptyBranchTarget} onPress={() => onRoute(lane.lane, 'input')} />
      <div class="chain-scroll">
        <div class="signal-line" aria-hidden="true" />
        <div class="chain-content">
          {lane.effects.map((effect, index) => (
            <span class="effect-position" key={`${effect.name}-${effect.slot}`}>
              <DropZone lane={lane.lane} slot={index} />
              <ConnectionPort
                side="input"
                lane={lane.lane}
                slot={effect.slot}
                effectName={effect.name}
                connected={effect.input_from_lane >= 0}
                onDisconnect={onDisconnectEffect}
              />
              {lane.split_slot === index && <SplitMarker />}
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
              <ConnectionPort side="output" lane={lane.lane} slot={effect.slot} effectName={effect.name} />
            </span>
          ))}
          {lane.split_slot === lane.effects.length && <SplitMarker />}
          <DropZone lane={lane.lane} slot={lane.effects.length} />
          <button type="button" class="add-node" onClick={() => onAdd(lane.lane)} aria-label={`Add effect to end of lane ${lane.lane + 1}`}>+</button>
        </div>
      </div>
      <Endpoint side="output" value={lane.output} onPress={() => onRoute(lane.lane, 'output')} />
    </section>
  );
}

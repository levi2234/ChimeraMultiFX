import { effectColor, effectLabel } from '../../effects.js';
import { ExpressionPedalControl } from '../ExpressionPedalControl.jsx';
import { ParameterKnob } from '../ParameterKnob.jsx';
import { Sheet } from './Sheet.jsx';

const EXPRESSION_CONTROL_BY_EFFECT = {
  wah_pedal: { parameter: 'position', label: 'Expression pedal', description: 'Sweep the wah resonance from heel to toe', leftLabel: 'HEEL', rightLabel: 'TOE' },
  whammy: { parameter: 'shift', label: 'Pitch sweep', description: 'Bend continuously from one octave down to one octave up', leftLabel: '−12 ST', rightLabel: '+12 ST' },
  freeze_bloom: { parameter: 'freeze', label: 'Freeze / bloom', description: 'Move from live signal into a sustained ambient hold', leftLabel: 'LIVE', rightLabel: 'HOLD' },
  tape_stop: { parameter: 'stop', label: 'Tape brake', description: 'Slow the sound and drop its pitch toward a stop', leftLabel: 'PLAY', rightLabel: 'STOP' },
};

export function ParameterSheet({ selection, effect, metadata, footswitches, expressions, onExpressionRead, onSet, onBypass, onRemove, onFootswitchLearn, onFootswitchUnassign, onExpressionAssign, onExpressionUnassign, onClose }) {
  if (!effect) return null;
  const params = effect.params || {};
  const expressionControl = EXPRESSION_CONTROL_BY_EFFECT[effect.name];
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
      {expressionControl && (
        <ExpressionPedalControl
          selection={selection}
          effect={effect}
          expressions={expressions}
          control={expressionControl}
          onExpressionRead={onExpressionRead}
          onExpressionAssign={onExpressionAssign}
          onExpressionUnassign={onExpressionUnassign}
        />
      )}
      <div class="parameter-grid">
        {Object.entries(metadata?.params || {}).filter(([name]) => name !== expressionControl?.parameter).map(([name, info]) => (
          <ParameterKnob
            key={name}
            name={name}
            value={params[name] ?? info.default}
            info={info}
            onCommit={onSet}
            footswitchAction={{
              type: 'effect_parameter_toggle',
              lane: selection.lane,
              slot: selection.slot,
              parameter: name,
            }}
            footswitches={footswitches}
            expressions={expressions}
            onExpressionAssign={onExpressionAssign}
            onExpressionUnassign={onExpressionUnassign}
            onFootswitchLearn={onFootswitchLearn}
            onFootswitchUnassign={onFootswitchUnassign}
          />
        ))}
      </div>
    </Sheet>
  );
}

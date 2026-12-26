import { effectColor, effectLabel } from '../../effects.js';
import { ExpressionPedalControl } from '../ExpressionPedalControl.jsx';
import { ParameterKnob } from '../ParameterKnob.jsx';
import { Sheet } from './Sheet.jsx';

export function ParameterSheet({ selection, effect, metadata, footswitches, expressions, onExpressionRead, onSet, onBypass, onRemove, onFootswitchLearn, onFootswitchUnassign, onExpressionAssign, onExpressionUnassign, onClose }) {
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
      {effect.name === 'wah_pedal' && (
        <ExpressionPedalControl
          selection={selection}
          effect={effect}
          expressions={expressions}
          onExpressionRead={onExpressionRead}
          onExpressionAssign={onExpressionAssign}
          onExpressionUnassign={onExpressionUnassign}
        />
      )}
      <div class="parameter-grid">
        {Object.entries(metadata?.params || {}).filter(([name]) => !(effect.name === 'wah_pedal' && name === 'position')).map(([name, info]) => (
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

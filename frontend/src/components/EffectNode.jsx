import { effectColor, effectGlyph, effectLabel, effectType } from '../effects.js';
import { useEffect, useRef, useState } from 'preact/hooks';
import { tunerNote } from '../tuner.js';

function EffectGlyph({ name }) {
  const common = { viewBox: '0 0 40 30', role: 'presentation', focusable: 'false' };
  if (name === 'compressor') return <svg {...common}><path d="M3 25h8L18 5l7 20h12" /></svg>;
  if (name === 'eq') return <svg {...common}><path d="M7 7v17m6-22v23m7-17v16m6-20v21m7-14v13" /></svg>;
  if (/reverb|bluesky/i.test(name)) return <svg {...common}><circle cx="20" cy="15" r="11" /></svg>;
  if (/delay/i.test(name)) return <svg {...common}><path d="M3 9c3-4 6 4 9 0s6 4 9 0 6 4 9 0 6 4 8 0M3 15c3-4 6 4 9 0s6 4 9 0 6 4 9 0 6 4 8 0M3 21c3-4 6 4 9 0s6 4 9 0 6 4 9 0 6 4 8 0" /></svg>;
  return <span>{effectGlyph(name)}</span>;
}

export function EffectNode({ effect, lane, metadata, telemetry, onOpen, quickEdit, selected, footswitches, onQuickEdit, onQuickBypass, onQuickRemove, onFootswitchLearn, onFootswitchUnassign }) {
  const [assignmentPanel, setAssignmentPanel] = useState(false);
  const color = effectColor(effect.name);
  const category = metadata?.category || effectType(effect.name).label;
  const assignedButtons = footswitches?.assignments
    ?.filter((assignment) => assignment.lane === lane && assignment.slot === effect.slot)
    .map((assignment) => assignment.button + 1) || [];
  const learning = footswitches?.learning?.active
    && footswitches.learning.lane === lane
    && footswitches.learning.slot === effect.slot;
  const assignmentLabel = assignedButtons.length ? `F${assignedButtons.join(',')}` : 'F+';
  const pressTimerRef = useRef(null);
  const pressGestureRef = useRef(null);
  const longPressRef = useRef(false);
  const isTuner = effect.name === 'tuner';
  const note = tunerNote(telemetry?.valid ? telemetry.note : null);

  useEffect(() => {
    if (!quickEdit) setAssignmentPanel(false);
  }, [quickEdit]);

  const clearLongPress = () => {
    if (pressTimerRef.current) window.clearTimeout(pressTimerRef.current);
    pressTimerRef.current = null;
    pressGestureRef.current = null;
  };

  const startLongPress = (event) => {
    if (event.target.closest('.effect-quick-action')) return;
    if (event.button !== undefined && event.button !== 0) return;
    clearLongPress();
    longPressRef.current = false;
    pressGestureRef.current = {
      pointerId: event.pointerId,
      x: event.clientX,
      y: event.clientY,
    };
    pressTimerRef.current = window.setTimeout(() => {
      pressTimerRef.current = null;
      pressGestureRef.current = null;
      longPressRef.current = true;
      onQuickEdit?.(lane, effect.slot);
    }, 520);
  };

  const trackLongPress = (event) => {
    const gesture = pressGestureRef.current;
    if (!gesture || gesture.pointerId !== event.pointerId) return;
    if (Math.hypot(event.clientX - gesture.x, event.clientY - gesture.y) > 12) clearLongPress();
  };

  const openEffect = (event) => {
    if (event.target.closest('.effect-quick-action')) return;
    if (longPressRef.current) {
      longPressRef.current = false;
      return;
    }
    onOpen(lane, effect.slot);
  };

  return (
    <span class={`effect-node-wrap ${quickEdit ? 'is-quick-editing' : ''} ${learning ? 'is-learning-footswitch' : ''}`} style={{ '--effect-color': color }} data-effect-name={effect.name}>
      <button
        type="button"
        class={`effect-node ${isTuner ? 'is-tuner' : ''} ${telemetry?.valid ? 'has-tuner-lock' : ''} ${effect.enabled ? '' : 'is-bypassed'} ${quickEdit ? 'is-quick-editing' : ''} ${selected ? 'is-selected' : ''} ${learning ? 'is-learning-footswitch' : ''}`}
        style={{ '--effect-color': color }}
        data-lane={lane}
        data-slot={effect.slot}
        draggable
        onClick={openEffect}
        onContextMenu={(event) => event.preventDefault()}
        onPointerDown={startLongPress}
        onPointerMove={trackLongPress}
        onPointerUp={clearLongPress}
        onPointerCancel={clearLongPress}
        aria-label={`${effect.name}, lane ${lane + 1}, slot ${effect.slot + 1}`}
      >
        {isTuner ? (
          <span class="tuner-tile" aria-hidden="true">
            <span class="tuner-tile-note">{note.name}<small>{note.octave}</small></span>
            <span class="tuner-tile-cents">{telemetry?.valid ? `${telemetry.cents > 0 ? '+' : ''}${Math.round(telemetry.cents)}¢` : 'LISTEN'}</span>
          </span>
        ) : (
          <>
            <span class="effect-glyph" aria-hidden="true"><EffectGlyph name={effect.name} /></span>
            <span class="effect-label">{effectLabel(effect.name)}</span>
          </>
        )}
        <span class="effect-category">{category}</span>
        {learning && <span class="effect-learn-prompt">PRESS SWITCH</span>}
        <span class="effect-led" aria-hidden="true" />
      </button>
      {quickEdit && (
        <span class="effect-quick-actions" aria-hidden="false">
          <button
            type="button"
            class="effect-quick-action quick-bypass"
            onPointerDown={(event) => event.stopPropagation()}
            onClick={(event) => { event.stopPropagation(); onQuickBypass?.(lane, effect.slot); }}
            aria-label={effect.enabled ? `Bypass ${effect.name}` : `Enable ${effect.name}`}
          >
            {effect.enabled ? 'B' : 'E'}
          </button>
          <button
            type="button"
            class={`effect-quick-action quick-footswitch ${learning ? 'is-learning' : ''}`}
            onPointerDown={(event) => event.stopPropagation()}
            onClick={(event) => { event.stopPropagation(); setAssignmentPanel((open) => !open); }}
            aria-label={`Manage footswitch assignments for ${effect.name}`}
            aria-expanded={assignmentPanel}
          >
            {learning ? '…' : assignmentLabel}
          </button>
          <button
            type="button"
            class="effect-quick-action quick-remove"
            onPointerDown={(event) => event.stopPropagation()}
            onClick={(event) => { event.stopPropagation(); onQuickRemove?.(lane, effect.slot); }}
            aria-label={`Remove ${effect.name}`}
          >
            ×
          </button>
        </span>
      )}
      {quickEdit && assignmentPanel && (
        <span class="effect-footswitch-panel" role="group" aria-label={`Footswitch assignments for ${effect.name}`}>
          {assignedButtons.map((button) => (
            <button
              type="button"
              class="effect-quick-action footswitch-chip"
              key={button}
              onPointerDown={(event) => event.stopPropagation()}
              onClick={(event) => {
                event.stopPropagation();
                onFootswitchUnassign?.(button - 1, lane, effect.slot);
              }}
              aria-label={`Remove footswitch ${button} from ${effect.name}`}
            >
              F{button} ×
            </button>
          ))}
          <button
            type="button"
            class={`effect-quick-action footswitch-add ${learning ? 'is-learning' : ''}`}
            onPointerDown={(event) => event.stopPropagation()}
            onClick={(event) => {
              event.stopPropagation();
              onFootswitchLearn?.(lane, effect.slot);
            }}
          >
            {learning ? 'Cancel' : '+ Assign'}
          </button>
        </span>
      )}
    </span>
  );
}

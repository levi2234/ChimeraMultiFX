import { Sheet, SheetCloseButton } from './Sheet.jsx';
import { tunerNote } from '../../tuner.js';

const TICKS = [-50, -25, 0, 25, 50];

export function TunerSheet({ selection, effect, telemetry, onSet, onRemove, onClose }) {
  const valid = telemetry?.valid === true;
  const note = tunerNote(valid ? telemetry.note : null);
  const cents = valid ? Math.max(-50, Math.min(50, telemetry.cents)) : 0;
  const reference = Number(effect?.params?.reference ?? 440);
  const muted = Number(effect?.params?.mute ?? 1) >= 0.5;

  return (
    <Sheet
      title="Tuner"
      eyebrow={`LANE ${selection.lane + 1} · INPUT MONITOR`}
      onClose={onClose}
      className="tuner-sheet"
      actions={(
        <div class="sheet-actions">
          <button type="button" class="danger-action" onClick={onRemove}>REMOVE</button>
          <SheetCloseButton onClick={onClose} label="Close tuner" />
        </div>
      )}
    >
      <div class={`tuner-workspace ${valid ? 'has-pitch' : ''} ${Math.abs(cents) <= 3 && valid ? 'is-in-tune' : ''}`}>
        <div class="tuner-readout" aria-live="polite">
          <span class="tuner-note">{note.name}<small>{note.octave}</small></span>
          <span class="tuner-frequency">
            {valid ? `${telemetry.frequency.toFixed(1)} Hz` : 'Play a note'}
            {valid && <small>{`LOCK ${Math.round(telemetry.confidence * 100)}%`}</small>}
          </span>
        </div>

        <div class="tuner-meter" aria-label={valid ? `${cents.toFixed(1)} cents` : 'No pitch detected'}>
          <div class="tuner-scale" aria-hidden="true">
            {TICKS.map((tick) => (
              <span class={tick === 0 ? 'is-center' : ''} style={{ left: `${tick + 50}%` }} key={tick}>
                <i />
                <b>{tick > 0 ? `+${tick}` : tick}</b>
              </span>
            ))}
          </div>
          <div class="tuner-needle" style={{ left: `${cents + 50}%` }} aria-hidden="true" />
          <output>{valid ? `${cents > 0 ? '+' : ''}${cents.toFixed(1)} cents` : '—'}</output>
        </div>

        <div class="tuner-controls">
          <div class="tuner-mode" role="group" aria-label="Tuner output mode">
            <button type="button" class={muted ? 'is-selected' : ''} onClick={() => onSet('mute', 1)}>MUTE</button>
            <button type="button" class={!muted ? 'is-selected' : ''} onClick={() => onSet('mute', 0)}>THRU</button>
          </div>
          <div class="tuner-reference">
            <span>A4 REFERENCE</span>
            <div>
              <button type="button" title="Lower reference" aria-label="Lower reference" onClick={() => onSet('reference', Math.max(420, reference - 1))}>−</button>
              <output>{reference.toFixed(0)} <small>Hz</small></output>
              <button type="button" title="Raise reference" aria-label="Raise reference" onClick={() => onSet('reference', Math.min(460, reference + 1))}>+</button>
            </div>
          </div>
        </div>
      </div>
    </Sheet>
  );
}

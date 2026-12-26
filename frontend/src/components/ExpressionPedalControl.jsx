import { useEffect, useState } from 'preact/hooks';
import { CustomSelect } from './CustomSelect.jsx';

function readPedalReading(snapshot, pedal) {
  const item = snapshot?.pedals?.find((entry) => Number(entry.pedal) === pedal);
  const raw = Number(item?.raw);
  return Number.isFinite(raw) ? Math.max(0, Math.min(1, raw)) : null;
}

function inCalibratedRange(raw, calibration) {
  if (!Number.isFinite(raw)) return false;
  if (!calibration?.configured) return raw > 0.015 && raw < 0.985;
  const low = Math.min(Number(calibration.heel), Number(calibration.toe));
  const high = Math.max(Number(calibration.heel), Number(calibration.toe));
  const margin = Math.max(0.02, (high - low) * 0.06);
  return raw >= low - margin && raw <= high + margin;
}

export function ExpressionPedalControl({ selection, effect, expressions, control, onExpressionRead, onExpressionAssign, onExpressionUnassign }) {
  const assignment = (expressions?.assignments || []).find((item) => (
    item.lane === selection.lane && item.slot === selection.slot && item.parameter === control.parameter
  ));
  const selectedPedal = Number.isInteger(assignment?.pedal) ? assignment.pedal : -1;
  const [raw, setRaw] = useState(null);

  useEffect(() => {
    if (selectedPedal < 0 || typeof onExpressionRead !== 'function') {
      setRaw(null);
      return undefined;
    }
    let active = true;
    let timer;
    const poll = async () => {
      try {
        const reading = readPedalReading(await onExpressionRead(), selectedPedal);
        if (active) setRaw(reading);
      } catch {
        if (active) setRaw(null);
      }
      if (active) timer = window.setTimeout(poll, 350);
    };
    poll();
    return () => {
      active = false;
      window.clearTimeout(timer);
    };
  }, [selectedPedal, onExpressionRead]);

  const calibration = expressions?.calibrations?.find((item) => item.pedal === selectedPedal);
  const inputPresent = selectedPedal >= 0 && inCalibratedRange(raw, calibration);
  const candidate = Number(effect.params?.[control.parameter]);
  const min = Number.isFinite(control.min) ? control.min : 0;
  const max = Number.isFinite(control.max) ? control.max : 1;
  const value = Number.isFinite(candidate) ? candidate : min;
  const position = Math.max(0, Math.min(1, (value - min) / (max - min || 1)));

  return (
    <section class="expression-primary-control" aria-labelledby="primary-expression-title">
      <div class="expression-primary-heading">
        <span class="expression-primary-icon" aria-hidden="true">⌁</span>
        <div>
          <h3 id="primary-expression-title">{control.label}</h3>
          <p>{control.description}</p>
        </div>
        <span class={`expression-primary-status ${assignment ? 'is-assigned' : 'is-unassigned'}`}>
          {assignment ? `EXP ${selectedPedal + 1} CONNECTED` : 'NOT CONNECTED'}
        </span>
      </div>
      <div class="expression-primary-row">
        <label class="expression-primary-select-label" for="primary-expression-select">PEDAL INPUT</label>
        <CustomSelect
          id="primary-expression-select"
          className="expression-primary-select"
          value={selectedPedal}
          onChange={(nextPedal) => {
            const pedal = Number(nextPedal);
            if (pedal < 0) {
              if (assignment) onExpressionUnassign?.(assignment.pedal, selection.lane, selection.slot, control.parameter);
            } else {
              onExpressionAssign?.(pedal, selection.lane, selection.slot, control.parameter);
            }
          }}
          aria-label={`Expression pedal input for ${control.label}`}
          options={[
            [-1, 'Choose expression input'],
            [0, 'Expression 1'],
            [1, 'Expression 2'],
          ]}
        />
        {assignment && (
          <span class={`expression-input-signal ${inputPresent ? 'is-present' : 'is-missing'}`}>
            {raw == null ? 'CHECK CONNECTION' : inputPresent ? 'INPUT SIGNAL OK' : 'NO INPUT SIGNAL'}
          </span>
        )}
      </div>
      <div class="expression-primary-meter" role="meter" aria-label={control.label} aria-valuemin="0" aria-valuemax="100" aria-valuenow={Math.round(position * 100)}>
        <span style={{ width: `${position * 100}%` }} />
      </div>
      <div class="expression-primary-readout"><span>{control.leftLabel}</span><strong>{Math.round(position * 100)}%</strong><span>{control.rightLabel}</span></div>
    </section>
  );
}

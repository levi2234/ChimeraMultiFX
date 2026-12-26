import { useEffect, useState } from 'preact/hooks';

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

export function ExpressionPedalControl({ selection, effect, expressions, onExpressionRead, onExpressionAssign, onExpressionUnassign }) {
  const assignment = (expressions?.assignments || []).find((item) => (
    item.lane === selection.lane && item.slot === selection.slot && item.parameter === 'position'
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
  const position = Math.max(0, Math.min(1, Number(effect.params?.position) || 0));

  return (
    <section class="wah-expression-control" aria-labelledby="wah-expression-title">
      <div class="wah-expression-heading">
        <span class="wah-expression-icon" aria-hidden="true">⌁</span>
        <div>
          <h3 id="wah-expression-title">Expression pedal</h3>
          <p>Required control · sweeps the wah from heel to toe</p>
        </div>
        <span class={`wah-expression-status ${assignment ? 'is-assigned' : 'is-unassigned'}`}>
          {assignment ? `EXP ${selectedPedal + 1} CONNECTED` : 'NOT CONNECTED'}
        </span>
      </div>
      <div class="wah-expression-row">
        <label class="wah-expression-select-label" for="wah-expression-select">PEDAL INPUT</label>
        <select
          id="wah-expression-select"
          class="wah-expression-select"
          value={selectedPedal}
          onChange={(event) => {
            const pedal = Number(event.currentTarget.value);
            if (pedal < 0) {
              if (assignment) onExpressionUnassign?.(assignment.pedal, selection.lane, selection.slot, 'position');
            } else {
              onExpressionAssign?.(pedal, selection.lane, selection.slot, 'position');
            }
          }}
          aria-label="Expression pedal input for Wah Position"
        >
          <option value={-1}>Choose expression input</option>
          <option value={0}>Expression 1</option>
          <option value={1}>Expression 2</option>
        </select>
        {assignment && (
          <span class={`wah-input-signal ${inputPresent ? 'is-present' : 'is-missing'}`}>
            {raw == null ? 'CHECK CONNECTION' : inputPresent ? 'INPUT SIGNAL OK' : 'NO INPUT SIGNAL'}
          </span>
        )}
      </div>
      <div class="wah-position-meter" role="meter" aria-label="Wah position" aria-valuemin="0" aria-valuemax="100" aria-valuenow={Math.round(position * 100)}>
        <span style={{ width: `${position * 100}%` }} />
      </div>
      <div class="wah-position-readout"><span>HEEL</span><strong>{Math.round(position * 100)}%</strong><span>TOE</span></div>
    </section>
  );
}

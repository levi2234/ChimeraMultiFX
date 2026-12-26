import { useEffect, useRef, useState } from 'preact/hooks';

const ZERO_BASED_LOG_CURVE = 4;

function normalize(value, info) {
  const min = Number(info.min);
  const max = Number(info.max);
  if (info.scale === 'log' && min > 0 && value > 0) return Math.log(value / min) / Math.log(max / min);
  const linear = (value - min) / (max - min);
  if (info.scale === 'log') {
    return Math.log1p(linear * Math.expm1(ZERO_BASED_LOG_CURVE)) / ZERO_BASED_LOG_CURVE;
  }
  return linear;
}

function denormalize(position, info) {
  const min = Number(info.min);
  const max = Number(info.max);
  let value;
  if (info.scale === 'log' && min > 0) {
    value = min * Math.pow(max / min, position);
  } else if (info.scale === 'log') {
    const curved = Math.expm1(position * ZERO_BASED_LOG_CURVE) / Math.expm1(ZERO_BASED_LOG_CURVE);
    value = min + (max - min) * curved;
  } else {
    value = min + (max - min) * position;
  }
  const step = Number(info.step) || 0;
  if (step) value = min + Math.round((value - min) / step) * step;
  return Math.min(max, Math.max(min, value));
}

function format(value, info) {
  const step = Number(info.step) || 0.01;
  const decimals = step >= 1 ? 0 : Math.min(3, Math.max(1, Math.ceil(-Math.log10(step))));
  return `${Number(value).toFixed(decimals)}${info.unit || ''}`;
}

function optionLabels(info) {
  if (Array.isArray(info.options)) return info.options;
  if (typeof info.options === 'string') return info.options.split(',').map((option) => option.trim()).filter(Boolean);
  const min = Number(info.min) || 0;
  const max = Number(info.max) || min;
  return Array.from({ length: Math.max(0, Math.round(max - min) + 1) }, (_, index) => `${min + index}`);
}

function formatOptionLabel(label) {
  return String(label).replace(/[_-]/g, ' ').toUpperCase();
}

function isBinaryParameter(info) {
  const min = Number(info.min);
  const max = Number(info.max);
  const step = Number(info.step);
  return (info.type === 'toggle' || info.type === 'switch')
    && max > min && step >= max - min && optionLabels(info).length === 2;
}

function ParameterSwitch({ name, value, info, onCommit, footswitchAction, footswitches, onFootswitchLearn, onFootswitchUnassign }) {
  const min = Number(info.min) || 0;
  const max = Number(info.max) || min;
  const labels = optionLabels(info);
  const optionValue = (index) => labels.length <= 1
    ? min
    : min + (max - min) * index / (labels.length - 1);
  const currentValue = Number(value ?? info.default ?? min);
  const selectedIndex = labels.reduce((closest, _, index) => (
    Math.abs(optionValue(index) - currentValue) < Math.abs(optionValue(closest) - currentValue) ? index : closest
  ), 0);
  const binary = isBinaryParameter(info) && footswitchAction;
  const assignedButtons = binary ? (footswitches?.actions || [])
    .filter((action) => action.type === footswitchAction.type && action.lane === footswitchAction.lane
      && action.slot === footswitchAction.slot && action.parameter === footswitchAction.parameter)
    .map((action) => action.button) : [];
  const learning = binary && footswitches?.learning?.active
    && footswitches.learning.type === footswitchAction.type
    && footswitches.learning.lane === footswitchAction.lane
    && footswitches.learning.slot === footswitchAction.slot
    && footswitches.learning.parameter === footswitchAction.parameter;

  return (
    <fieldset class="parameter-control parameter-switch">
      <legend class="parameter-name">{info.label || name}</legend>
      <div class="parameter-switch-options">
        {labels.map((label, index) => {
          const valueForOption = optionValue(index);
          return (
            <button
              type="button"
              class={index === selectedIndex ? 'is-selected' : ''}
              onClick={() => onCommit(name, valueForOption)}
              aria-pressed={index === selectedIndex}
              key={`${name}-${label}`}
            >
              {formatOptionLabel(label)}
            </button>
          );
        })}
      </div>
      {binary && (
        <div class="parameter-footswitches" role="group" aria-label={`Footswitch assignments for ${info.label || name}`}>
          {assignedButtons.map((button) => (
            <button
              type="button"
              class="parameter-footswitch-chip"
              key={button}
              onClick={() => onFootswitchUnassign?.(button, footswitchAction)}
              aria-label={`Remove footswitch ${button + 1} from ${info.label || name}`}
            >
              F{button + 1} ×
            </button>
          ))}
          <button
            type="button"
            class={`parameter-footswitch-add ${learning ? 'is-learning' : ''}`}
            onClick={() => onFootswitchLearn?.(footswitchAction)}
          >
            {learning ? 'PRESS SWITCH' : '+ FOOTSWITCH'}
          </button>
        </div>
      )}
    </fieldset>
  );
}

export function ParameterKnob({ name, value, info, onCommit, footswitchAction, footswitches, expressions, onExpressionAssign, onExpressionUnassign, hideExpressionAssignment = false, onFootswitchLearn, onFootswitchUnassign }) {
  if (info.type === 'toggle' || info.type === 'switch' || info.type === 'enum') {
    return (
      <ParameterSwitch
        name={name}
        value={value}
        info={info}
        onCommit={onCommit}
        footswitchAction={footswitchAction}
        footswitches={footswitches}
        onFootswitchLearn={onFootswitchLearn}
        onFootswitchUnassign={onFootswitchUnassign}
      />
    );
  }

  const [localValue, setLocalValue] = useState(Number(value));
  const dragRef = useRef(null);
  useEffect(() => setLocalValue(Number(value)), [value]);
  const position = Math.min(1, Math.max(0, normalize(localValue, info)));
  const turn = -135 + position * 270;
  const safePosition = Number.isFinite(position) ? position : 0;
  const level = Math.round(safePosition * 1000);
  const continuous = info.type === 'float' && Number(info.max) > Number(info.min);
  const expressionTargets = continuous ? (expressions?.assignments || []).filter((assignment) => (
    assignment.lane === footswitchAction?.lane
      && assignment.slot === footswitchAction?.slot
      && assignment.parameter === name
  )) : [];
  const expressionAssignment = expressionTargets[0];

  const setValueFromPosition = (nextPosition) => {
    const clampedPosition = Math.min(1, Math.max(0, nextPosition));
    const nextValue = denormalize(clampedPosition, info);
    setLocalValue(nextValue);
  };

  const updateFromSlider = (event) => {
    setValueFromPosition(Number(event.currentTarget.value) / 1000);
  };

  const commit = (event) => {
    const committedValue = denormalize(Number(event.currentTarget.value) / 1000, info);
    setLocalValue(committedValue);
    onCommit(name, committedValue);
  };

  const handlePointerDown = (event) => {
    if (event.button !== undefined && event.button !== 0) return;
    dragRef.current = {
      pointerId: event.pointerId,
      startY: event.clientY,
      startPosition: position,
    };
    event.currentTarget.setPointerCapture(event.pointerId);
  };

  const handlePointerMove = (event) => {
    const drag = dragRef.current;
    if (!drag || drag.pointerId !== event.pointerId) return;
    const deltaY = drag.startY - event.clientY;
    const nextPosition = drag.startPosition + deltaY / 180;
    setValueFromPosition(nextPosition);
  };

  const handlePointerRelease = (event) => {
    const drag = dragRef.current;
    if (!drag || drag.pointerId !== event.pointerId) return;
    const committedValue = denormalize(position, info);
    setLocalValue(committedValue);
    onCommit(name, committedValue);
    dragRef.current = null;
  };

  return (
    <label class="parameter-control">
      <span class="parameter-name">{info.label || name}</span>
      <span
        class="knob"
        style={{ '--knob-turn': `${turn}deg`, '--knob-progress': `${safePosition * 270}deg` }}
        aria-hidden="true"
        onPointerDown={handlePointerDown}
        onPointerMove={handlePointerMove}
        onPointerUp={handlePointerRelease}
        onPointerCancel={handlePointerRelease}
      >
        <span class="knob-cap" />
      </span>
      <input
        type="range"
        min="0"
        max="1000"
        step="1"
        value={level}
        class="parameter-slider"
        onInput={updateFromSlider}
        onPointerUp={commit}
        onKeyUp={commit}
        onBlur={commit}
        aria-label={info.label || name}
      />
      <output class="parameter-value">{format(localValue, info)}</output>
      {continuous && footswitchAction && !hideExpressionAssignment && (
        <span class="parameter-expression" role="group" aria-label={`Expression pedal assignment for ${info.label || name}`}>
          {expressionAssignment ? (
            <button
              type="button"
              class="parameter-expression-chip"
              onClick={() => onExpressionUnassign?.(expressionAssignment.pedal, footswitchAction.lane, footswitchAction.slot, name)}
              aria-label={`Remove expression ${expressionAssignment.pedal + 1} from ${info.label || name}`}
              title="Remove expression assignment"
            >
              EXP {expressionAssignment.pedal + 1} ×
            </button>
          ) : [0, 1].map((pedal) => (
            <button
              type="button"
              class="parameter-expression-add"
              key={pedal}
              onClick={() => onExpressionAssign?.(pedal, footswitchAction.lane, footswitchAction.slot, name)}
              aria-label={`Assign expression ${pedal + 1} to ${info.label || name}`}
              title={`Assign Expression ${pedal + 1}`}
            >
              + EXP {pedal + 1}
            </button>
          ))}
        </span>
      )}
    </label>
  );
}

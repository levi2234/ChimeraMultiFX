import { useEffect, useRef, useState } from 'preact/hooks';

const MIN_BPM = 30;
const MAX_BPM = 300;
const LONG_PRESS_MS = 650;
const DRAG_PIXELS_PER_BPM = 2;

function clampBpm(value) {
  return Math.min(MAX_BPM, Math.max(MIN_BPM, Math.round(value)));
}

export function TempoControl({ tempo, disabled, onTap, onSet }) {
  const bpm = Math.round(tempo?.bpm ?? 120);
  const [previewBpm, setPreviewBpm] = useState(null);
  const [editing, setEditing] = useState(false);
  const [inputValue, setInputValue] = useState(String(bpm));
  const inputRef = useRef(null);
  const gestureRef = useRef(null);
  const longPressRef = useRef(null);
  const suppressClickRef = useRef(false);

  useEffect(() => {
    if (!editing) setInputValue(String(bpm));
  }, [bpm, editing]);

  useEffect(() => {
    if (!editing) return;
    inputRef.current?.focus();
    inputRef.current?.select();
  }, [editing]);

  const clearLongPress = () => {
    if (longPressRef.current !== null) window.clearTimeout(longPressRef.current);
    longPressRef.current = null;
  };

  const beginGesture = (event) => {
    if (disabled || event.button !== 0) return;
    event.currentTarget.setPointerCapture(event.pointerId);
    gestureRef.current = { pointerId: event.pointerId, startY: event.clientY, startBpm: bpm, dragged: false };
    longPressRef.current = window.setTimeout(() => {
      suppressClickRef.current = true;
      gestureRef.current = null;
      setEditing(true);
    }, LONG_PRESS_MS);
  };

  const updateGesture = (event) => {
    const gesture = gestureRef.current;
    if (!gesture || gesture.pointerId !== event.pointerId) return;
    const deltaY = event.clientY - gesture.startY;
    if (Math.abs(deltaY) < 6 && !gesture.dragged) return;
    gesture.dragged = true;
    clearLongPress();
    gesture.nextBpm = clampBpm(gesture.startBpm - deltaY / DRAG_PIXELS_PER_BPM);
    setPreviewBpm(gesture.nextBpm);
  };

  const endGesture = (event) => {
    const gesture = gestureRef.current;
    clearLongPress();
    gestureRef.current = null;
    if (!gesture || gesture.pointerId !== event.pointerId || !gesture.dragged) return;
    suppressClickRef.current = true;
    const nextBpm = gesture.nextBpm ?? gesture.startBpm;
    setPreviewBpm(null);
    onSet(nextBpm);
  };

  const cancelGesture = () => {
    clearLongPress();
    gestureRef.current = null;
    setPreviewBpm(null);
  };

  const handleClick = () => {
    if (suppressClickRef.current) {
      suppressClickRef.current = false;
      return;
    }
    onTap();
  };

  const submitTempo = (event) => {
    event.preventDefault();
    const value = Number(inputValue);
    if (!Number.isFinite(value)) return;
    setEditing(false);
    onSet(clampBpm(value));
  };

  if (editing) {
    return (
      <form class="tempo-entry" onSubmit={submitTempo}>
        <input
          ref={inputRef}
          type="number"
          min={MIN_BPM}
          max={MAX_BPM}
          step="1"
          value={inputValue}
          onInput={(event) => setInputValue(event.currentTarget.value)}
          onKeyDown={(event) => {
            if (event.key === 'Escape') setEditing(false);
          }}
          onBlur={() => setEditing(false)}
          aria-label="Enter tempo in BPM"
        />
        <span>BPM</span>
      </form>
    );
  }

  const displayedBpm = previewBpm ?? bpm;
  return (
    <button
      class={`mode-label tap-tempo ${tempo?.tap_count === 1 ? 'is-armed' : ''} ${previewBpm !== null ? 'is-dragging' : ''}`}
      type="button"
      onClick={handleClick}
      onPointerDown={beginGesture}
      onPointerMove={updateGesture}
      onPointerUp={endGesture}
      onPointerCancel={cancelGesture}
      disabled={disabled}
      aria-label={`Tap tempo, current tempo ${displayedBpm} BPM`}
      title="Tap for tempo · drag up/down to adjust · hold to enter BPM"
    >
      <strong>{displayedBpm}</strong>
      <span>BPM</span>
    </button>
  );
}

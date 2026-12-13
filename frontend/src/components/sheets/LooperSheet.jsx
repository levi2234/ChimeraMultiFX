import { Sheet, SheetCloseButton } from './Sheet.jsx';

const ACTION_LABELS = {
  empty: 'Record',
  armed: 'Cancel',
  recording: 'Finish',
  playing: 'Pause',
  paused: 'Play',
};

function formatTime(seconds) {
  const safeSeconds = Math.max(0, Number(seconds) || 0);
  const minutes = Math.floor(safeSeconds / 60);
  return `${minutes}:${(safeSeconds % 60).toFixed(1).padStart(4, '0')}`;
}

function TrackRow({ track, maxSeconds, masterLengthFrames, footswitches, disabled, onTrigger, onClear, onLearn, onUnassign }) {
  const state = track.state || 'empty';
  const recording = state === 'recording';
  const lengthSeconds = Number(track.length_seconds) || 0;
  const playbackProgress = track.length_frames > 0
    ? (Number(track.position_frames) || 0) / track.length_frames
    : 0;
  const progress = recording && masterLengthFrames === 0
    ? lengthSeconds / maxSeconds
    : playbackProgress;
  const assignments = (footswitches?.actions || []).filter((action) => (
    action.type === 'looper_command' && action.track === track.track
  ));
  const learning = footswitches?.learning?.active
    && footswitches.learning.type === 'looper_command'
    && footswitches.learning.track === track.track;

  return (
    <article class={`looper-track is-${state}`}>
      <div class="looper-track-heading">
        <span class="looper-track-number">{track.track + 1}</span>
        <div>
          <small>LOOP {track.track + 1}</small>
          <strong><i aria-hidden="true" />{state}</strong>
        </div>
        <output>{formatTime(lengthSeconds)}</output>
      </div>
      <div class="looper-timeline" aria-label={`${Math.round(Math.min(1, progress) * 100)} percent`}>
        <span style={{ width: `${Math.min(1, Math.max(0, progress)) * 100}%` }} />
      </div>
      <div class="looper-track-actions">
        <button
          type="button"
          class="looper-transport"
          disabled={disabled}
          onClick={() => onTrigger(track.track)}
        >
          <span aria-hidden="true">{state === 'playing' ? 'Ⅱ' : state === 'armed' ? '◷' : recording ? '■' : '●'}</span>
          {ACTION_LABELS[state] || 'Record'}
        </button>
        <button
          type="button"
          class={`looper-learn ${learning ? 'is-learning' : ''}`}
          disabled={disabled}
          onClick={() => onLearn({ type: 'looper_command', track: track.track })}
        >
          {learning ? 'Press switch' : assignments.length ? 'Add switch' : 'Assign switch'}
        </button>
        {assignments.map((assignment) => (
          <button
            type="button"
            class="looper-footswitch"
            key={assignment.button}
            onClick={() => onUnassign(assignment.button, assignment)}
            aria-label={`Remove footswitch ${assignment.button + 1} from loop ${track.track + 1}`}
          >
            F{assignment.button + 1} ×
          </button>
        ))}
        <button
          type="button"
          class="looper-clear"
          disabled={disabled || state === 'empty'}
          onClick={() => onClear(track.track)}
        >
          Clear
        </button>
      </div>
    </article>
  );
}

export function LooperSheet({ looper, footswitches, disabled, onTrigger, onClear, onLearn, onUnassign, onClose }) {
  const tracks = Array.from({ length: 3 }, (_, track) => (
    looper?.tracks?.find((candidate) => candidate.track === track)
    || { track, state: 'empty', length_frames: 0, position_frames: 0, length_seconds: 0 }
  ));

  return (
    <Sheet
      title="Three Track Looper"
      eyebrow="LIVE · RAM"
      className="looper-sheet"
      actions={<SheetCloseButton onClick={onClose} label="Close looper" />}
      onClose={onClose}
    >
      <div class="looper-tracks">
        {tracks.map((track) => (
          <TrackRow
            key={track.track}
            track={track}
            maxSeconds={looper?.max_seconds || 60}
            masterLengthFrames={Number(looper?.master_length_frames) || 0}
            footswitches={footswitches}
            disabled={disabled}
            onTrigger={onTrigger}
            onClear={onClear}
            onLearn={onLearn}
            onUnassign={onUnassign}
          />
        ))}
      </div>
    </Sheet>
  );
}

import { useState } from 'preact/hooks';
import { effectPatchKey, expressionAssignmentSignature } from '../patches.js';

export function PatchBar({ patches, board, mask, expressionAssignments, busy, disabled, footswitches, onApply, onSave, onRemove, onFootswitchLearn, onFootswitchUnassign }) {
  const [editing, setEditing] = useState(false);
  const [name, setName] = useState('');
  const activeSignature = expressionAssignmentSignature(expressionAssignments);
  const activeId = patches.find((patch) => patch.board === board && patch.mask === mask
    && (!Array.isArray(patch.expression_assignments)
      || expressionAssignmentSignature(patch.expression_assignments) === activeSignature))?.id;

  const save = (event) => {
    event.preventDefault();
    const label = name.trim();
    if (!label) return;
    onSave(label);
    setName('');
    setEditing(false);
  };

  return (
    <section class="patch-bar" aria-label="Board patches">
      <strong class="patch-heading">PATCHES</strong>
      <nav class="patch-list" aria-label="Saved board configurations">
        {patches.length === 0 && <span class="patch-empty">Save the current effect states</span>}
        {patches.map((patch) => {
          const matchesBoard = patch.board === board;
          const active = activeId === patch.id;
          const patchKey = effectPatchKey(patch.id);
          const assignedButtons = (footswitches?.actions || [])
            .filter((action) => action.type === 'patch_select' && action.patchKey === patchKey)
            .map((action) => action.button);
          const learning = footswitches?.learning?.active
            && footswitches.learning.type === 'patch_select'
            && footswitches.learning.patchKey === patchKey;
          return (
            <span class={`patch-choice-group ${active ? 'is-active' : ''}`} key={patch.id}>
              <button
                type="button"
                class="patch-choice"
                onClick={() => onApply(patch)}
                disabled={busy || disabled || !matchesBoard || active}
                aria-pressed={active}
                title={matchesBoard ? `Apply ${patch.name}` : 'Saved for a different effect board'}
              >
                <span>{patch.name}</span>
              </button>
              <button
                type="button"
                class="patch-remove"
                onClick={() => {
                  if (confirm(`Remove patch “${patch.name}”?`)) onRemove(patch.id);
                }}
                disabled={busy}
                aria-label={`Remove patch ${patch.name}`}
                title={`Remove ${patch.name}`}
              >×</button>
              {assignedButtons.map((button) => (
                <button
                  type="button"
                  class="patch-footswitch is-assigned"
                  key={button}
                  onClick={() => onFootswitchUnassign?.(button, { type: 'patch_select', patchKey, mask: patch.mask })}
                  disabled={busy}
                  aria-label={`Remove footswitch ${button + 1} from patch ${patch.name}`}
                  title={`Remove footswitch ${button + 1}`}
                >F{button + 1} ×</button>
              ))}
              <button
                type="button"
                class={`patch-footswitch ${learning ? 'is-learning' : ''}`}
                onClick={() => onFootswitchLearn?.({
                  type: 'patch_select',
                  patchKey,
                  mask: patch.mask,
                  ...(Array.isArray(patch.expression_assignments)
                    ? { expression_assignments: patch.expression_assignments }
                    : {}),
                })}
                disabled={busy || disabled || !footswitches?.available}
                aria-label={learning ? `Cancel footswitch assignment for ${patch.name}` : `Assign a footswitch to patch ${patch.name}`}
                title={learning ? 'Press a footswitch or click to cancel' : 'Assign footswitch; this replaces other actions on that switch'}
              >{learning ? 'PRESS…' : '+ FSW'}</button>
            </span>
          );
        })}
      </nav>
      {editing ? (
        <form class="patch-save-form" onSubmit={save}>
          <input
            autoFocus
            maxLength="28"
            value={name}
            onInput={(event) => setName(event.currentTarget.value)}
            placeholder="Patch name"
            aria-label="Patch name"
          />
          <button type="submit" disabled={!name.trim() || busy || disabled}>Save</button>
          <button type="button" onClick={() => { setEditing(false); setName(''); }}>Cancel</button>
        </form>
      ) : (
        <button
          type="button"
          class="patch-add"
          onClick={() => setEditing(true)}
          disabled={busy || disabled}
          title="Save the current effect on/off states as a patch"
        >+ Save patch</button>
      )}
      {patches.length > 0 && !activeId && <span class="patch-custom">CUSTOM</span>}
    </section>
  );
}

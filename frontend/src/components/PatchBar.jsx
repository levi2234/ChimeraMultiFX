import { Fragment } from 'preact';
import { createPortal } from 'preact/compat';
import { useEffect, useRef, useState } from 'preact/hooks';
import { effectPatchKey, expressionAssignmentSignature } from '../patches.js';
import { useConfirmDialog } from './ConfirmDialog.jsx';

export function PatchBar({ patches, board, mask, expressionAssignments, busy, disabled, footswitches, onApply, onSave, onRemove, onFootswitchLearn, onFootswitchUnassign }) {
  const requestConfirm = useConfirmDialog();
  const [editing, setEditing] = useState(false);
  const [name, setName] = useState('');
  const [actionMenu, setActionMenu] = useState(null);
  const holdTimerRef = useRef(null);
  const heldPatchRef = useRef(null);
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

  const openPatchActions = (patchId, group, assignedCount = 0, focusFirst = false) => {
    const rect = group?.getBoundingClientRect();
    if (!rect) return;
    const width = Math.min(window.innerWidth - 16, 100 + assignedCount * 48);
    const height = 48;
    const left = Math.max(8, Math.min(rect.right - width, window.innerWidth - width - 8));
    let top = rect.bottom + 6;
    if (top + height > window.innerHeight - 8) top = Math.max(8, rect.top - height - 6);
    setActionMenu({ patchId, position: { top, left, width } });
    if (focusFirst) {
      window.requestAnimationFrame(() => document.querySelector('[data-patch-actions] button')?.focus());
    }
  };

  const startPatchHold = (event, patchId, assignedCount) => {
    if (event.button !== undefined && event.button !== 0) return;
    window.clearTimeout(holdTimerRef.current);
    const group = event.currentTarget.closest('.patch-choice-group');
    holdTimerRef.current = window.setTimeout(() => {
      heldPatchRef.current = patchId;
      openPatchActions(patchId, group, assignedCount);
    }, 480);
  };

  const stopPatchHold = () => window.clearTimeout(holdTimerRef.current);
  const cancelPatchHold = (patchId) => {
    stopPatchHold();
    if (heldPatchRef.current === patchId) heldPatchRef.current = null;
  };

  useEffect(() => {
    if (!actionMenu) return undefined;
    const dismissOutside = (event) => {
      const target = event.target;
      const patchGroup = target.closest?.('[data-patch-id]');
      if (patchGroup?.dataset.patchId !== actionMenu.patchId && !target.closest?.('[data-patch-actions]')) {
        setActionMenu(null);
      }
    };
    const dismiss = () => setActionMenu(null);
    document.addEventListener('pointerdown', dismissOutside, true);
    window.addEventListener('resize', dismiss);
    window.addEventListener('scroll', dismiss, true);
    return () => {
      document.removeEventListener('pointerdown', dismissOutside, true);
      window.removeEventListener('resize', dismiss);
      window.removeEventListener('scroll', dismiss, true);
    };
  }, [actionMenu?.patchId]);

  useEffect(() => () => window.clearTimeout(holdTimerRef.current), []);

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
            <Fragment key={patch.id}>
              <span
                class={`patch-choice-group ${active ? 'is-active' : ''}`}
                data-patch-id={patch.id}
              >
              <button
                type="button"
                class="patch-choice"
                onPointerDown={(event) => startPatchHold(event, patch.id, assignedButtons.length)}
                onPointerUp={stopPatchHold}
                onPointerLeave={() => cancelPatchHold(patch.id)}
                onPointerCancel={() => cancelPatchHold(patch.id)}
                onContextMenu={(event) => {
                  event.preventDefault();
                  openPatchActions(patch.id, event.currentTarget.closest('.patch-choice-group'), assignedButtons.length);
                }}
                onKeyDown={(event) => {
                  if (event.key === 'ArrowDown' || event.key === 'ContextMenu' || (event.shiftKey && event.key === 'F10')) {
                    event.preventDefault();
                    openPatchActions(patch.id, event.currentTarget.closest('.patch-choice-group'), assignedButtons.length, true);
                  }
                }}
                onClick={() => {
                  if (heldPatchRef.current === patch.id) {
                    heldPatchRef.current = null;
                    return;
                  }
                  setActionMenu(null);
                  if (matchesBoard && !disabled && !active) onApply(patch);
                }}
                disabled={busy}
                aria-pressed={active}
                aria-label={`Patch ${patch.name}${active ? ', currently applied' : !matchesBoard ? ', saved for another board' : disabled ? ', not available to apply' : ''}. Tap to apply; hold or press down for actions.`}
                title={`${matchesBoard && !disabled && !active ? 'Tap to apply' : active ? 'Currently applied' : matchesBoard ? 'Apply unavailable' : 'Saved for a different board'} · Hold or press ↓ for patch actions`}
              >
                <span>{patch.name}</span>
                {assignedButtons.length > 0 && (
                  <span class="patch-footswitch-summary" title={`Footswitches ${assignedButtons.map((button) => button + 1).join(', ')}`}>
                    F{assignedButtons.map((button) => button + 1).join(' · F')}
                  </span>
                )}
                </button>
              </span>
              {actionMenu?.patchId === patch.id && createPortal(
                <div
                  class="patch-action-popover"
                  data-patch-actions={patch.id}
                  role="group"
                  aria-label={`Actions for ${patch.name}`}
                  style={{
                    top: `${actionMenu.position.top}px`,
                    left: `${actionMenu.position.left}px`,
                    width: `${actionMenu.position.width}px`,
                  }}
                >
                  {assignedButtons.map((button) => (
                    <button
                      type="button"
                      class="patch-action-unassign"
                      key={button}
                      onClick={() => {
                        onFootswitchUnassign?.(button, { type: 'patch_select', patchKey, mask: patch.mask });
                        setActionMenu(null);
                      }}
                      disabled={busy}
                      aria-label={`Remove footswitch ${button + 1} from patch ${patch.name}`}
                      title={`Remove footswitch ${button + 1}`}
                    >F{button + 1} ×</button>
                  ))}
                  <button
                    type="button"
                    class="patch-action-remove"
                    onClick={async () => {
                      setActionMenu(null);
                      if (await requestConfirm({
                        title: `Remove “${patch.name}”?`,
                        message: 'This saved patch will be deleted from the board.',
                        confirmLabel: 'Remove patch',
                        tone: 'danger',
                      })) onRemove(patch.id);
                    }}
                    disabled={busy}
                    aria-label={`Remove patch ${patch.name}`}
                    title={`Remove ${patch.name}`}
                  >×</button>
                  <button
                    type="button"
                    class={`patch-action-learn ${learning ? 'is-learning' : ''}`}
                    onClick={() => {
                      onFootswitchLearn?.({
                        type: 'patch_select',
                        patchKey,
                        mask: patch.mask,
                        ...(Array.isArray(patch.expression_assignments)
                          ? { expression_assignments: patch.expression_assignments }
                          : {}),
                      });
                      setActionMenu(null);
                    }}
                    disabled={busy || disabled || !footswitches?.available}
                    aria-label={learning ? `Cancel footswitch assignment for ${patch.name}` : `Assign a footswitch to patch ${patch.name}`}
                    title={learning ? 'Press a footswitch or click to cancel' : 'Assign a footswitch to this patch'}
                  >{learning ? 'PRESS…' : '+ FSW'}</button>
                </div>,
                document.body,
              )}
            </Fragment>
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
    </section>
  );
}

import { useCallback, useEffect, useState } from 'preact/hooks';
import {
  assignFootswitch,
  cancelFootswitchLearn,
  getFootswitches,
  saveExpressionPatch,
  startFootswitchLearn,
  unassignFootswitch,
} from '../protocol/SystemApi.js';

const ENABLE_TOGGLE = 'effect_enabled_toggle';
const LOOPER_COMMAND = 'looper_command';
const PATCH_SELECT = 'patch_select';
const NO_LEARNING = { active: false, type: ENABLE_TOGGLE, lane: -1, slot: -1, track: -1, parameter: '' };
const normalizeAction = (action) => ({
  button: action.button,
  type: action.typeName || (String(action.type || '').startsWith('footswitch_') ? ENABLE_TOGGLE : action.type) || ENABLE_TOGGLE,
  ...(action.typeName === LOOPER_COMMAND || action.type === LOOPER_COMMAND
    ? { track: action.track }
    : action.typeName === PATCH_SELECT || action.type === PATCH_SELECT
      ? {
        patchKey: String(action.patchKey || action.patch_key || '').toLowerCase(),
        mask: String(action.mask || '').toLowerCase(),
      }
      : { lane: action.lane, slot: action.slot }),
  ...(action.parameter ? { parameter: action.parameter } : {}),
});
const actionKey = ({ button, type = ENABLE_TOGGLE, lane, slot, track, patchKey, mask, parameter = '' }) => (
  type === LOOPER_COMMAND
    ? `${button}:${type}:track:${track}`
    : type === PATCH_SELECT
      ? `${button}:${type}:${String(patchKey || '').toLowerCase()}:${String(mask || '').toLowerCase()}`
      : `${button}:${type}:${lane}:${slot}:${parameter}`
);
const sameTarget = (left, right) => left.type === right.type && (left.type === LOOPER_COMMAND
  ? left.track === right.track
  : left.type === PATCH_SELECT
    ? left.patchKey === (right.patchKey || right.patch_key)
    : left.lane === right.lane && left.slot === right.slot
      && (left.parameter || '') === (right.parameter || ''));

function normalizeState(state) {
  const actions = (state.actions || state.assignments || []).map(normalizeAction);
  return {
    ...state,
    actions,
    assignments: actions.filter((action) => action.type === ENABLE_TOGGLE),
    learning: state.learning?.active ? { ...NO_LEARNING, ...state.learning } : NO_LEARNING,
  };
}

export function useFootswitches(commands, showError) {
  const [footswitches, setFootswitches] = useState(null);

  const cancelLearning = useCallback(async () => {
    if (!footswitches?.learning?.active) return;
    setFootswitches((current) => ({ ...current, learning: NO_LEARNING }));
    try { await cancelFootswitchLearn(); }
    catch (problem) { showError(problem); }
  }, [footswitches, showError]);

  const startOrCancelLearning = useCallback(async (laneOrAction, slot) => {
    const action = typeof laneOrAction === 'object'
      ? { type: ENABLE_TOGGLE, ...laneOrAction }
      : { type: ENABLE_TOGGLE, lane: laneOrAction, slot };
    const isSameTarget = footswitches?.learning?.active && sameTarget(footswitches.learning, action);
    if (isSameTarget) {
      await cancelLearning();
      return;
    }
    setFootswitches((current) => ({ ...current, learning: { active: true, ...action } }));
    try {
      if (action.type === PATCH_SELECT && Array.isArray(action.expression_assignments)) {
        await saveExpressionPatch(action.patchKey || action.patch_key, action.expression_assignments);
      }
      await startFootswitchLearn(action);
    }
    catch (problem) {
      setFootswitches((current) => ({ ...current, learning: NO_LEARNING }));
      showError(problem);
    }
  }, [cancelLearning, footswitches, showError]);

  const unassign = useCallback(async (button, laneOrAction, slot) => {
    const action = typeof laneOrAction === 'object'
      ? { type: ENABLE_TOGGLE, ...laneOrAction, button }
      : { button, type: ENABLE_TOGGLE, lane: laneOrAction, slot };
    const previous = footswitches;
    setFootswitches((current) => ({
      ...current,
      actions: current?.actions?.filter((candidate) => actionKey(candidate) !== actionKey(action)) || [],
      assignments: current?.assignments?.filter((candidate) => actionKey(candidate) !== actionKey(action)) || [],
    }));
    try { await unassignFootswitch(button, action); }
    catch (problem) {
      setFootswitches(previous);
      showError(problem);
    }
  }, [footswitches, showError]);

  const refreshAssignments = useCallback(async () => {
    const state = await getFootswitches();
    const normalized = normalizeState(state);
    setFootswitches(normalized);
    return normalized;
  }, []);

  const replaceAssignments = useCallback(async (assignments) => {
    const currentState = await getFootswitches();
    const current = normalizeState(currentState).actions;
    const wanted = assignments.map(normalizeAction);
    const wantedKeys = new Set(wanted.map(actionKey));
    const currentKeys = new Set(current.map(actionKey));
    try {
      for (const assignment of current) {
        if (!wantedKeys.has(actionKey(assignment))) {
          await unassignFootswitch(assignment.button, assignment);
        }
      }
      for (const assignment of wanted) {
        if (!currentKeys.has(actionKey(assignment))) {
          await assignFootswitch(assignment.button, assignment);
        }
      }
      await refreshAssignments();
    } catch (problem) {
      await refreshAssignments().catch(() => {});
      throw problem;
    }
  }, [refreshAssignments]);

  useEffect(() => {
    refreshAssignments().catch(showError);
  }, [refreshAssignments, showError]);

  useEffect(() => commands.subscribe((event) => {
    if (event.type === 'footswitch_action_assigned' || event.type === 'footswitch_assigned') {
      setFootswitches((current) => {
        const assignment = normalizeAction(event);
        const exists = current?.actions?.some((candidate) => actionKey(candidate) === actionKey(assignment));
        const actions = exists ? current.actions : [...(current?.actions || []), assignment];
        return {
          ...current,
          learning: NO_LEARNING,
          actions,
          assignments: actions.filter((action) => action.type === ENABLE_TOGGLE),
        };
      });
      return;
    }
    if (event.type === 'footswitch_action_unassigned' || event.type === 'footswitch_unassigned') {
      setFootswitches((current) => {
        const removed = normalizeAction(event);
        const actions = current?.actions?.filter((action) => actionKey(action) !== actionKey(removed)) || [];
        return { ...current, actions, assignments: actions.filter((action) => action.type === ENABLE_TOGGLE) };
      });
      return;
    }
    if (event.type === 'footswitch_action_learn_started' || event.type === 'footswitch_learn_started') {
      setFootswitches((current) => ({
        ...current,
        learning: {
          active: true,
          type: event.typeName || ENABLE_TOGGLE,
          lane: event.lane,
          slot: event.slot,
          track: event.track,
          patchKey: event.patchKey,
          mask: event.mask,
          parameter: event.parameter || '',
        },
      }));
      return;
    }
    if (event.type === 'footswitch_learn_cancelled') {
      setFootswitches((current) => ({ ...current, learning: NO_LEARNING }));
    }
  }), [commands]);

  return {
    footswitches,
    cancelLearning,
    startOrCancelLearning,
    unassign,
    refreshAssignments,
    replaceAssignments,
  };
}

import { useCallback, useEffect, useState } from 'preact/hooks';
import {
  assignExpression,
  clearExpressionCalibration,
  getExpressionConfiguration,
  saveExpressionCalibration,
  syncExpressionConfiguration,
  unassignExpression,
} from '../protocol/SystemApi.js';

const EMPTY_STATE = { available: true, calibrations: [], assignments: [] };
const assignmentKey = ({ pedal, lane, slot, parameter }) => `${pedal}:${lane}:${slot}:${parameter}`;

function normalizeState(state) {
  return {
    ...state,
    calibrations: Array.from({ length: 2 }, (_, pedal) => (
      state.calibrations?.find((item) => item.pedal === pedal) || {
        pedal, configured: false, heel: 0, toe: 1,
      }
    )),
    assignments: (state.assignments || []).map((assignment) => ({
      pedal: Number(assignment.pedal),
      lane: Number(assignment.lane),
      slot: Number(assignment.slot),
      parameter: assignment.parameter,
    })),
  };
}

export function useExpressionAssignments(daisyOnline, showError) {
  const [expressions, setExpressions] = useState(EMPTY_STATE);

  const refresh = useCallback(async () => {
    const state = normalizeState(await getExpressionConfiguration());
    setExpressions(state);
    return state;
  }, []);

  const sync = useCallback(async () => {
    const state = normalizeState(await syncExpressionConfiguration());
    setExpressions(state);
    return state;
  }, []);

  useEffect(() => {
    refresh().catch(showError);
  }, [refresh, showError]);

  useEffect(() => {
    if (daisyOnline) sync().catch((problem) => {
      if (!/timeout|unavailable|failed to fetch|network/i.test(problem?.message || '')) showError(problem);
    });
  }, [daisyOnline, sync, showError]);

  const assign = useCallback(async (pedal, lane, slot, parameter) => {
    const target = { pedal, lane, slot, parameter };
    const previous = expressions;
    setExpressions((current) => ({
      ...current,
      assignments: [
        ...(current.assignments || []).filter((item) => item.lane !== lane
          || item.slot !== slot || item.parameter !== parameter),
        target,
      ],
    }));
    try {
      setExpressions(normalizeState(await assignExpression(pedal, lane, slot, parameter)));
    } catch (problem) {
      setExpressions(previous);
      showError(problem);
    }
  }, [expressions, showError]);

  const unassign = useCallback(async (pedal, lane, slot, parameter) => {
    const previous = expressions;
    setExpressions((current) => ({
      ...current,
      assignments: (current.assignments || []).filter((item) => assignmentKey(item)
        !== assignmentKey({ pedal, lane, slot, parameter })),
    }));
    try {
      setExpressions(normalizeState(await unassignExpression(pedal, lane, slot, parameter)));
    } catch (problem) {
      setExpressions(previous);
      showError(problem);
    }
  }, [expressions, showError]);

  const setCalibration = useCallback(async (pedal, heel, toe) => {
    try {
      setExpressions(normalizeState(await saveExpressionCalibration(pedal, heel, toe)));
    } catch (problem) {
      showError(problem);
      throw problem;
    }
  }, [showError]);

  const resetCalibration = useCallback(async (pedal) => {
    try {
      setExpressions(normalizeState(await clearExpressionCalibration(pedal)));
    } catch (problem) {
      showError(problem);
      throw problem;
    }
  }, [showError]);

  const replaceAssignments = useCallback(async (assignments) => {
    // Read the ESP32's stored configuration before diffing. The React copy can
    // briefly lag after preset loads, footswitch recalls, or Daisy reconnects.
    const currentState = normalizeState(await getExpressionConfiguration());
    setExpressions(currentState);
    const current = currentState.assignments || [];
    const wanted = assignments.map((assignment) => ({
      pedal: Number(assignment.pedal), lane: Number(assignment.lane),
      slot: Number(assignment.slot), parameter: assignment.parameter,
    }));
    const wantedKeys = new Set(wanted.map(assignmentKey));
    const currentKeys = new Set(current.map(assignmentKey));
    try {
      for (const assignment of current) {
        if (!wantedKeys.has(assignmentKey(assignment))) {
          await unassignExpression(assignment.pedal, assignment.lane, assignment.slot, assignment.parameter);
        }
      }
      for (const assignment of wanted) {
        if (!currentKeys.has(assignmentKey(assignment))) {
          await assignExpression(assignment.pedal, assignment.lane, assignment.slot, assignment.parameter);
        }
      }
      await refresh();
    } catch (problem) {
      await refresh().catch(() => {});
      throw problem;
    }
  }, [refresh]);

  return { expressions, assign, unassign, setCalibration, resetCalibration, replaceAssignments, refresh, sync };
}

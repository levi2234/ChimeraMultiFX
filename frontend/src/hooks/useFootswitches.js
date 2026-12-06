import { useCallback, useEffect, useState } from 'preact/hooks';
import {
  cancelFootswitchLearn,
  getFootswitches,
  startFootswitchLearn,
  unassignFootswitch,
} from '../protocol/SystemApi.js';

const NO_LEARNING = { active: false, lane: -1, slot: -1 };

export function useFootswitches(commands, showError) {
  const [footswitches, setFootswitches] = useState(null);

  const cancelLearning = useCallback(async () => {
    if (!footswitches?.learning?.active) return;
    setFootswitches((current) => ({ ...current, learning: NO_LEARNING }));
    try { await cancelFootswitchLearn(); }
    catch (problem) { showError(problem); }
  }, [footswitches, showError]);

  const startOrCancelLearning = useCallback(async (lane, slot) => {
    const isSameTarget = footswitches?.learning?.active
      && footswitches.learning.lane === lane
      && footswitches.learning.slot === slot;
    if (isSameTarget) {
      await cancelLearning();
      return;
    }
    setFootswitches((current) => ({ ...current, learning: { active: true, lane, slot } }));
    try { await startFootswitchLearn(lane, slot); }
    catch (problem) {
      setFootswitches((current) => ({ ...current, learning: NO_LEARNING }));
      showError(problem);
    }
  }, [cancelLearning, footswitches, showError]);

  const unassign = useCallback(async (button, lane, slot) => {
    const previous = footswitches;
    setFootswitches((current) => ({
      ...current,
      assignments: current?.assignments?.filter((assignment) => !(assignment.button === button
        && assignment.lane === lane && assignment.slot === slot)) || [],
    }));
    try { await unassignFootswitch(button, lane, slot); }
    catch (problem) {
      setFootswitches(previous);
      showError(problem);
    }
  }, [footswitches, showError]);

  useEffect(() => {
    getFootswitches().then(setFootswitches).catch(showError);
  }, [showError]);

  useEffect(() => commands.subscribe((event) => {
    if (event.type === 'footswitch_assigned') {
      setFootswitches((current) => {
        const assignment = { button: event.button, lane: event.lane, slot: event.slot };
        const exists = current?.assignments?.some((candidate) => candidate.button === assignment.button
          && candidate.lane === assignment.lane && candidate.slot === assignment.slot);
        return {
          ...current,
          learning: NO_LEARNING,
          assignments: exists ? current.assignments : [...(current?.assignments || []), assignment],
        };
      });
      return;
    }
    if (event.type === 'footswitch_unassigned') {
      setFootswitches((current) => ({
        ...current,
        assignments: current?.assignments?.filter((assignment) => !(assignment.button === event.button
          && assignment.lane === event.lane && assignment.slot === event.slot)) || [],
      }));
      return;
    }
    if (event.type === 'footswitch_learn_started') {
      setFootswitches((current) => ({
        ...current,
        learning: { active: true, lane: event.lane, slot: event.slot },
      }));
      return;
    }
    if (event.type === 'footswitch_learn_cancelled') {
      setFootswitches((current) => ({ ...current, learning: NO_LEARNING }));
    }
  }), [commands]);

  return { footswitches, cancelLearning, startOrCancelLearning, unassign };
}

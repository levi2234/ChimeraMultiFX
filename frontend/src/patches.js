const PATCH_STORAGE_KEY = 'chimera.effect-patches.v1';
const MAX_PATCH_EXPRESSION_ASSIGNMENTS = 32;

export function isValidExpressionAssignments(assignments) {
  if (!Array.isArray(assignments) || assignments.length > MAX_PATCH_EXPRESSION_ASSIGNMENTS) return false;
  const targets = new Set();
  return assignments.every((assignment) => {
    if (!assignment || !Number.isInteger(assignment.pedal)
      || assignment.pedal < 0 || assignment.pedal > 1
      || !Number.isInteger(assignment.lane) || assignment.lane < 0 || assignment.lane > 3
      || !Number.isInteger(assignment.slot) || assignment.slot < 0 || assignment.slot > 7
      || typeof assignment.parameter !== 'string' || !/^[A-Za-z0-9_]{1,23}$/.test(assignment.parameter)) return false;
    const target = `${assignment.lane}:${assignment.slot}:${assignment.parameter}`;
    if (targets.has(target)) return false;
    targets.add(target);
    return true;
  });
}

export function expressionAssignmentsForBoard(assignments, lanes) {
  if (!Array.isArray(assignments)) return [];
  return assignments.filter((assignment) => {
    const lane = lanes?.[Number(assignment.lane)];
    const effect = lane?.effects?.find((item) => Number(item.slot) === Number(assignment.slot))
      || lane?.effects?.[Number(assignment.slot)];
    return effect && Object.hasOwn(effect.params || {}, assignment.parameter);
  }).map((assignment) => ({
    pedal: Number(assignment.pedal),
    lane: Number(assignment.lane),
    slot: Number(assignment.slot),
    parameter: assignment.parameter,
  })).filter((assignment) => isValidExpressionAssignments([assignment]));
}

export function expressionAssignmentSignature(assignments) {
  return (assignments || []).map(({ pedal, lane, slot, parameter }) => (
    `${Number(pedal)}:${Number(lane)}:${Number(slot)}:${parameter}`
  )).sort().join('|');
}

export function readEffectPatches() {
  try {
    const patches = JSON.parse(window.localStorage.getItem(PATCH_STORAGE_KEY) || '[]');
    if (!Array.isArray(patches)) return [];
    return patches.filter((patch) => patch
      && typeof patch.id === 'string'
      && typeof patch.name === 'string'
      && typeof patch.board === 'string'
      && typeof patch.mask === 'string'
      && /^[0-9a-f]{8}$/i.test(patch.mask)
      && (patch.expression_assignments === undefined
        || isValidExpressionAssignments(patch.expression_assignments)));
  } catch {
    return [];
  }
}

export function writeEffectPatches(patches) {
  try {
    window.localStorage.setItem(PATCH_STORAGE_KEY, JSON.stringify(patches));
  } catch {
    // Keep patches usable for this session when browser storage is unavailable.
  }
}

export function effectBoardSignature(lanes) {
  return JSON.stringify(lanes.map((lane) => ({
    lane: lane.lane,
    effects: [...lane.effects]
      .sort((a, b) => a.slot - b.slot)
      .map((effect) => [effect.slot, effect.name]),
  })));
}

export function effectEnabledMask(lanes) {
  let mask = 0;
  lanes.forEach((lane) => lane.effects.forEach((effect) => {
    if (!effect.enabled) return;
    const bit = lane.lane * 8 + effect.slot;
    mask = (mask | (1 << bit)) >>> 0;
  }));
  return mask.toString(16).padStart(8, '0');
}

export function effectPatchKey(id) {
  let hash = 0x811c9dc5;
  for (let index = 0; index < id.length; index += 1) {
    hash ^= id.charCodeAt(index);
    hash = Math.imul(hash, 0x01000193);
  }
  return (hash >>> 0).toString(16).padStart(8, '0');
}

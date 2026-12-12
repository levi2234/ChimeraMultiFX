const PATCH_STORAGE_KEY = 'chimera.effect-patches.v1';

export function readEffectPatches() {
  try {
    const patches = JSON.parse(window.localStorage.getItem(PATCH_STORAGE_KEY) || '[]');
    if (!Array.isArray(patches)) return [];
    return patches.filter((patch) => patch
      && typeof patch.id === 'string'
      && typeof patch.name === 'string'
      && typeof patch.board === 'string'
      && typeof patch.mask === 'string'
      && /^[0-9a-f]{8}$/i.test(patch.mask));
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

const SYSTEM_REQUEST_TIMEOUT_MS = 3000;

async function requestApi(path, options = {}) {
  const controller = new AbortController();
  const timer = window.setTimeout(() => controller.abort(), SYSTEM_REQUEST_TIMEOUT_MS);
  try {
    const response = await fetch(`/api/v1${path}`, {
      cache: 'no-store',
      ...options,
      headers: { Accept: 'application/json', ...options.headers },
      signal: controller.signal,
    });
    const body = await response.json().catch(() => ({}));
    if (!response.ok) throw new Error(body.error || `System API HTTP ${response.status}`);
    return body;
  } catch (problem) {
    if (problem?.name === 'AbortError') throw new Error('System API timeout');
    throw problem;
  } finally {
    window.clearTimeout(timer);
  }
}

export function getSystemStatus() {
  return requestApi('/system');
}

export function restartDaisy() {
  return requestApi('/system/restart/daisy', { method: 'POST' });
}

export function restartEsp32() {
  return requestApi('/system/restart/esp32', { method: 'POST' });
}

export function getFootswitches() {
  return requestApi('/footswitches');
}

function footswitchParameters(button, laneOrAction, slot) {
  const action = typeof laneOrAction === 'object'
    ? laneOrAction
    : { lane: laneOrAction, slot, type: 'effect_enabled_toggle' };
  const parameters = new URLSearchParams({
    button,
    type: action.type || 'effect_enabled_toggle',
  });
  if (action.type === 'looper_command') parameters.set('track', action.track);
  else if (action.type === 'patch_select') {
    parameters.set('patch_key', action.patchKey || action.patch_key);
    parameters.set('mask', action.mask);
  }
  else {
    parameters.set('lane', action.lane);
    parameters.set('slot', action.slot);
  }
  if (action.parameter) parameters.set('parameter', action.parameter);
  return parameters;
}

export function assignFootswitch(button, laneOrAction, slot) {
  const parameters = footswitchParameters(button, laneOrAction, slot);
  return requestApi(`/footswitches?${parameters}`, { method: 'POST' });
}

export function unassignFootswitch(button, laneOrAction, slot) {
  const parameters = footswitchParameters(button, laneOrAction, slot);
  return requestApi(`/footswitches?${parameters}`, { method: 'DELETE' });
}

export function listPresets() {
  return requestApi('/presets');
}

export function getPreset(id) {
  return requestApi(`/presets?id=${encodeURIComponent(id)}`);
}

export function savePreset(id, preset) {
  return requestApi(`/presets?id=${encodeURIComponent(id)}`, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(preset),
  });
}

export function deletePreset(id) {
  return requestApi(`/presets?id=${encodeURIComponent(id)}`, { method: 'DELETE' });
}

export function startFootswitchLearn(laneOrAction, slot) {
  const action = typeof laneOrAction === 'object'
    ? laneOrAction
    : { lane: laneOrAction, slot, type: 'effect_enabled_toggle' };
  const parameters = footswitchParameters(0, action);
  parameters.delete('button');
  return requestApi(`/footswitches/learn?${parameters}`, { method: 'POST' });
}

export function cancelFootswitchLearn() {
  return requestApi('/footswitches/learn', { method: 'DELETE' });
}

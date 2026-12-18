const SYSTEM_REQUEST_TIMEOUT_MS = 3000;

async function requestApi(path, options = {}, timeoutMs = SYSTEM_REQUEST_TIMEOUT_MS) {
  const controller = new AbortController();
  const timer = window.setTimeout(() => controller.abort(), timeoutMs);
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

export function getFootswitchLiveStatus() {
  return requestApi('/footswitches?live=1');
}

export function getExpressionConfiguration() {
  return requestApi('/expressions');
}

export function syncExpressionConfiguration() {
  return requestApi('/expressions/sync', { method: 'POST' }, 15000);
}

export function saveExpressionPatch(patchKey, assignments) {
  return requestApi(`/expressions/patch?${new URLSearchParams({ patch_key: patchKey })}`, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ assignments }),
  });
}

export function deleteExpressionPatch(patchKey) {
  return requestApi(`/expressions/patch?${new URLSearchParams({ patch_key: patchKey })}`, { method: 'DELETE' });
}

function expressionTarget(pedal, lane, slot, parameter) {
  return new URLSearchParams({ pedal, lane, slot, parameter });
}

export function assignExpression(pedal, lane, slot, parameter) {
  return requestApi(`/expressions/assign?${expressionTarget(pedal, lane, slot, parameter)}`, { method: 'POST' });
}

export function unassignExpression(pedal, lane, slot, parameter) {
  return requestApi(`/expressions/assign?${expressionTarget(pedal, lane, slot, parameter)}`, { method: 'DELETE' });
}

export function saveExpressionCalibration(pedal, heel, toe) {
  const parameters = new URLSearchParams({ pedal, heel, toe });
  return requestApi(`/expressions/calibration?${parameters}`, { method: 'POST' });
}

export function clearExpressionCalibration(pedal) {
  return requestApi(`/expressions/calibration?${new URLSearchParams({ pedal })}`, { method: 'DELETE' });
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

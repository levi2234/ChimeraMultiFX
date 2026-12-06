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

export function assignFootswitch(button, lane, slot) {
  const parameters = new URLSearchParams({ button, lane, slot });
  return requestApi(`/footswitches?${parameters}`, { method: 'POST' });
}

export function unassignFootswitch(button, lane, slot) {
  const parameters = new URLSearchParams({ button, lane, slot });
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

export function startFootswitchLearn(lane, slot) {
  const parameters = new URLSearchParams({ lane, slot });
  return requestApi(`/footswitches/learn?${parameters}`, { method: 'POST' });
}

export function cancelFootswitchLearn() {
  return requestApi('/footswitches/learn', { method: 'DELETE' });
}

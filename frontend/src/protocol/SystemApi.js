const SYSTEM_REQUEST_TIMEOUT_MS = 3000;

async function requestSystem(path, options = {}) {
  const controller = new AbortController();
  const timer = window.setTimeout(() => controller.abort(), SYSTEM_REQUEST_TIMEOUT_MS);
  try {
    const response = await fetch(`/api/v1/system${path}`, {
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
  return requestSystem('');
}

export function restartDaisy() {
  return requestSystem('/restart/daisy', { method: 'POST' });
}

export function restartEsp32() {
  return requestSystem('/restart/esp32', { method: 'POST' });
}

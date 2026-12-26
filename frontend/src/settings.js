const STORAGE_KEY = 'chimera.ui.preferences.v1';

const DEFAULT_UI_PREFERENCES = {
  theme: 'system',
  style: 'classic',
  motion: 'system',
  density: 'comfortable',
};

const OPTIONS = {
  theme: new Set(['system', 'light', 'dark', 'navy', 'aquamarine', 'desert']),
  style: new Set(['classic', 'neo-brutalist']),
  motion: new Set(['system', 'normal', 'reduced']),
  density: new Set(['comfortable', 'compact']),
};

export function loadUiPreferences() {
  try {
    const stored = JSON.parse(window.localStorage.getItem(STORAGE_KEY) || '{}');
    if (stored.theme === 'rainbow') stored.theme = 'aquamarine';
    return Object.fromEntries(Object.entries(DEFAULT_UI_PREFERENCES).map(([key, fallback]) => [
      key,
      OPTIONS[key].has(stored[key]) ? stored[key] : fallback,
    ]));
  } catch {
    return { ...DEFAULT_UI_PREFERENCES };
  }
}

export function applyUiPreferences(preferences) {
  const root = document.documentElement;
  root.dataset.theme = preferences.theme;
  root.dataset.style = preferences.style;
  root.dataset.motion = preferences.motion;
  root.dataset.density = preferences.density;
}

export function saveUiPreferences(preferences) {
  window.localStorage.setItem(STORAGE_KEY, JSON.stringify(preferences));
  applyUiPreferences(preferences);
}

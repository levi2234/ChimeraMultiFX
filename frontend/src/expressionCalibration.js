const STORAGE_KEY = 'chimera.expression.calibration.v1';
const EMPTY_CALIBRATION = { heel: null, toe: null };

export function loadExpressionCalibration() {
  try {
    const saved = JSON.parse(window.localStorage.getItem(STORAGE_KEY) || '{}');
    const point = (value) => Number.isFinite(value) && value >= 0 && value <= 1 ? value : null;
    return { heel: point(saved.heel), toe: point(saved.toe) };
  } catch {
    return { ...EMPTY_CALIBRATION };
  }
}

export function saveExpressionCalibration(calibration) {
  const point = (value) => Number.isFinite(value) && value >= 0 && value <= 1 ? value : null;
  const saved = { heel: point(calibration.heel), toe: point(calibration.toe) };
  window.localStorage.setItem(STORAGE_KEY, JSON.stringify(saved));
  return saved;
}

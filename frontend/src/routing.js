export function endpointRouteLabel(side, value) {
  if (typeof value !== 'string') return '-';
  const route = value.trim().toLowerCase();
  if (side === 'input') {
    if (route === 'in1') return 'IN 1';
    if (route === 'in2') return 'IN 2';
    if (route === 'mix') return 'IN 1 & 2';
    const laneMatch = /^lane([0-3])$/.exec(route);
    if (laneMatch) return `FX ${Number(laneMatch[1]) + 1}`;
    return '-';
  }

  if (route === 'out1') return 'OUT 1';
  if (route === 'out2') return 'OUT 2';
  if (route === 'both') return 'OUT 1 & 2';
  return '-';
}

export function routeChoiceLabel(value, side) {
  if (value === 'none') return side === 'input' ? 'No input' : 'Internal only';
  if (value === 'in1') return 'Input 1';
  if (value === 'in2') return 'Input 2';
  if (value === 'mix') return 'Inputs 1 & 2 (mono mix)';
  if (value === 'out1') return 'Output 1';
  if (value === 'out2') return 'Output 2';
  if (value === 'both') return 'Outputs 1 & 2';
  const laneMatch = /^lane([0-3])$/.exec(value || '');
  if (laneMatch) return `FX ${Number(laneMatch[1]) + 1}`;
  return value || '-';
}

export function inputFeedsEarlierLane(source, targetLane) {
  const laneMatch = /^lane([0-3])$/.exec(source || '');
  return !laneMatch || Number(laneMatch[1]) < targetLane;
}

const EFFECT_COLORS = {
  boost: '#d99b78',
  TubeScreamer: '#6ca889',
  KlonCentaur: '#c7a55b',
  BigMuffPi: '#9a83a2',
  FulltoneOCD: '#d58b6f',
  chorus: '#55ad91',
  tremolo: '#69a8a1',
  mxr_phase90: '#d9b64b',
  boss_bf2: '#7197ab',
  TCSubNUp: '#55ad91',
  compressor: '#e9857f',
  noisegate: '#72a58a',
  lowpass: '#6ca89e',
  highpass: '#7197ab',
  bandpass: '#6e9fb1',
  notch: '#68a395',
  eq: '#d9b64b',
  autowah: '#c99b67',
};

const EFFECT_GLYPHS = {
  boost: '↑',
  TubeScreamer: '↯',
  KlonCentaur: '♞',
  BigMuffPi: 'π',
  FulltoneOCD: '◇',
  chorus: '≈',
  tremolo: '⌇',
  mxr_phase90: 'Φ',
  boss_bf2: '⨝',
  TCSubNUp: '↕',
  compressor: '↔',
  noisegate: '⊣',
  lowpass: '⌁',
  highpass: '⌁',
  bandpass: '◇',
  notch: '⌄',
  eq: '≡',
  autowah: '◒',
};

const EFFECT_LABELS = {
  compressor: 'COMP',
  eq: 'EQ',
  FulltoneOCD: 'Fulltone OCD',
  TCSubNUp: "TC Electronic Sub 'N' Up",
};

const EFFECT_TYPES = [
  { id: 'distortion', label: 'Distortion' },
  { id: 'modulation', label: 'Modulation' },
  { id: 'time', label: 'Time' },
  { id: 'dynamics', label: 'Dynamics' },
  { id: 'filter', label: 'Filter' },
];

const TYPE_BY_ID = Object.fromEntries(EFFECT_TYPES.map((type) => [type.id, type]));

const LEGACY_TYPE_BY_EFFECT = {
  boost: TYPE_BY_ID.distortion,
  TubeScreamer: TYPE_BY_ID.distortion,
  KlonCentaur: TYPE_BY_ID.distortion,
  BigMuffPi: TYPE_BY_ID.distortion,
  FulltoneOCD: TYPE_BY_ID.distortion,
  chorus: TYPE_BY_ID.modulation,
  tremolo: TYPE_BY_ID.modulation,
  mxr_phase90: TYPE_BY_ID.modulation,
  boss_bf2: TYPE_BY_ID.modulation,
  TCSubNUp: TYPE_BY_ID.modulation,
  compressor: TYPE_BY_ID.dynamics,
  noisegate: TYPE_BY_ID.dynamics,
  lowpass: TYPE_BY_ID.filter,
  highpass: TYPE_BY_ID.filter,
  bandpass: TYPE_BY_ID.filter,
  notch: TYPE_BY_ID.filter,
  eq: TYPE_BY_ID.filter,
  autowah: TYPE_BY_ID.filter,
};

export function effectColor(name) {
  return EFFECT_COLORS[name] || '#9a83a2';
}

export function effectGlyph(name) {
  return EFFECT_GLYPHS[name] || '∿';
}

export function effectLabel(name) {
  return EFFECT_LABELS[name] || name;
}

export function effectType(name) {
  return LEGACY_TYPE_BY_EFFECT[name] || { id: 'other', label: 'Other' };
}

export function groupEffectsByType(effects) {
  const groups = new Map(EFFECT_TYPES.map((type) => [type.id, { ...type, effects: [] }]));
  effects.forEach((effect) => {
    const name = typeof effect === 'string' ? effect : effect.name;
    const category = typeof effect === 'string' ? null : effect.category;
    const type = TYPE_BY_ID[category] || effectType(name);
    if (!groups.has(type.id)) groups.set(type.id, { ...type, effects: [] });
    groups.get(type.id).effects.push(name);
  });
  return [...groups.values()].filter((group) => group.effects.length);
}

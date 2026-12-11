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
  sub_n_up: '#8ca765',
  boss_dd3: '#d2c9b7',
  carbon_copy: '#4f8f78',
  hall_reverb: '#8076b5',
  plate_reverb: '#8c83ba',
  room_reverb: '#746ca5',
  compressor: '#e9857f',
  noisegate: '#72a58a',
  lowpass: '#6ca89e',
  highpass: '#7197ab',
  bandpass: '#6e9fb1',
  notch: '#68a395',
  eq: '#d9b64b',
  autowah: '#c99b67',
  boss_bd2: '#5b8fc4',
  killswitch: '#8f938e',
  ehx_qtron: '#c99b67',
  tuner: '#3d9b89',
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
  sub_n_up: '±',
  boss_dd3: '↻',
  carbon_copy: '∞',
  hall_reverb: '◌',
  plate_reverb: '▱',
  room_reverb: '⌂',
  compressor: '↔',
  noisegate: '⊣',
  lowpass: '⌁',
  highpass: '⌁',
  bandpass: '◇',
  notch: '⌄',
  eq: '≡',
  autowah: '◒',
  boss_bd2: 'BD',
  killswitch: '×',
  ehx_qtron: '∿',
  tuner: 'T',
};

const EFFECT_LABELS = {
  tuner: 'Tuner',
  boss_bd2: 'Boss BD-2',
  killswitch: 'Kill Switch',
  ehx_qtron: 'EHX Q-Tron',
  compressor: 'COMP',
  eq: 'EQ',
  FulltoneOCD: 'Fulltone OCD',
  sub_n_up: "Sub 'N' Up",
  boss_dd3: 'Boss DD-3',
  carbon_copy: 'MXR Carbon Copy',
  hall_reverb: 'Hall Reverb',
  plate_reverb: 'Plate Reverb',
  room_reverb: 'Room Reverb',
};

const EFFECT_IDS_BY_LABEL = {
  ...Object.fromEntries(Object.entries(EFFECT_LABELS).map(([id, label]) => [label, id])),
  BossBD2: 'boss_bd2',
  KillSwitch: 'killswitch',
  QTron: 'ehx_qtron',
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
  sub_n_up: TYPE_BY_ID.modulation,
  boss_dd3: TYPE_BY_ID.time,
  carbon_copy: TYPE_BY_ID.time,
  hall_reverb: TYPE_BY_ID.time,
  plate_reverb: TYPE_BY_ID.time,
  room_reverb: TYPE_BY_ID.time,
  compressor: TYPE_BY_ID.dynamics,
  noisegate: TYPE_BY_ID.dynamics,
  tuner: TYPE_BY_ID.dynamics,
  lowpass: TYPE_BY_ID.filter,
  highpass: TYPE_BY_ID.filter,
  bandpass: TYPE_BY_ID.filter,
  notch: TYPE_BY_ID.filter,
  eq: TYPE_BY_ID.filter,
  autowah: TYPE_BY_ID.filter,
  boss_bd2: TYPE_BY_ID.distortion,
  killswitch: TYPE_BY_ID.modulation,
  ehx_qtron: TYPE_BY_ID.filter,
};

export function effectColor(name) {
  return EFFECT_COLORS[name] || '#9a83a2';
}

export function effectGlyph(name) {
  return EFFECT_GLYPHS[name] || '∿';
}

export function effectId(name) {
  return EFFECT_IDS_BY_LABEL[name] || name;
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

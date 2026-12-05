export const EFFECT_COLORS = {
  distortion: '#e9857f',
  bitcrusher: '#d58d78',
  overdrive: '#df786f',
  boost: '#d99b78',
  TubeScreamer: '#6ca889',
  KlonCentaur: '#c7a55b',
  ProcoRAT: '#c96f69',
  BigMuffPi: '#9a83a2',
  FulltoneOCD: '#d58b6f',
  BossBD2: '#7197ab',
  chorus: '#55ad91',
  tremolo: '#69a8a1',
  boss_ce2: '#61a697',
  mxr_phase90: '#d9b64b',
  boss_bf2: '#7197ab',
  TCSubNUp: '#55ad91',
  delay: '#55ad91',
  DeluxeMemoryMan: '#7f91ae',
  StrymonBluesky: '#6f9bb2',
  compressor: '#e9857f',
  noisegate: '#72a58a',
  sustain: '#d9b64b',
  lowpass: '#6ca89e',
  highpass: '#7197ab',
  bandpass: '#6e9fb1',
  notch: '#68a395',
  eq: '#d9b64b',
  autowah: '#c99b67',
  CryBabyMutron: '#c4a651',
};

export const EFFECT_GLYPHS = {
  distortion: '∿',
  bitcrusher: '▥',
  overdrive: '⌁',
  boost: '↑',
  TubeScreamer: '↯',
  KlonCentaur: '♞',
  ProcoRAT: '⚲',
  BigMuffPi: 'π',
  FulltoneOCD: '◇',
  BossBD2: '◆',
  chorus: '≈',
  tremolo: '⌇',
  boss_ce2: '⚹ ',
  mxr_phase90: 'Φ',
  boss_bf2: '⨝',
  TCSubNUp: '↕',
  delay: '◉',
  DeluxeMemoryMan: '⧖',
  StrymonBluesky: '☁',
  compressor: '↔',
  noisegate: '⊣',
  sustain: '∞',
  lowpass: '⌁',
  highpass: '⌁',
  bandpass: '◇',
  notch: '⌄',
  eq: '≡',
  autowah: '◒',
  CryBabyMutron: '⤿',
};

export const EFFECT_LABELS = {
  compressor: 'COMP',
  eq: 'EQ',
  StrymonBluesky: 'REVERB',
  delay: 'DELAY',
  FulltoneOCD: 'Fulltone OCD',
  BossBD2: 'BOSS BD-2 Blues Driver',
  TCSubNUp: "TC Electronic Sub 'N' Up",
};

export const EFFECT_TYPES = [
  { id: 'distortion', label: 'Distortion' },
  { id: 'modulation', label: 'Modulation' },
  { id: 'time', label: 'Time' },
  { id: 'dynamics', label: 'Dynamics' },
  { id: 'filter', label: 'Filter' },
];

const TYPE_BY_ID = Object.fromEntries(EFFECT_TYPES.map((type) => [type.id, type]));

const LEGACY_TYPE_BY_EFFECT = {
  distortion: TYPE_BY_ID.distortion,
  bitcrusher: TYPE_BY_ID.distortion,
  overdrive: TYPE_BY_ID.distortion,
  boost: TYPE_BY_ID.distortion,
  FulltoneOCD: TYPE_BY_ID.distortion,
  BossBD2: TYPE_BY_ID.distortion,
  chorus: TYPE_BY_ID.modulation,
  tremolo: TYPE_BY_ID.modulation,
  TCSubNUp: TYPE_BY_ID.modulation,
  delay: TYPE_BY_ID.time,
  compressor: TYPE_BY_ID.dynamics,
  noisegate: TYPE_BY_ID.dynamics,
  sustain: TYPE_BY_ID.dynamics,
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

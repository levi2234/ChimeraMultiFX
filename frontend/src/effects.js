const EFFECT_COLORS = {
  boost: '#d99b78',
  TubeScreamer: '#6ca889',
  KlonCentaur: '#c7a55b',
  BigMuffPi: '#9a83a2',
  FulltoneOCD: '#d58b6f',
  chorus: '#55ad91',
  boss_ce2w: '#4d9ca0',
  ehx_small_clone: '#8a6eb0',
  mxr_analog_chorus: '#5a92ad',
  tc_scf: '#6b9c82',
  boss_dc2w: '#7776aa',
  mxr_phase45: '#d7af43',
  ehx_small_stone: '#8c72af',
  boss_ph2: '#b46675',
  ehx_electric_mistress: '#6595b7',
  mxr_m117_flanger: '#b18a54',
  boss_vb2w: '#6e83b0',
  boss_tr2: '#5faaa2',
  demeter_tremulator: '#d09958',
  moog_mf102: '#9d71a4',
  strymon_lex: '#5d8d8d',
  tremolo: '#69a8a1',
  mxr_phase90: '#d9b64b',
  univibe: '#b56e88',
  boss_bf2: '#7197ab',
  sub_n_up: '#8ca765',
  whammy: '#8878bd',
  boss_dd3: '#d2c9b7',
  carbon_copy: '#4f8f78',
  tape_stop: '#b57e4d',
  hall_reverb: '#8076b5',
  room_reverb: '#746ca5',
  freeze_bloom: '#786cb5',
  compressor: '#e9857f',
  keeley_compressor_plus: '#b890aa',
  boss_cs3: '#d46f70',
  empress_compressor_mkii: '#d6ae58',
  ehx_hum_debugger: '#7b9c83',
  noisegate: '#72a58a',
  lowpass: '#6ca89e',
  highpass: '#7197ab',
  bandpass: '#6e9fb1',
  notch: '#68a395',
  eq: '#d9b64b',
  autowah: '#c99b67',
  wah_pedal: '#d9a54b',
  boss_bd2: '#5b8fc4',
  proco_rat2: '#c7623b',
  killswitch: '#8f938e',
  ehx_qtron: '#c99b67',
  catalinbread_topanga: '#d08a45',
  ehx_deluxe_memory_man: '#4f8f78',
  tuner: '#3d9b89',
  sola_sound_tone_bender_mk2: '#b27138',
  dallas_arbiter_fuzz_face: '#b94f4a',
  boss_ds1: '#dc4d3c',
  mxr_dyna_comp: '#d96f6f',
  boss_mt2: '#70869a',
  rainger_fx_reverb_x: '#6d83a8',
  ehx_holy_grail_nano: '#7d8fbd',
  boss_rv6: '#c34d50',
  digitech_polara: '#589c9a',
  tc_hall_of_fame_2: '#4a91a4',
  eqd_afterneath: '#9273a8',
  mxr_micro_amp: '#c5a05b',
  xotic_ep_booster: '#6b9b83',
  keeley_katana: '#9b7eb2',
  dallas_rangemaster: '#c27b48',
  tc_spark_booster: '#4d9ca0',
  volume_pedal: '#4f9b95',
};

const EFFECT_GLYPHS = {
  boost: '↑',
  TubeScreamer: '↯',
  KlonCentaur: '♞',
  BigMuffPi: 'π',
  FulltoneOCD: '◇',
  chorus: '≈',
  boss_ce2w: '≋',
  ehx_small_clone: '∿',
  mxr_analog_chorus: '≈',
  tc_scf: '≋',
  boss_dc2w: '◎',
  mxr_phase45: 'Φ',
  ehx_small_stone: '◉',
  boss_ph2: 'Φ',
  ehx_electric_mistress: '∿',
  mxr_m117_flanger: '≋',
  boss_vb2w: '∿',
  boss_tr2: '⌇',
  demeter_tremulator: '∿',
  moog_mf102: '⊗',
  strymon_lex: '◖',
  tremolo: '⌇',
  mxr_phase90: 'Φ',
  univibe: '↝',
  boss_bf2: '⨝',
  sub_n_up: '±',
  whammy: '↕',
  boss_dd3: '↻',
  carbon_copy: '∞',
  tape_stop: '◴',
  hall_reverb: '◌',
  room_reverb: '⌂',
  freeze_bloom: '❋',
  compressor: '↔',
  keeley_compressor_plus: '⇆',
  boss_cs3: '▥',
  empress_compressor_mkii: '≋',
  ehx_hum_debugger: '⌁',
  noisegate: '⊣',
  lowpass: '⌁',
  highpass: '⌁',
  bandpass: '◇',
  notch: '⌄',
  eq: '≡',
  autowah: '◒',
  wah_pedal: '⌁',
  boss_bd2: '↗',
  proco_rat2: '◉',
  killswitch: '×',
  ehx_qtron: '∿',
  catalinbread_topanga: '⌇',
  ehx_deluxe_memory_man: '∞',
  tuner: '♩',
  sola_sound_tone_bender_mk2: 'ϟ',
  dallas_arbiter_fuzz_face: '☻',
  boss_ds1: '⚡',
  mxr_dyna_comp: '↓',
  boss_mt2: '✹',
  rainger_fx_reverb_x: '✧',
  ehx_holy_grail_nano: '✶',
  boss_rv6: '◍',
  digitech_polara: '◌',
  tc_hall_of_fame_2: '▧',
  eqd_afterneath: '∿',
  mxr_micro_amp: '↑',
  xotic_ep_booster: '⌁',
  keeley_katana: 'ϟ',
  dallas_rangemaster: '⇡',
  tc_spark_booster: '✦',
  volume_pedal: '↕',
};

const EFFECT_LABELS = {
  tuner: 'Tuner',
  noisegate: 'Noise Gate',
  keeley_compressor_plus: 'Keeley Compressor Plus',
  boss_cs3: 'BOSS CS-3 Compression Sustainer',
  empress_compressor_mkii: 'Empress Compressor MkII',
  ehx_hum_debugger: 'EHX Hum Debugger',
  boss_ce2w: 'Boss CE-2W Chorus',
  ehx_small_clone: 'Electro-Harmonix Small Clone',
  mxr_analog_chorus: 'MXR Analog Chorus',
  tc_scf: 'TC Electronic SCF',
  boss_dc2w: 'Boss DC-2W Dimension C',
  mxr_phase45: 'MXR Phase 45',
  ehx_small_stone: 'EHX Small Stone',
  boss_ph2: 'Boss PH-2 Super Phaser',
  ehx_electric_mistress: 'EHX Deluxe Electric Mistress',
  mxr_m117_flanger: 'MXR M117 Flanger',
  boss_vb2w: 'Boss VB-2W Vibrato',
  boss_tr2: 'Boss TR-2 Tremolo',
  demeter_tremulator: 'Demeter Tremulator',
  moog_mf102: 'Moog MF-102 Ring Modulator',
  strymon_lex: 'Strymon Lex Rotary',
  boss_bd2: 'Boss BD-2',
  univibe: 'Uni-Vibe',
  killswitch: 'Kill Switch',
  ehx_qtron: 'EHX Q-Tron',
  wah_pedal: 'Wah Pedal',
  proco_rat2: 'ProCo RAT 2',
  catalinbread_topanga: 'Catalinbread Topanga',
  ehx_deluxe_memory_man: 'EHX Deluxe Memory Man',
  compressor: 'COMP',
  eq: 'EQ',
  FulltoneOCD: 'Fulltone OCD',
  sub_n_up: "Sub 'N' Up",
  whammy: 'Whammy Pitch',
  boss_dd3: 'Boss DD-3',
  carbon_copy: 'MXR Carbon Copy',
  tape_stop: 'Tape Stop',
  freeze_bloom: 'Freeze Bloom',
  hall_reverb: 'Hall Reverb',
  room_reverb: 'Room Reverb',
  sola_sound_tone_bender_mk2: 'Sola Sound Tone Bender MkII',
  dallas_arbiter_fuzz_face: 'Dallas-Arbiter Fuzz Face',
  boss_ds1: 'Boss DS-1 Distortion',
  mxr_dyna_comp: 'MXR Dyna Comp',
  boss_mt2: 'Boss MT-2 Metal Zone',
  rainger_fx_reverb_x: 'Rainger FX Reverb-X',
  ehx_holy_grail_nano: 'EHX Holy Grail Nano',
  boss_rv6: 'Boss RV-6',
  digitech_polara: 'DigiTech Polara',
  tc_hall_of_fame_2: 'TC Hall of Fame 2',
  eqd_afterneath: 'EarthQuaker Afterneath',
  mxr_micro_amp: 'MXR Micro Amp',
  xotic_ep_booster: 'Xotic EP Booster',
  keeley_katana: 'Keeley Katana',
  dallas_rangemaster: 'Dallas Rangemaster',
  tc_spark_booster: 'TC Spark Booster',
  volume_pedal: 'Volume Pedal',
};

const EFFECT_IDS_BY_LABEL = {
  ...Object.fromEntries(Object.entries(EFFECT_LABELS).map(([id, label]) => [label, id])),
  BossBD2: 'boss_bd2',
  KillSwitch: 'killswitch',
  QTron: 'ehx_qtron',
};

const EFFECT_TYPES = [
  { id: 'distortion', label: 'Drive', shortLabel: 'DRIVE' },
  { id: 'modulation', label: 'Modulation', shortLabel: 'MOD' },
  { id: 'time', label: 'Time', shortLabel: 'TIME' },
  { id: 'dynamics', label: 'Dynamics', shortLabel: 'DYN' },
  { id: 'utility', label: 'Utility', shortLabel: 'UTIL' },
  { id: 'filter', label: 'Filter', shortLabel: 'FILT' },
];

const TYPE_BY_ID = Object.fromEntries(EFFECT_TYPES.map((type) => [type.id, type]));

const EFFECT_SUBCATEGORIES = {
  distortion: [
    { id: 'boost', label: 'Boost', effects: ['boost', 'mxr_micro_amp', 'xotic_ep_booster', 'keeley_katana', 'dallas_rangemaster', 'tc_spark_booster'] },
    { id: 'overdrive', label: 'Overdrive', effects: ['TubeScreamer', 'KlonCentaur', 'FulltoneOCD', 'boss_bd2'] },
    { id: 'fuzz', label: 'Fuzz', effects: ['BigMuffPi', 'sola_sound_tone_bender_mk2', 'dallas_arbiter_fuzz_face'] },
    { id: 'distortion', label: 'Distortion', effects: ['proco_rat2', 'boss_ds1', 'boss_mt2'] },
  ],
  modulation: [
    { id: 'chorus', label: 'Chorus', effects: ['chorus', 'boss_ce2w', 'ehx_small_clone', 'mxr_analog_chorus', 'tc_scf', 'boss_dc2w'] },
    { id: 'flanger', label: 'Flanger', effects: ['boss_bf2', 'ehx_electric_mistress', 'mxr_m117_flanger'] },
    { id: 'phaser', label: 'Phaser', effects: ['mxr_phase45', 'ehx_small_stone', 'boss_ph2', 'mxr_phase90'] },
    { id: 'vibe', label: 'Vibe', effects: ['univibe'] },
    { id: 'vibrato', label: 'Vibrato', effects: ['boss_vb2w'] },
    { id: 'tremolo', label: 'Tremolo', effects: ['tremolo', 'boss_tr2', 'demeter_tremulator'] },
    { id: 'rotary', label: 'Rotary', effects: ['strymon_lex'] },
    { id: 'ring_mod', label: 'Ring Mod', effects: ['moog_mf102'] },
    { id: 'stutter', label: 'Stutter', effects: ['killswitch'] },
    { id: 'pitch', label: 'Pitch', effects: ['whammy', 'sub_n_up'] },
  ],
  time: [
    { id: 'delay', label: 'Delay', effects: ['tape_stop', 'boss_dd3', 'carbon_copy', 'ehx_deluxe_memory_man'] },
    { id: 'reverb', label: 'Reverb', effects: ['freeze_bloom', 'hall_reverb', 'room_reverb', 'catalinbread_topanga', 'rainger_fx_reverb_x', 'ehx_holy_grail_nano', 'boss_rv6', 'digitech_polara', 'tc_hall_of_fame_2', 'eqd_afterneath'] },
  ],
  dynamics: [
    { id: 'compression', label: 'Compression', effects: ['compressor', 'mxr_dyna_comp', 'keeley_compressor_plus', 'boss_cs3', 'empress_compressor_mkii'] },
  ],
  utility: [
    { id: 'volume_control', label: 'Volume', effects: ['volume_pedal'] },
    { id: 'tuning', label: 'Tuning', effects: ['tuner'] },
    { id: 'noise_control', label: 'Noise Control', effects: ['noisegate'] },
    { id: 'hum_removal', label: 'Hum Removal', effects: ['ehx_hum_debugger'] },
  ],
  filter: [
    { id: 'wah', label: 'Wah', effects: ['wah_pedal', 'autowah', 'ehx_qtron'] },
    { id: 'eq_filter', label: 'EQ & Filters', effects: ['lowpass', 'highpass', 'bandpass', 'notch', 'eq'] },
  ],
};

const SUBCATEGORY_BY_EFFECT = Object.fromEntries(
  Object.values(EFFECT_SUBCATEGORIES).flatMap((subcategories) =>
    subcategories.flatMap((subcategory) => subcategory.effects.map((effect) => [effect, subcategory])),
  ),
);

const LEGACY_TYPE_BY_EFFECT = {
  boost: TYPE_BY_ID.distortion,
  TubeScreamer: TYPE_BY_ID.distortion,
  KlonCentaur: TYPE_BY_ID.distortion,
  BigMuffPi: TYPE_BY_ID.distortion,
  FulltoneOCD: TYPE_BY_ID.distortion,
  chorus: TYPE_BY_ID.modulation,
  boss_ce2w: TYPE_BY_ID.modulation,
  ehx_small_clone: TYPE_BY_ID.modulation,
  mxr_analog_chorus: TYPE_BY_ID.modulation,
  tc_scf: TYPE_BY_ID.modulation,
  boss_dc2w: TYPE_BY_ID.modulation,
  mxr_phase45: TYPE_BY_ID.modulation,
  ehx_small_stone: TYPE_BY_ID.modulation,
  boss_ph2: TYPE_BY_ID.modulation,
  ehx_electric_mistress: TYPE_BY_ID.modulation,
  mxr_m117_flanger: TYPE_BY_ID.modulation,
  boss_vb2w: TYPE_BY_ID.modulation,
  boss_tr2: TYPE_BY_ID.modulation,
  demeter_tremulator: TYPE_BY_ID.modulation,
  moog_mf102: TYPE_BY_ID.modulation,
  strymon_lex: TYPE_BY_ID.modulation,
  tremolo: TYPE_BY_ID.modulation,
  mxr_phase90: TYPE_BY_ID.modulation,
  univibe: TYPE_BY_ID.modulation,
  boss_bf2: TYPE_BY_ID.modulation,
  sub_n_up: TYPE_BY_ID.modulation,
  whammy: TYPE_BY_ID.modulation,
  boss_dd3: TYPE_BY_ID.time,
  carbon_copy: TYPE_BY_ID.time,
  tape_stop: TYPE_BY_ID.time,
  freeze_bloom: TYPE_BY_ID.time,
  hall_reverb: TYPE_BY_ID.time,
  room_reverb: TYPE_BY_ID.time,
  compressor: TYPE_BY_ID.dynamics,
  keeley_compressor_plus: TYPE_BY_ID.dynamics,
  boss_cs3: TYPE_BY_ID.dynamics,
  empress_compressor_mkii: TYPE_BY_ID.dynamics,
  ehx_hum_debugger: TYPE_BY_ID.utility,
  noisegate: TYPE_BY_ID.utility,
  tuner: TYPE_BY_ID.utility,
  lowpass: TYPE_BY_ID.filter,
  highpass: TYPE_BY_ID.filter,
  bandpass: TYPE_BY_ID.filter,
  notch: TYPE_BY_ID.filter,
  eq: TYPE_BY_ID.filter,
  autowah: TYPE_BY_ID.filter,
  wah_pedal: TYPE_BY_ID.filter,
  boss_bd2: TYPE_BY_ID.distortion,
  proco_rat2: TYPE_BY_ID.distortion,
  killswitch: TYPE_BY_ID.modulation,
  ehx_qtron: TYPE_BY_ID.filter,
  catalinbread_topanga: TYPE_BY_ID.time,
  ehx_deluxe_memory_man: TYPE_BY_ID.time,
  rainger_fx_reverb_x: TYPE_BY_ID.time,
  ehx_holy_grail_nano: TYPE_BY_ID.time,
  boss_rv6: TYPE_BY_ID.time,
  digitech_polara: TYPE_BY_ID.time,
  tc_hall_of_fame_2: TYPE_BY_ID.time,
  eqd_afterneath: TYPE_BY_ID.time,
  sola_sound_tone_bender_mk2: TYPE_BY_ID.distortion,
  dallas_arbiter_fuzz_face: TYPE_BY_ID.distortion,
  boss_ds1: TYPE_BY_ID.distortion,
  boss_mt2: TYPE_BY_ID.distortion,
  mxr_dyna_comp: TYPE_BY_ID.dynamics,
  mxr_micro_amp: TYPE_BY_ID.distortion,
  xotic_ep_booster: TYPE_BY_ID.distortion,
  keeley_katana: TYPE_BY_ID.distortion,
  dallas_rangemaster: TYPE_BY_ID.distortion,
  tc_spark_booster: TYPE_BY_ID.distortion,
  volume_pedal: TYPE_BY_ID.utility,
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
  const groups = new Map(EFFECT_TYPES.map((type) => [
    type.id,
    {
      ...type,
      effects: [],
      subgroups: new Map((EFFECT_SUBCATEGORIES[type.id] || []).map((subcategory) => [
        subcategory.id,
        { id: subcategory.id, label: subcategory.label, effects: [] },
      ])),
    },
  ]));
  effects.forEach((effect) => {
    const name = typeof effect === 'string' ? effect : effect.name;
    const category = typeof effect === 'string' ? null : effect.category;
    const type = LEGACY_TYPE_BY_EFFECT[name] || TYPE_BY_ID[category] || effectType(name);
    if (!groups.has(type.id)) {
      groups.set(type.id, { ...type, shortLabel: 'OTHER', effects: [], subgroups: new Map() });
    }
    const group = groups.get(type.id);
    group.effects.push(name);
    const subcategory = SUBCATEGORY_BY_EFFECT[name];
    const subgroupId = subcategory?.id || `${type.id}-other`;
    if (!group.subgroups.has(subgroupId)) {
      group.subgroups.set(subgroupId, { id: subgroupId, label: subcategory?.label || 'Other', effects: [] });
    }
    group.subgroups.get(subgroupId).effects.push(name);
  });
  return [...groups.values()]
    .filter((group) => group.effects.length)
    .map(({ subgroups, ...group }) => ({
      ...group,
      subgroups: [...subgroups.values()].filter((subgroup) => subgroup.effects.length),
    }));
}

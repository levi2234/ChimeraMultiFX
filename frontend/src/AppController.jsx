import { useCallback, useEffect, useMemo, useRef, useState } from 'preact/hooks';
import { GridSystem } from './components/GridSystem.jsx';
import { Header } from './components/Header.jsx';
import { EffectLibrarySheet, InputSheet, LooperSheet, OutputSheet, ParameterSheet, PresetSheet, SettingsSheet, TunerSheet } from './components/Sheets.jsx';
import { useFootswitches } from './hooks/useFootswitches.js';
import { useExpressionAssignments } from './hooks/useExpressionAssignments.js';
import { CommandManager } from './protocol/CommandManager.js';
import {
  deleteExpressionPatch,
  deletePreset,
  getPreset,
  listPresets,
  saveExpressionPatch,
  savePreset,
} from './protocol/SystemApi.js';
import { effectId } from './effects.js';
import { PatchBar } from './components/PatchBar.jsx';
import { TouchKeyboard } from './components/TouchKeyboard.jsx';
import { useConfirmDialog } from './components/ConfirmDialog.jsx';
import {
  effectBoardSignature,
  effectEnabledMask,
  effectPatchKey,
  expressionAssignmentsForBoard,
  isValidExpressionAssignments,
  readEffectPatches,
  writeEffectPatches,
} from './patches.js';
import { inputFeedsEarlierLane } from './routing.js';
import { applyUiPreferences, loadUiPreferences, saveUiPreferences } from './settings.js';
import { tunerKey } from './tuner.js';

const FALLBACK_INFO = {
  sample_rate: null,
  max_lanes: 4,
  effects: [],
  inputs: ['none', 'in1', 'in2', 'mix', 'lane0', 'lane1', 'lane2', 'lane3'],
  outputs: ['out1', 'out2', 'both', 'none'],
  commands: [],
  offline: true,
};

const MAX_FOOTSWITCH_ACTIONS = 48;
const MAX_ACTION_PARAMETER_LENGTH = 23;
const MAX_PRESET_PATCHES = 64;
const EMPTY_LOOPER = {
  max_seconds: 60,
  tracks: Array.from({ length: 3 }, (_, track) => ({
    track, state: 'empty', length_frames: 0, position_frames: 0, length_seconds: 0,
  })),
};

function sameEffect(a, b) {
  return a && b && a.lane === b.lane && a.slot === b.slot;
}

function normalizeEffect(effect) {
  return effect ? { ...effect, name: effectId(effect.name) } : effect;
}

function normalizeLane(lane) {
  return lane ? {
    ...lane,
    input_level: Number.isFinite(lane.input_level) ? lane.input_level : 1,
    effects: lane.effects?.map(normalizeEffect) || [],
  } : lane;
}

function presetIdentity(id) {
  const match = /^(\d{1,2})([A-D])$/.exec(id || '');
  if (!match) return null;
  const bank = Number(match[1]);
  return bank >= 1 && bank <= 99 ? { id: `${bank}${match[2]}`, bank, slot: match[2] } : null;
}

function presetFootswitchActions(preset) {
  if (preset?.schema_version === 2 && Array.isArray(preset.footswitch_actions)) {
    return preset.footswitch_actions;
  }
  return (preset?.footswitch_assignments || []).map((assignment) => ({
    ...assignment,
    type: 'effect_enabled_toggle',
  }));
}

function reconcilePatchFootswitchActions(actions, patches) {
  const patchesByKey = new Map(patches.map((patch) => [effectPatchKey(patch.id).toLowerCase(), patch]));
  return actions.flatMap((action) => {
    if (action.type !== 'patch_select') return [action];
    let patch = patchesByKey.get((action.patchKey || '').toLowerCase());
    if (!patch) {
      const maskMatches = patches.filter((candidate) => candidate.mask.toLowerCase() === (action.mask || '').toLowerCase());
      if (maskMatches.length === 1) [patch] = maskMatches;
    }
    // Patch footswitch actions are only meaningful when the preset also has
    // the patch they recall. Older preset files can contain orphaned actions
    // after a patch was removed; keeping those makes an invisible switch
    // recall an unrelated effect mask.
    return patch ? [{ ...action, patchKey: effectPatchKey(patch.id), mask: patch.mask }] : [];
  });
}

function validatePreset(preset, capabilities) {
  const identity = presetIdentity(preset?.id);
  if (!identity || ![1, 2].includes(preset.schema_version) || typeof preset.name !== 'string' || !preset.name.trim()) {
    throw new Error('Invalid preset metadata');
  }
  if (!Number.isFinite(preset.tempo_bpm) || preset.tempo_bpm < 30 || preset.tempo_bpm > 300) {
    throw new Error('Invalid preset tempo');
  }
  if (!Array.isArray(preset.lanes) || preset.lanes.length !== capabilities.max_lanes) {
    throw new Error('Preset lane count does not match this device');
  }
  const effectNames = new Set((capabilities.effects || [])
    .map((effect) => (typeof effect === 'string' ? effect : effect?.name))
    .filter(Boolean));
  const inputs = new Set(capabilities.inputs || []);
  const outputs = new Set(capabilities.outputs || []);
  preset.lanes.forEach((lane, laneIndex) => {
    const splitSlot = lane?.split_slot ?? -1;
    if (lane?.lane !== laneIndex || !inputs.has(lane.input) || !outputs.has(lane.output)
      || !inputFeedsEarlierLane(lane.input, laneIndex)
      || !Number.isFinite(lane.level) || lane.level < 0 || lane.level > 2
      || (lane.input_level !== undefined
        && (!Number.isFinite(lane.input_level) || lane.input_level < 0 || lane.input_level > 2))
      || !Array.isArray(lane.effects) || lane.effects.length > capabilities.max_slots
      || !Number.isInteger(splitSlot) || splitSlot < -1 || splitSlot > lane.effects.length
      || (laneIndex % 2 !== 0 && splitSlot >= 0)) {
      throw new Error(`Invalid lane ${laneIndex + 1} in preset`);
    }
    lane.effects.forEach((effect) => {
      if (!effectNames.has(effectId(effect?.name)) || typeof effect.enabled !== 'boolean'
        || !effect.params || typeof effect.params !== 'object' || Array.isArray(effect.params)) {
        throw new Error(`Invalid effect in lane ${laneIndex + 1}`);
      }
      Object.entries(effect.params).forEach(([parameter, value]) => {
        if (!/^[A-Za-z0-9_]+$/.test(parameter) || !Number.isFinite(value)) {
          throw new Error(`Invalid effect parameter in lane ${laneIndex + 1}`);
        }
      });
    });
  });
  preset.lanes.forEach((lane, targetLane) => lane.effects.forEach((effect, targetSlot) => {
    if (!effect.input_from) return;
    const { lane: sourceLane, slot: sourceSlot } = effect.input_from;
    const source = preset.lanes[sourceLane]?.effects?.[sourceSlot];
    if (!Number.isInteger(sourceLane) || !Number.isInteger(sourceSlot) || !source
      || sourceLane > targetLane || (sourceLane === targetLane && sourceSlot >= targetSlot)) {
      throw new Error(`Invalid effect connection into FX ${targetLane + 1}, effect ${targetSlot + 1}`);
    }
  }));
  if (preset.schema_version === 1 && !Array.isArray(preset.footswitch_assignments)) {
    throw new Error('Invalid footswitch assignments');
  }
  if (preset.schema_version === 2 && !Array.isArray(preset.footswitch_actions)) {
    throw new Error('Invalid footswitch actions');
  }
  if (preset.effect_patches !== undefined) {
    if (!Array.isArray(preset.effect_patches) || preset.effect_patches.length > MAX_PRESET_PATCHES) {
      throw new Error('Invalid saved patches');
    }
    const patchIds = new Set();
    preset.effect_patches.forEach((patch) => {
      if (!patch || typeof patch.id !== 'string' || !/^[A-Za-z0-9_-]{1,40}$/.test(patch.id)
        || patchIds.has(patch.id) || typeof patch.name !== 'string' || !patch.name.trim()
        || patch.name.length > 28 || !/^[0-9a-f]{8}$/i.test(patch.mask || '')
        || (patch.expression_assignments !== undefined
          && !isValidExpressionAssignments(patch.expression_assignments))) {
        throw new Error('Invalid saved patch');
      }
      if (Array.isArray(patch.expression_assignments)) {
        patch.expression_assignments.forEach(({ lane, slot, parameter }) => {
          const target = preset.lanes[lane]?.effects?.[slot];
          if (!target || !Object.hasOwn(target.params || {}, parameter)) {
            throw new Error('Invalid patch expression assignment');
          }
        });
      }
      patchIds.add(patch.id);
    });
  }
  if (preset.expression_assignments !== undefined) {
    if (!isValidExpressionAssignments(preset.expression_assignments)) {
      throw new Error('Invalid preset expression assignments');
    }
    preset.expression_assignments.forEach(({ lane, slot, parameter }) => {
      const target = preset.lanes[lane]?.effects?.[slot];
      if (!target || !Object.hasOwn(target.params || {}, parameter)) {
        throw new Error('Invalid preset expression assignment');
      }
    });
  }
  const footswitchActions = presetFootswitchActions(preset);
  if (footswitchActions.length > MAX_FOOTSWITCH_ACTIONS) {
    throw new Error('Preset has too many footswitch actions');
  }
  footswitchActions.forEach(({ button, type, lane, slot, track, parameter, patchKey, mask }) => {
    if (type === 'looper_command') {
      if (!Number.isInteger(button) || button < 0 || button > 3
        || !Number.isInteger(track) || track < 0 || track > 2) {
        throw new Error('Invalid looper footswitch assignment');
      }
      return;
    }
    if (type === 'patch_select') {
      if (!Number.isInteger(button) || button < 0 || button > 3
        || !/^[0-9a-f]{8}$/i.test(patchKey || '') || !/^[0-9a-f]{8}$/i.test(mask || '')) {
        throw new Error('Invalid patch footswitch assignment');
      }
      return;
    }
    const targetEffect = preset.lanes[lane]?.effects?.[slot];
    if (!Number.isInteger(button) || button < 0 || button > 3 || !Number.isInteger(lane)
      || lane < 0 || lane >= capabilities.max_lanes || !Number.isInteger(slot)
      || slot < 0 || slot >= capabilities.max_slots || !targetEffect
      || !['effect_enabled_toggle', 'effect_parameter_toggle'].includes(type)
      || (type === 'effect_parameter_toggle'
        && (!/^[A-Za-z0-9_]+$/.test(parameter || '')
          || parameter.length > MAX_ACTION_PARAMETER_LENGTH
          || !Object.hasOwn(targetEffect.params, parameter)))) {
      throw new Error('Invalid footswitch assignment');
    }
  });
  return identity;
}

const FALLBACK_LANES = Array.from({ length: FALLBACK_INFO.max_lanes }, (_, lane) => ({
  lane,
  active: false,
  input: lane === 0 ? 'in1' : lane === 1 ? 'in2' : 'none',
  output: lane === 0 ? 'out1' : lane === 1 ? 'out2' : 'none',
  split_slot: -1,
  input_level: 1,
  level: 1,
  effects: [],
}));

export function AppController() {
  const requestConfirm = useConfirmDialog();
  const [info, setInfo] = useState(FALLBACK_INFO);
  const [lanes, setLanes] = useState(FALLBACK_LANES);
  const [cpuUsage, setCpuUsage] = useState(null);
  const [tempo, setTempo] = useState({ bpm: 120, ms_per_beat: 500, tap_count: 0 });
  const [looper, setLooper] = useState(EMPTY_LOOPER);
  const [metadata, setMetadata] = useState({});
  const [telemetry, setTelemetry] = useState({});
  const [connection, setConnection] = useState('offline');
  const [daisyOnline, setDaisyOnline] = useState(false);
  const [sheet, setSheet] = useState(null);
  const [quickEdit, setQuickEdit] = useState(null);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');
  const [uiPreferences, setUiPreferences] = useState(loadUiPreferences);
  const [activePreset, setActivePreset] = useState(null);
  const [presetCatalog, setPresetCatalog] = useState([]);
  const [presetStorage, setPresetStorage] = useState({ available: false, writable: false, error: '' });
  const [effectPatches, setEffectPatches] = useState(readEffectPatches);
  const patchBoard = useMemo(() => effectBoardSignature(lanes), [lanes]);
  const patchMask = useMemo(() => effectEnabledMask(lanes), [lanes]);
  const lanesRef = useRef(lanes);
  const previousConnection = useRef(connection);
  const commandRef = useRef(null);
  if (!commandRef.current) commandRef.current = new CommandManager(setConnection);
  const commands = commandRef.current;
  const readExpression = useCallback(() => commandRef.current.expression(), []);
  const tunerTargets = useMemo(() => lanes.flatMap((lane) => lane.effects
    .filter((effect) => effect.name === 'tuner' && effect.enabled)
    .map((effect) => ({ lane: lane.lane, slot: effect.slot, key: tunerKey(lane.lane, effect.slot) }))), [lanes]);

  const showError = useCallback((problem) => {
    setError(problem?.message || String(problem));
    window.setTimeout(() => setError(''), 3500);
  }, []);
  const {
    footswitches,
    cancelLearning: cancelLearn,
    startOrCancelLearning: learnFootswitch,
    unassign: removeFootswitchAssignment,
    replaceAssignments,
  } = useFootswitches(commands, showError);
  const {
    expressions,
    assign: assignExpressionParameter,
    unassign: unassignExpressionParameter,
    replaceAssignments: replaceExpressionAssignments,
    setCalibration: setExpressionCalibration,
    resetCalibration: resetExpressionCalibration,
    sync: syncExpressionAssignments,
  } = useExpressionAssignments(daisyOnline, showError);

  const refreshCpuUsage = useCallback(async () => {
    if (!info?.commands?.includes('cpu_usage')) return;
    try {
      setCpuUsage(await commands.cpuUsage({ dropIfBusy: true }));
      setDaisyOnline(true);
    } catch (problem) {
      if (problem?.message !== 'Bridge busy') {
        if (/timeout|unavailable|failed to fetch|network/i.test(problem?.message || '')) setDaisyOnline(false);
        else showError(problem);
      }
    }
  }, [commands, info, showError]);

  const refreshLooper = useCallback(async ({ quiet = false, dropIfBusy = false } = {}) => {
    if (!info?.commands?.includes('looper status')) return;
    try {
      setLooper(await commands.looperStatus({ dropIfBusy }));
      setDaisyOnline(true);
    } catch (problem) {
      if (problem?.message !== 'Bridge busy' && !quiet) showError(problem);
    }
  }, [commands, info, showError]);

  const mergeLane = useCallback((lane) => {
    const normalizedLane = normalizeLane(lane);
    setLanes((current) => {
      const next = [...current];
      next[normalizedLane.lane] = normalizedLane;
      return next;
    });
  }, []);

  const mergeSlot = useCallback((slot) => {
    const normalizedSlot = normalizeEffect(slot);
    setLanes((current) => current.map((lane, laneIndex) => {
      if (laneIndex !== normalizedSlot.lane) return lane;
      return {
        ...lane,
        effects: lane.effects.map((effect) => effect.slot === normalizedSlot.slot ? normalizedSlot : effect),
      };
    }));
  }, []);

  const refreshLanes = useCallback(async (laneIndexes = null) => {
    let indexes = laneIndexes;
    if (!indexes) {
      const overview = await commands.status();
      indexes = Array.from({ length: overview.lane_count }, (_, lane) => lane);
    }
    for (const laneIndex of [...new Set(indexes)]) {
      mergeLane(await commands.statusLane(laneIndex));
    }
  }, [commands, mergeLane]);

  const refresh = useCallback(async () => {
    setBusy(true);
    try {
      await refreshLanes();
      let capabilities = info;
      if (info?.offline) {
        capabilities = await commands.info();
        setInfo(capabilities);
      }
      if (capabilities?.commands?.includes('tempo')) setTempo(await commands.tempo());
      if (capabilities?.commands?.includes('looper status')) setLooper(await commands.looperStatus());
      setDaisyOnline(true);
    } catch (problem) {
      setDaisyOnline(false);
      showError(problem);
    }
    finally { setBusy(false); }
  }, [commands, info, refreshLanes, showError]);

  const mutate = useCallback(async (operation, { laneIndexes, slot, closeSheet = false } = {}) => {
    setBusy(true);
    try {
      await operation();
      if (closeSheet) setSheet(null);
      if (slot) mergeSlot(await commands.statusSlot(slot.lane, slot.slot));
      else await refreshLanes(laneIndexes);
    } catch (problem) {
      showError(problem);
      await refresh();
    } finally { setBusy(false); }
  }, [commands, mergeSlot, refresh, refreshLanes, showError]);

  const toggleQuickEdit = useCallback((lane, slot) => {
    setQuickEdit((current) => sameEffect(current, { lane, slot }) ? null : { lane, slot });
  }, []);

  useEffect(() => {
    if (!quickEdit) return;
    const dismissQuickEdit = (event) => {
      if (event.target.closest('.effect-node-wrap')) return;
      setQuickEdit(null);
      cancelLearn();
    };
    document.addEventListener('pointerdown', dismissQuickEdit, true);
    return () => document.removeEventListener('pointerdown', dismissQuickEdit, true);
  }, [cancelLearn, quickEdit]);

  const bypassEffect = useCallback((lane, slot) => {
    if (info?.offline) return;
    const effect = lanes[lane]?.effects.find((candidate) => candidate.slot === slot);
    if (!effect) return;
    setQuickEdit(null);
    if (footswitches?.learning?.lane === lane && footswitches?.learning?.slot === slot) cancelLearn();
    mutate(() => commands.bypass(lane, slot, !effect.enabled), { laneIndexes: [lane] });
  }, [cancelLearn, commands, footswitches, info, lanes, mutate]);

  const removeEffect = useCallback((lane, slot) => {
    if (info?.offline) return;
    setQuickEdit(null);
    if (footswitches?.learning?.lane === lane && footswitches?.learning?.slot === slot) cancelLearn();
    mutate(async () => {
      await commands.remove(lane, slot);
      const actions = (footswitches?.actions || [])
        .filter((action) => action.lane !== lane || action.slot !== slot)
        .map((action) => action.lane === lane && action.slot > slot
          ? { ...action, slot: action.slot - 1 }
          : action);
      await replaceAssignments(actions);
      const expressionTargets = (expressions.assignments || [])
        .filter((assignment) => assignment.lane !== lane || assignment.slot !== slot)
        .map((assignment) => assignment.lane === lane && assignment.slot > slot
          ? { ...assignment, slot: assignment.slot - 1 }
          : assignment);
      await replaceExpressionAssignments(expressionTargets);
    }, { laneIndexes: [lane], closeSheet: true });
  }, [cancelLearn, commands, expressions.assignments, footswitches, info, mutate, replaceAssignments, replaceExpressionAssignments]);

  const initialize = useCallback(async ({ background = false } = {}) => {
    commands.openEventSocket().catch(() => setConnection('http'));
    if (!background) setBusy(true);
    let lastError;
    try {
      const capabilities = await commands.info();
      setInfo(capabilities);
      await refreshLanes();
      if (capabilities.commands?.includes('cpu_usage')) {
        try { setCpuUsage(await commands.cpuUsage({ dropIfBusy: true })); }
        catch { setCpuUsage(null); }
      } else {
        setCpuUsage(null);
      }
      if (capabilities.commands?.includes('tempo')) setTempo(await commands.tempo());
      if (capabilities.commands?.includes('looper status')) setLooper(await commands.looperStatus());
      setDaisyOnline(true);
      if (!background) setBusy(false);
      return;
    } catch (problem) {
      setDaisyOnline(false);
      lastError = problem;
    }
    if (!background) showError(lastError);
    if (!background) setBusy(false);
    else setConnection('http');
  }, [commands, refreshLanes, showError]);

  useEffect(() => {
    applyUiPreferences(uiPreferences);
  }, []);

  useEffect(() => {
    writeEffectPatches(effectPatches);
  }, [effectPatches]);

  useEffect(() => {
    lanesRef.current = lanes;
  }, [lanes]);

  useEffect(() => {
    const timer = window.setTimeout(() => initialize({ background: true }), 750);
    return () => window.clearTimeout(timer);
  }, [initialize]);

  useEffect(() => {
    const timer = window.setInterval(refreshCpuUsage, 2000);
    return () => window.clearInterval(timer);
  }, [refreshCpuUsage]);

  useEffect(() => {
    const reconnected = previousConnection.current === 'http' && connection === 'websocket';
    previousConnection.current = connection;
    if (reconnected) refreshLanes().catch(() => {});
  }, [connection, refreshLanes]);

  useEffect(() => {
    if (sheet?.type !== 'looper' || !info?.commands?.includes('looper status')) return undefined;
    refreshLooper({ quiet: true, dropIfBusy: true });
    const timer = window.setInterval(() => refreshLooper({ quiet: true, dropIfBusy: true }), 160);
    return () => window.clearInterval(timer);
  }, [info, refreshLooper, sheet?.type]);

  useEffect(() => {
    if (!info?.commands?.includes('telemetry') || tunerTargets.length === 0) {
      setTelemetry({});
      return undefined;
    }
    let cancelled = false;
    const targetKeys = new Set(tunerTargets.map((target) => target.key));
    setTelemetry((current) => Object.fromEntries(
      Object.entries(current).filter(([key]) => targetKeys.has(key)),
    ));
    const poll = async () => {
      for (const target of tunerTargets) {
        try {
          const snapshot = await commands.telemetry(target.lane, target.slot, { dropIfBusy: true });
          if (!cancelled) setTelemetry((current) => ({ ...current, [target.key]: snapshot }));
        } catch (problem) {
          if (problem?.message !== 'Bridge busy' && !/invalid slot|telemetry unavailable/i.test(problem?.message || '')) {
            if (!cancelled) setDaisyOnline(false);
          }
        }
      }
    };
    poll();
    const timer = window.setInterval(poll, sheet?.type === 'tuner' ? 80 : 250);
    return () => {
      cancelled = true;
      window.clearInterval(timer);
    };
  }, [commands, info, sheet?.type, tunerTargets]);

  useEffect(() => {
    if (!daisyOnline || expressions.assignments.length === 0) return undefined;
    let active = true;
    let timer;
    const pollExpressionValues = async () => {
      try {
        const snapshot = await commands.expressionValues({ dropIfBusy: true });
        if (active && Array.isArray(snapshot.values) && snapshot.values.length > 0) {
          const values = new Map(snapshot.values.map((item) => (
            [`${item.lane}:${item.slot}:${item.parameter}`, Number(item.value)]
          )));
          setLanes((current) => current.map((lane) => ({
            ...lane,
            effects: lane.effects.map((effect) => {
              const params = { ...effect.params };
              let changed = false;
              values.forEach((value, key) => {
                if (!Number.isFinite(value) || key.slice(0, key.indexOf(':')) !== String(lane.lane)) return;
                const [, targetSlot, parameter] = key.split(':');
                if (Number(targetSlot) !== effect.slot || !Object.hasOwn(params, parameter)
                  || Math.abs(Number(params[parameter]) - value) < 0.0001) return;
                params[parameter] = value;
                changed = true;
              });
              return changed ? { ...effect, params } : effect;
            }),
          })));
        }
      } catch (problem) {
        if (problem?.message === 'Bridge busy') return scheduleNext();
        if (/timeout|unavailable|failed to fetch|network/i.test(problem?.message || '')) setDaisyOnline(false);
      }
      scheduleNext();
    };
    const scheduleNext = () => {
      if (active) timer = window.setTimeout(pollExpressionValues, 200);
    };
    pollExpressionValues();
    return () => {
      active = false;
      window.clearTimeout(timer);
    };
  }, [commands, daisyOnline, expressions.assignments.length]);

  useEffect(() => commands.subscribe((bridgeEvent) => {
    if (bridgeEvent.type === 'slot_changed') {
      const effect = lanesRef.current[bridgeEvent.lane]?.effects
        .find((candidate) => candidate.slot === bridgeEvent.slot);
      setLanes((current) => current.map((lane, laneIndex) => {
        if (laneIndex !== bridgeEvent.lane) return lane;
        return {
          ...lane,
          effects: lane.effects.map((effect) => effect.slot === bridgeEvent.slot
            ? { ...effect, enabled: bridgeEvent.enabled }
            : effect),
        };
      }));
      if (bridgeEvent.enabled && effect?.name === 'tuner') {
        setQuickEdit(null);
        setSheet({
          type: 'tuner',
          lane: bridgeEvent.lane,
          slot: bridgeEvent.slot,
          effect: { ...effect, enabled: true },
        });
      } else if (!bridgeEvent.enabled && effect?.name === 'tuner') {
        setSheet((current) => current?.type === 'tuner' && sameEffect(current, bridgeEvent)
          ? null
          : current);
      }
      setDaisyOnline(true);
      return;
    }
    if (bridgeEvent.type === 'effect_param_changed') {
      setLanes((current) => current.map((lane, laneIndex) => {
        if (laneIndex !== bridgeEvent.lane) return lane;
        return {
          ...lane,
          effects: lane.effects.map((effect) => effect.slot === bridgeEvent.slot
            ? { ...effect, params: { ...effect.params, [bridgeEvent.parameter]: bridgeEvent.value } }
            : effect),
        };
      }));
      setDaisyOnline(true);
      return;
    }
    if (bridgeEvent.type === 'patch_selected') {
      const enabledMask = Number.parseInt(bridgeEvent.mask, 16) >>> 0;
      setLanes((current) => current.map((lane) => ({
        ...lane,
        effects: lane.effects.map((effect) => ({
          ...effect,
          enabled: ((enabledMask >>> (lane.lane * 8 + effect.slot)) & 1) === 1,
        })),
      })));
      const selectedPatch = effectPatches.find((patch) => (
        effectPatchKey(patch.id).toLowerCase() === String(bridgeEvent.patchKey || '').toLowerCase()
      ));
      if (selectedPatch?.board === patchBoard) {
        const assignments = Array.isArray(selectedPatch.expression_assignments)
          ? selectedPatch.expression_assignments
          : expressionAssignmentsForBoard(expressions.assignments, lanesRef.current);
        if (!Array.isArray(selectedPatch.expression_assignments)) {
          setEffectPatches((current) => current.map((patch) => patch.id === selectedPatch.id
            ? { ...patch, expression_assignments: assignments }
            : patch));
        }
        saveExpressionPatch(effectPatchKey(selectedPatch.id), assignments).catch(showError);
        replaceExpressionAssignments(assignments).catch(showError);
      }
      setDaisyOnline(true);
    }
  }), [commands, effectPatches, expressions.assignments, patchBoard, replaceExpressionAssignments, saveExpressionPatch, showError]);

  const openEffect = useCallback(async (lane, slot) => {
    if (info?.offline) return;
    const effect = lanes[lane]?.effects.find((candidate) => candidate.slot === slot);
    if (!effect) return;
    setQuickEdit(null);
    const type = effect.name === 'tuner' ? 'tuner' : 'parameter';
    setSheet({ type, lane, slot, effect });
    try {
      const slotStatus = normalizeEffect(await commands.statusSlot(lane, slot));
      setSheet((current) => sameEffect(current, { lane, slot })
        ? { ...current, effect: slotStatus }
        : current);
      mergeSlot(slotStatus);
      setMetadata((current) => ({
        ...current,
        [slotStatus.name]: {
          ...current[slotStatus.name],
          params: slotStatus.param_info,
        },
      }));
    } catch (problem) { showError(problem); }
  }, [commands, info, lanes, mergeSlot, showError]);

  const moveEffect = useCallback((fromLane, fromSlot, toLane, toSlot) => {
    if (info?.offline) {
      showError('Daisy unavailable; retry refresh');
      return;
    }

    setQuickEdit(null);
    setSheet(null);
    setLanes((current) => {
      const next = current.map((lane) => ({ ...lane, effects: [...lane.effects] }));
      const source = next[fromLane];
      const target = next[toLane];
      const sourceIndex = source?.effects.findIndex((effect) => effect.slot === fromSlot) ?? -1;
      if (!source || !target || sourceIndex < 0) return current;

      const [moved] = source.effects.splice(sourceIndex, 1);
      const insertIndex = Math.max(0, Math.min(toSlot, target.effects.length));
      target.effects.splice(insertIndex, 0, moved);
      [...new Set([fromLane, toLane])].forEach((laneIndex) => {
        next[laneIndex].effects = next[laneIndex].effects.map((effect, slot) => ({ ...effect, lane: laneIndex, slot }));
      });
      return next;
    });

    return mutate(async () => {
      await commands.move(fromLane, fromSlot, toLane, toSlot);
      const actions = (footswitches?.actions || []).map((action) => {
        if (action.type === 'looper_command') return action;
        if (action.lane === fromLane && action.slot === fromSlot) {
          return { ...action, lane: toLane, slot: toSlot };
        }
        let lane = action.lane;
        let slot = action.slot;
        if (lane === fromLane && slot > fromSlot) slot -= 1;
        if (lane === toLane && slot >= toSlot) slot += 1;
        return { ...action, lane, slot };
      });
      await replaceAssignments(actions);
      const expressionTargets = (expressions.assignments || []).map((assignment) => {
        if (assignment.lane === fromLane && assignment.slot === fromSlot) {
          return { ...assignment, lane: toLane, slot: toSlot };
        }
        let lane = assignment.lane;
        let slot = assignment.slot;
        if (lane === fromLane && slot > fromSlot) slot -= 1;
        if (lane === toLane && slot >= toSlot) slot += 1;
        return { ...assignment, lane, slot };
      });
      await replaceExpressionAssignments(expressionTargets);
    }, {
      laneIndexes: [fromLane, toLane],
      closeSheet: true,
    });
  }, [commands, expressions.assignments, footswitches, info, mutate, replaceAssignments, replaceExpressionAssignments, showError]);

  const connectEffects = useCallback(async (sourceLane, sourceSlot, targetLane, targetSlot) => {
    if (info?.offline) {
      showError('Daisy unavailable; retry refresh');
      return;
    }
    if (sourceLane > targetLane || (sourceLane === targetLane && sourceSlot >= targetSlot)) {
      showError('Connections must flow forward through the effects');
      return;
    }
    await mutate(() => commands.connectEffects(sourceLane, sourceSlot, targetLane, targetSlot), {
      laneIndexes: [sourceLane, targetLane],
    });
  }, [commands, info, mutate, showError]);

  const disconnectEffect = useCallback(async (targetLane, targetSlot) => {
    if (info?.offline) {
      showError('Daisy unavailable; retry refresh');
      return;
    }
    await mutate(() => commands.disconnect(targetLane, targetSlot), { laneIndexes: [targetLane] });
  }, [commands, info, mutate, showError]);

  const tapTempo = useCallback(async () => {
    if (!daisyOnline || !info?.commands?.includes('tempo tap')) return;
    setBusy(true);
    try {
      setTempo(await commands.tapTempo());
    } catch (problem) {
      showError(problem);
    } finally {
      setBusy(false);
    }
  }, [commands, daisyOnline, info, showError]);

  const changeTempo = useCallback(async (bpm) => {
    if (!daisyOnline || !info?.commands?.includes('tempo set')) return;
    setBusy(true);
    try {
      setTempo(await commands.setTempo(bpm));
    } catch (problem) {
      showError(problem);
    } finally {
      setBusy(false);
    }
  }, [commands, daisyOnline, info, showError]);

  const refreshPresetCatalog = useCallback(async () => {
    try {
      const response = await listPresets();
      setPresetCatalog(response.presets || []);
      setPresetStorage({ available: response.available === true, writable: response.writable === true, error: '' });
    } catch (problem) {
      setPresetCatalog([]);
      setPresetStorage({ available: false, writable: false, error: problem?.message || 'Preset storage unavailable' });
    }
  }, []);

  const capturePreset = useCallback(async (id, name) => {
    const overview = await commands.status();
    const capturedLanes = [];
    for (let laneIndex = 0; laneIndex < overview.lane_count; laneIndex += 1) {
      const lane = await commands.statusLane(laneIndex);
      const effects = [];
      for (const summary of lane.effects) {
        const effect = await commands.statusSlot(laneIndex, summary.slot);
        effects.push({
          name: effectId(effect.name),
          enabled: effect.enabled,
          params: effect.params,
          ...(Number.isInteger(summary.input_from_lane) && summary.input_from_lane >= 0
            ? { input_from: { lane: summary.input_from_lane, slot: summary.input_from_slot } }
            : {}),
        });
      }
      capturedLanes.push({
        lane: laneIndex,
        input: lane.input,
        output: lane.output,
        split_slot: lane.split_slot ?? -1,
        input_level: lane.input_level ?? 1,
        level: lane.level,
        effects,
      });
    }
    const currentTempo = await commands.tempo();
    const savedPatches = effectPatches
      .filter((patch) => patch.board === patchBoard)
      .map((patch) => ({
        id: patch.id,
        name: patch.name,
        mask: patch.mask,
        expression_assignments: expressionAssignmentsForBoard(
          patch.expression_assignments ?? expressions.assignments,
          capturedLanes,
        ),
      }));
    const savedFootswitchActions = reconcilePatchFootswitchActions(
      footswitches?.actions || [], savedPatches,
    );
    return {
      schema_version: 2,
      id,
      name,
      updated_at: new Date().toISOString(),
      tempo_bpm: currentTempo.bpm,
      lanes: capturedLanes,
      footswitch_actions: savedFootswitchActions.map(({
        button, type, lane, slot, track, parameter, patchKey, mask,
      }) => (type === 'looper_command'
        ? { button, type, track }
        : type === 'patch_select'
          ? { button, type, patchKey, mask }
          : { button, type, lane, slot, ...(parameter ? { parameter } : {}) })),
      effect_patches: savedPatches,
      expression_assignments: expressionAssignmentsForBoard(expressions.assignments, capturedLanes),
      footswitch_assignments: (footswitches?.assignments || [])
        .map(({ button, lane, slot }) => ({ button, lane, slot })),
    };
  }, [commands, effectPatches, expressions.assignments, footswitches, patchBoard]);

  const applyPresetDsp = useCallback(async (preset) => {
    for (let laneIndex = 0; laneIndex < info.max_lanes; laneIndex += 1) await commands.clear(laneIndex);
    for (const lane of preset.lanes) {
      await commands.route(lane.lane, lane.input, lane.output);
      await commands.inputLevel(lane.lane, lane.input_level ?? 1);
      await commands.level(lane.lane, lane.level);
      for (let slot = 0; slot < lane.effects.length; slot += 1) {
        const effect = lane.effects[slot];
        await commands.add(lane.lane, effectId(effect.name));
        for (const [parameter, value] of Object.entries(effect.params)) {
          await commands.set(lane.lane, slot, parameter, Number(value).toPrecision(7));
        }
        if (!effect.enabled) await commands.bypass(lane.lane, slot, false);
      }
    }
    for (const lane of preset.lanes) {
      for (let targetSlot = 0; targetSlot < lane.effects.length; targetSlot += 1) {
        const source = lane.effects[targetSlot].input_from;
        if (source) await commands.connectEffects(source.lane, source.slot, lane.lane, targetSlot);
      }
    }
    for (const lane of preset.lanes) {
      if (lane.lane % 2 === 0 && (lane.split_slot ?? -1) >= 0) {
        await commands.split(lane.lane, lane.split_slot);
      }
    }
    await commands.setTempo(preset.tempo_bpm);
  }, [commands, info.max_lanes]);

  const loadPreset = useCallback(async (id) => {
    if (!daisyOnline) {
      showError('Daisy unavailable; cannot load preset');
      return;
    }
    setBusy(true);
    let recovery;
    try {
      const preset = await getPreset(id);
      const identity = validatePreset(preset, info);
      const loadedBoard = effectBoardSignature(preset.lanes.map((lane) => ({
        ...lane,
        effects: lane.effects.map((effect, slot) => ({
          ...effect,
          name: effectId(effect.name),
          slot,
        })),
      })));
      const loadedPatches = (Array.isArray(preset.effect_patches)
        ? preset.effect_patches
        : effectPatches.filter((patch) => patch.board === loadedBoard))
        .map((patch) => ({ ...patch, board: loadedBoard }));
      const loadedFootswitchActions = reconcilePatchFootswitchActions(
        presetFootswitchActions(preset), loadedPatches,
      );
      recovery = await capturePreset('1A', 'Recovery');
      for (const action of loadedFootswitchActions) {
        if (action.type !== 'patch_select') continue;
        const patch = loadedPatches.find((candidate) => (
          effectPatchKey(candidate.id).toLowerCase() === String(action.patchKey || '').toLowerCase()
        ));
        if (Array.isArray(patch?.expression_assignments)) {
          await saveExpressionPatch(effectPatchKey(patch.id), patch.expression_assignments);
        }
      }
      await applyPresetDsp(preset);
      await replaceAssignments(loadedFootswitchActions);
      const loadedMask = effectEnabledMask(preset.lanes.map((lane, laneIndex) => ({
        ...lane,
        lane: laneIndex,
        effects: lane.effects.map((effect, slot) => ({ ...effect, slot })),
      })));
      const activePatch = loadedPatches.find((patch) => patch.mask.toLowerCase() === loadedMask.toLowerCase());
      const presetExpressionAssignments = Array.isArray(preset.expression_assignments)
        ? preset.expression_assignments
        : activePatch?.expression_assignments;
      if (Array.isArray(presetExpressionAssignments)) {
        await replaceExpressionAssignments(presetExpressionAssignments);
      }
      await syncExpressionAssignments();
      await refreshLanes();
      setTempo(await commands.tempo());
      setEffectPatches(loadedPatches);
      setActivePreset({ ...identity, name: preset.name });
      setSheet(null);
    } catch (problem) {
      if (recovery) {
        try {
          for (const action of presetFootswitchActions(recovery)) {
            if (action.type !== 'patch_select') continue;
            const patch = (recovery.effect_patches || []).find((candidate) => (
              effectPatchKey(candidate.id).toLowerCase() === String(action.patchKey || '').toLowerCase()
            ));
            if (Array.isArray(patch?.expression_assignments)) {
              await saveExpressionPatch(effectPatchKey(patch.id), patch.expression_assignments);
            }
          }
          await applyPresetDsp(recovery);
          await replaceAssignments(presetFootswitchActions(recovery));
          if (Array.isArray(recovery.expression_assignments)) {
            await replaceExpressionAssignments(recovery.expression_assignments);
          }
          await syncExpressionAssignments();
          await refreshLanes();
          setTempo(await commands.tempo());
        } catch { /* Preserve the original load error. */ }
      }
      showError(problem);
    } finally {
      setBusy(false);
    }
  }, [applyPresetDsp, capturePreset, commands, daisyOnline, effectPatches, info, refreshLanes, replaceAssignments, replaceExpressionAssignments, saveExpressionPatch, showError, syncExpressionAssignments]);

  const storePreset = useCallback(async (id, name) => {
    if (!daisyOnline) {
      showError('Daisy unavailable; cannot save preset');
      return;
    }
    setBusy(true);
    try {
      const identity = presetIdentity(id);
      if (!identity) throw new Error('Invalid preset slot');
      const preset = await capturePreset(id, name);
      validatePreset(preset, info);
      await savePreset(id, preset);
      setActivePreset({ ...identity, name });
      await refreshPresetCatalog();
    } catch (problem) {
      showError(problem);
    } finally {
      setBusy(false);
    }
  }, [capturePreset, daisyOnline, info, refreshPresetCatalog, showError]);

  const renamePreset = useCallback(async (id, name) => {
    setBusy(true);
    try {
      const preset = await getPreset(id);
      const renamed = { ...preset, name, updated_at: new Date().toISOString() };
      if (renamed.schema_version === 2) {
        renamed.footswitch_actions = reconcilePatchFootswitchActions(
          presetFootswitchActions(preset), preset.effect_patches || [],
        );
      }
      validatePreset(renamed, info);
      await savePreset(id, renamed);
      if (activePreset?.id === id) setActivePreset((current) => ({ ...current, name }));
      await refreshPresetCatalog();
    } catch (problem) {
      showError(problem);
    } finally {
      setBusy(false);
    }
  }, [activePreset?.id, info, refreshPresetCatalog, showError]);

  const removePreset = useCallback(async (id) => {
    setBusy(true);
    try {
      await deletePreset(id);
      if (activePreset?.id === id) setActivePreset(null);
      await refreshPresetCatalog();
    } catch (problem) {
      showError(problem);
    } finally {
      setBusy(false);
    }
  }, [activePreset?.id, refreshPresetCatalog, showError]);

  const saveEffectPatch = useCallback((name) => {
    const patch = {
      id: `patch-${Date.now().toString(36)}-${Math.random().toString(36).slice(2, 7)}`,
      name: name.trim(),
      board: patchBoard,
      mask: patchMask,
      expression_assignments: expressionAssignmentsForBoard(expressions.assignments, lanes),
    };
    setEffectPatches((current) => [...current, patch]);
  }, [expressions.assignments, lanes, patchBoard, patchMask]);

  const removeEffectPatch = useCallback(async (id) => {
    const patch = effectPatches.find((candidate) => candidate.id === id);
    if (!patch) return;
    const patchKey = effectPatchKey(id);
    const actions = (footswitches?.actions || []).filter((action) => (
      action.type !== 'patch_select' || action.patchKey?.toLowerCase() !== patchKey.toLowerCase()
    ));
    try {
      await replaceAssignments(actions);
      await deleteExpressionPatch(patchKey);
      setEffectPatches((current) => current.filter((candidate) => candidate.id !== id));
    } catch (problem) {
      showError(problem);
    }
  }, [deleteExpressionPatch, effectPatches, footswitches?.actions, replaceAssignments, showError]);

  const applyEffectPatch = useCallback(async (patch) => {
    if (!daisyOnline) {
      showError('Daisy unavailable; cannot apply patch');
      return;
    }
    if (patch.board !== patchBoard) {
      showError('This patch was saved for a different effect board');
      return;
    }
    await mutate(async () => {
      const expressionAssignments = Array.isArray(patch.expression_assignments)
        ? patch.expression_assignments
        : expressionAssignmentsForBoard(expressions.assignments, lanes);
      await saveExpressionPatch(effectPatchKey(patch.id), expressionAssignments);
      if (!Array.isArray(patch.expression_assignments)) {
        setEffectPatches((current) => current.map((candidate) => candidate.id === patch.id
          ? { ...candidate, expression_assignments: expressionAssignments }
          : candidate));
      }
      await commands.applyEffectStates(patch.mask);
      await replaceExpressionAssignments(expressionAssignments);
    }, {
      laneIndexes: Array.from({ length: info.max_lanes }, (_, lane) => lane),
    });
  }, [commands, daisyOnline, expressions.assignments, info.max_lanes, lanes, mutate, patchBoard, replaceExpressionAssignments, saveExpressionPatch]);

  const selectedEffect = useMemo(() => {
    if (sheet?.type !== 'parameter' && sheet?.type !== 'tuner') return null;
    return lanes[sheet.lane]?.effects.find((effect) => effect.slot === sheet.slot) || sheet.effect || null;
  }, [lanes, sheet]);
  const routedLane = sheet?.type === 'input' || sheet?.type === 'output' ? lanes[sheet.lane] : null;

  return (
    <div class="touch-app">
      <Header
        connection={connection}
        daisyOnline={daisyOnline}
        cpuUsage={cpuUsage}
        tempo={tempo}
        busy={busy}
        activePreset={activePreset}
        looperOpen={sheet?.type === 'looper'}
        presetsOpen={sheet?.type === 'presets'}
        settingsOpen={sheet?.type === 'settings'}
        onTapTempo={tapTempo}
        onSetTempo={changeTempo}
        onPresets={() => {
          setSheet((current) => current?.type === 'presets' ? null : { type: 'presets' });
          refreshPresetCatalog();
        }}
        onLooper={() => setSheet((current) => current?.type === 'looper' ? null : { type: 'looper' })}
        onRefresh={refresh}
        onSettings={() => setSheet((current) => current?.type === 'settings' ? null : { type: 'settings' })}
      />
      <PatchBar
        patches={effectPatches}
        board={patchBoard}
        mask={patchMask}
        expressionAssignments={expressions.assignments}
        busy={busy}
        disabled={!daisyOnline || lanes.every((lane) => lane.effects.length === 0)}
        footswitches={footswitches}
        onApply={applyEffectPatch}
        onSave={saveEffectPatch}
        onRemove={removeEffectPatch}
        onFootswitchLearn={learnFootswitch}
        onFootswitchUnassign={removeFootswitchAssignment}
      />
      <GridSystem
        lanes={lanes}
        metadata={metadata}
        telemetry={telemetry}
        onOpenEffect={openEffect}
        quickEdit={quickEdit}
        selection={sheet?.type === 'parameter' || sheet?.type === 'tuner' ? sheet : null}
        footswitches={footswitches}
        onQuickEdit={toggleQuickEdit}
        onQuickBypass={bypassEffect}
        onQuickRemove={removeEffect}
        onFootswitchLearn={learnFootswitch}
        onFootswitchUnassign={removeFootswitchAssignment}
        onAdd={(lane, slot) => info?.offline
          ? showError('Daisy unavailable; retry refresh')
          : setSheet({ type: 'library', lane, slot })}
        onRoute={(lane, side) => info?.offline ? showError('Daisy unavailable; retry refresh') : setSheet({ type: side, lane })}
        onMove={moveEffect}
        onConnectEffect={connectEffects}
        onDisconnectEffect={disconnectEffect}
      />

      {sheet?.type === 'presets' && (
        <PresetSheet
          activePreset={activePreset}
          catalog={presetCatalog}
          available={presetStorage.available}
          writable={presetStorage.writable}
          error={presetStorage.error}
          busy={busy}
          onLoad={loadPreset}
          onSave={storePreset}
          onRename={renamePreset}
          onRemove={removePreset}
          onRefresh={refreshPresetCatalog}
          onClose={() => setSheet(null)}
        />
      )}
      {sheet?.type === 'settings' && (
        <SettingsSheet
          connection={connection}
          daisyOnline={daisyOnline}
          sampleRate={info?.sample_rate}
          cpuUsage={cpuUsage}
          onExpressionRead={readExpression}
          expressions={expressions}
          onExpressionCalibration={setExpressionCalibration}
          onExpressionCalibrationReset={resetExpressionCalibration}
          uiPreferences={uiPreferences}
          onUiPreference={(name, value) => setUiPreferences((current) => {
            const next = { ...current, [name]: value };
            saveUiPreferences(next);
            return next;
          })}
          onDaisyReconnect={async () => {
            await initialize({ background: true });
            await syncExpressionAssignments();
          }}
          onClose={() => setSheet(null)}
        />
      )}
      {sheet?.type === 'looper' && (
        <LooperSheet
          looper={looper}
          footswitches={footswitches}
          disabled={!daisyOnline || busy}
          onTrigger={async (track) => {
            try {
              await commands.looperTrigger(track);
              await refreshLooper();
            } catch (problem) { showError(problem); }
          }}
          onClear={async (track) => {
            try {
              await commands.looperClear(track);
              await refreshLooper();
            } catch (problem) { showError(problem); }
          }}
          onLearn={learnFootswitch}
          onUnassign={removeFootswitchAssignment}
          onClose={() => setSheet(null)}
        />
      )}
      {sheet?.type === 'library' && (
        <EffectLibrarySheet
          lane={sheet.lane}
          effects={info.effects}
          onChoose={(name) => mutate(
            async () => {
              if (!Number.isInteger(sheet.slot)) {
                await commands.add(sheet.lane, name);
                if (expressions.assignments?.length) await syncExpressionAssignments();
                return;
              }
              await commands.insert(sheet.lane, sheet.slot, name);
              const actions = (footswitches?.actions || []).map((action) => (
                action.type !== 'looper_command' && action.lane === sheet.lane && action.slot >= sheet.slot
                  ? { ...action, slot: action.slot + 1 }
                  : action
              ));
              await replaceAssignments(actions);
              const expressionTargets = (expressions.assignments || []).map((assignment) => (
                assignment.lane === sheet.lane && assignment.slot >= sheet.slot
                  ? { ...assignment, slot: assignment.slot + 1 }
                  : assignment
              ));
              await replaceExpressionAssignments(expressionTargets);
            },
            {
              laneIndexes: [sheet.lane],
              closeSheet: true,
            },
          )}
          onClose={() => setSheet(null)}
        />
      )}
      {sheet?.type === 'parameter' && selectedEffect && (
        <ParameterSheet
          selection={sheet}
          effect={selectedEffect}
          metadata={metadata[selectedEffect.name]}
          footswitches={footswitches}
          expressions={expressions}
          onExpressionRead={readExpression}
          onSet={(parameter, value) => mutate(
            () => commands.set(sheet.lane, sheet.slot, parameter, Number(value).toPrecision(6)),
            { slot: { lane: sheet.lane, slot: sheet.slot } },
          )}
          onBypass={(enabled) => mutate(() => commands.bypass(sheet.lane, sheet.slot, enabled), {
            laneIndexes: [sheet.lane],
          })}
          onRemove={() => mutate(() => commands.remove(sheet.lane, sheet.slot), {
            laneIndexes: [sheet.lane],
            closeSheet: true,
          })}
          onFootswitchLearn={learnFootswitch}
          onFootswitchUnassign={removeFootswitchAssignment}
          onExpressionAssign={assignExpressionParameter}
          onExpressionUnassign={unassignExpressionParameter}
          onClose={() => setSheet(null)}
        />
      )}
      {sheet?.type === 'tuner' && selectedEffect && (
        <TunerSheet
          selection={sheet}
          effect={selectedEffect}
          telemetry={telemetry[tunerKey(sheet.lane, sheet.slot)]}
          onSet={(parameter, value) => mutate(
            () => commands.set(sheet.lane, sheet.slot, parameter, Number(value).toPrecision(6)),
            { slot: { lane: sheet.lane, slot: sheet.slot } },
          )}
          onRemove={() => removeEffect(sheet.lane, sheet.slot)}
          onClose={() => setSheet(null)}
        />
      )}
      {sheet?.type === 'input' && routedLane && (
        <InputSheet
          lane={routedLane}
          allLanes={lanes}
          info={info}
          onRoute={(input) => mutate(() => commands.route(routedLane.lane, input, routedLane.output), {
            laneIndexes: [routedLane.lane],
          })}
          onInputLevel={(value) => mutate(() => commands.inputLevel(routedLane.lane, value), {
            laneIndexes: [routedLane.lane],
          })}
          onClose={() => setSheet(null)}
        />
      )}
      {sheet?.type === 'output' && routedLane && (
        <OutputSheet
          lane={routedLane}
          info={info}
          onRoute={(output) => mutate(() => commands.route(routedLane.lane, routedLane.input, output), {
            laneIndexes: [routedLane.lane],
          })}
          onLevel={(value) => mutate(() => commands.level(routedLane.lane, value), {
            laneIndexes: [routedLane.lane],
          })}
          onClear={async () => {
            if (await requestConfirm({
              title: `Clear lane ${routedLane.lane + 1}?`,
              message: 'This removes every effect from this lane.',
              confirmLabel: 'Clear lane',
              tone: 'danger',
            })) {
              mutate(() => commands.clear(routedLane.lane), {
                laneIndexes: [routedLane.lane],
                closeSheet: true,
              });
            }
          }}
          onClose={() => setSheet(null)}
        />
      )}
      {busy && <div class="busy-indicator" aria-label="Applying change"><span /></div>}
      {error && <div class="error-toast" role="alert">{error}</div>}
      <TouchKeyboard />
    </div>
  );
}

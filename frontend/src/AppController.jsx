import { useCallback, useEffect, useMemo, useRef, useState } from 'preact/hooks';
import { GridSystem } from './components/GridSystem.jsx';
import { EffectLibrarySheet, ParameterSheet, RouteSheet, SettingsSheet } from './components/Sheets.jsx';
import { CommandManager } from './protocol/CommandManager.js';
import {
  cancelFootswitchLearn,
  getFootswitches,
  startFootswitchLearn,
  unassignFootswitch,
} from './protocol/SystemApi.js';
import { applyUiPreferences, loadUiPreferences, saveUiPreferences } from './settings.js';

const FALLBACK_INFO = {
  sample_rate: null,
  max_lanes: 4,
  max_slots: 8,
  effects: [],
  inputs: ['in1', 'in2', 'mix', 'lane0', 'lane1', 'lane2', 'lane3'],
  outputs: ['out1', 'out2', 'both', 'none'],
  commands: [],
  offline: true,
};

const FALLBACK_EFFECTS = ['compressor', 'eq', 'StrymonBluesky', 'delay'];

const FALLBACK_LANES = Array.from({ length: FALLBACK_INFO.max_lanes }, (_, lane) => ({
  lane,
  active: false,
  input: lane === 0 ? 'in1' : 'mix',
  output: lane === 0 ? 'both' : 'none',
  level: 1,
  effects: lane === 0
    ? FALLBACK_EFFECTS.map((name, slot) => ({ lane, slot, name, enabled: true, params: {} }))
    : [],
}));

function Header({ connection, daisyOnline, cpuUsage, busy, settingsOpen, onRefresh, onSettings }) {
  const cpu = Number.isFinite(cpuUsage) ? Math.round(cpuUsage) : 42;
  const bpm = 124;
  const transportClass = daisyOnline ? (connection === 'offline' ? 'http' : connection) : 'offline';

  return (
    <header class="app-header">
      <div class="brand-mark" aria-label="Preset 1A"><strong>1</strong><span>A</span></div> 
      <div class="brand-copy"><small>van Es</small><h1>CHIMERA MULTI FX</h1></div>
      <div class="header-status" aria-label="System status">
        <span class={`transport ${transportClass}`}><i aria-hidden="true" />{daisyOnline ? 'Online' : 'Offline'}</span>
        <span class="status-readout">CPU {cpu}% <b>·</b> BPM: {bpm}</span>
        <button class="refresh-action" type="button" onClick={onRefresh} disabled={busy} aria-label="Refresh DSP state">↻</button>
      </div>
      <div class="mode-label">↗ TAP</div>
      <button
        class={`settings-action ${settingsOpen ? 'is-active' : ''}`}
        type="button"
        onClick={onSettings}
        aria-label="Open settings"
        aria-pressed={settingsOpen}
      >
        <span aria-hidden="true">⚙</span>
      </button>
    </header>
  );
}

export function AppController() {
  const [info, setInfo] = useState(FALLBACK_INFO);
  const [lanes, setLanes] = useState(FALLBACK_LANES);
  const [cpuUsage, setCpuUsage] = useState(null);
  const [metadata, setMetadata] = useState({});
  const [connection, setConnection] = useState('offline');
  const [daisyOnline, setDaisyOnline] = useState(false);
  const [sheet, setSheet] = useState(null);
  const [quickEdit, setQuickEdit] = useState(null);
  const [footswitches, setFootswitches] = useState(null);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');
  const [uiPreferences, setUiPreferences] = useState(loadUiPreferences);
  const commandRef = useRef(null);
  if (!commandRef.current) commandRef.current = new CommandManager(setConnection);
  const commands = commandRef.current;

  const showError = useCallback((problem) => {
    setError(problem?.message || String(problem));
    window.setTimeout(() => setError(''), 3500);
  }, []);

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

  const mergeLane = useCallback((lane) => {
    setLanes((current) => {
      const next = [...current];
      next[lane.lane] = lane;
      return next;
    });
  }, []);

  const mergeSlot = useCallback((slot) => {
    setLanes((current) => current.map((lane, laneIndex) => {
      if (laneIndex !== slot.lane) return lane;
      return {
        ...lane,
        effects: lane.effects.map((effect) => effect.slot === slot.slot ? slot : effect),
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
      if (info?.offline) {
        const capabilities = await commands.info();
        setInfo(capabilities);
      }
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

  const sameEffect = useCallback((a, b) => a && b && a.lane === b.lane && a.slot === b.slot, []);

  const toggleQuickEdit = useCallback((lane, slot) => {
    setQuickEdit((current) => sameEffect(current, { lane, slot }) ? null : { lane, slot });
  }, [sameEffect]);

  const cancelLearn = useCallback(async () => {
    if (!footswitches?.learning?.active) return;
    setFootswitches((current) => ({ ...current, learning: { active: false, lane: -1, slot: -1 } }));
    try { await cancelFootswitchLearn(); }
    catch (problem) { showError(problem); }
  }, [footswitches, showError]);

  const learnFootswitch = useCallback(async (lane, slot) => {
    const isSameTarget = footswitches?.learning?.active
      && footswitches.learning.lane === lane
      && footswitches.learning.slot === slot;
    if (isSameTarget) {
      await cancelLearn();
      return;
    }
    setFootswitches((current) => ({ ...current, learning: { active: true, lane, slot } }));
    try { await startFootswitchLearn(lane, slot); }
    catch (problem) {
      setFootswitches((current) => ({ ...current, learning: { active: false, lane: -1, slot: -1 } }));
      showError(problem);
    }
  }, [cancelLearn, footswitches, showError]);

  const removeFootswitchAssignment = useCallback(async (button, lane, slot) => {
    const previous = footswitches;
    setFootswitches((current) => ({
      ...current,
      assignments: current?.assignments?.filter((assignment) => !(assignment.button === button
        && assignment.lane === lane && assignment.slot === slot)) || [],
    }));
    try { await unassignFootswitch(button, lane, slot); }
    catch (problem) {
      setFootswitches(previous);
      showError(problem);
    }
  }, [footswitches, showError]);

  useEffect(() => {
    getFootswitches().then(setFootswitches).catch(showError);
  }, [showError]);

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
    mutate(() => commands.remove(lane, slot), { laneIndexes: [lane], closeSheet: true });
  }, [cancelLearn, commands, footswitches, info, mutate]);

  const initialize = useCallback(async ({ background = false } = {}) => {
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
      setDaisyOnline(true);
      commands.connect().catch(() => setConnection('http'));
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
    const timer = window.setTimeout(() => initialize({ background: true }), 750);
    return () => window.clearTimeout(timer);
  }, [initialize]);

  useEffect(() => {
    if (!info) return undefined;
    const timer = window.setInterval(refreshCpuUsage, 2000);
    return () => window.clearInterval(timer);
  }, [info, refreshCpuUsage]);

  useEffect(() => commands.subscribe((bridgeEvent) => {
    if (bridgeEvent.type === 'slot_changed') {
      setLanes((current) => current.map((lane, laneIndex) => {
        if (laneIndex !== bridgeEvent.lane) return lane;
        return {
          ...lane,
          effects: lane.effects.map((effect) => effect.slot === bridgeEvent.slot
            ? { ...effect, enabled: bridgeEvent.enabled }
            : effect),
        };
      }));
      setDaisyOnline(true);
      return;
    }
    if (bridgeEvent.type === 'footswitch_assigned') {
      setFootswitches((current) => {
        const assignment = {
          button: bridgeEvent.button,
          lane: bridgeEvent.lane,
          slot: bridgeEvent.slot,
        };
        const exists = current?.assignments?.some((candidate) => candidate.button === assignment.button
          && candidate.lane === assignment.lane && candidate.slot === assignment.slot);
        return {
          ...current,
          learning: { active: false, lane: -1, slot: -1 },
          assignments: exists ? current.assignments : [...(current?.assignments || []), assignment],
        };
      });
      return;
    }
    if (bridgeEvent.type === 'footswitch_unassigned') {
      setFootswitches((current) => ({
        ...current,
        assignments: current?.assignments?.filter((assignment) => !(assignment.button === bridgeEvent.button
          && assignment.lane === bridgeEvent.lane && assignment.slot === bridgeEvent.slot)) || [],
      }));
      return;
    }
    if (bridgeEvent.type === 'footswitch_learn_started') {
      setFootswitches((current) => ({
        ...current,
        learning: { active: true, lane: bridgeEvent.lane, slot: bridgeEvent.slot },
      }));
      return;
    }
    if (bridgeEvent.type === 'footswitch_learn_cancelled') {
      setFootswitches((current) => ({ ...current, learning: { active: false, lane: -1, slot: -1 } }));
    }
  }), [commands]);

  const openEffect = useCallback(async (lane, slot) => {
    if (info?.offline) return;
    const effect = lanes[lane]?.effects.find((candidate) => candidate.slot === slot);
    if (!effect) return;
    setQuickEdit(null);
    setSheet({ type: 'parameter', lane, slot, effect });
    try {
      const slotStatus = await commands.statusSlot(lane, slot);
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

    return mutate(() => commands.move(fromLane, fromSlot, toLane, toSlot), {
      laneIndexes: [fromLane, toLane],
      closeSheet: true,
    });
  }, [commands, info, mutate, showError]);

  const selectedEffect = useMemo(() => {
    if (sheet?.type !== 'parameter') return null;
    return lanes[sheet.lane]?.effects.find((effect) => effect.slot === sheet.slot) || sheet.effect || null;
  }, [lanes, sheet]);
  const routedLane = sheet?.type === 'route' ? lanes[sheet.lane] : null;

  return (
    <div class="touch-app">
      <Header
        connection={connection}
        daisyOnline={daisyOnline}
        cpuUsage={cpuUsage}
        busy={busy}
        settingsOpen={sheet?.type === 'settings'}
        onRefresh={info ? refresh : initialize}
        onSettings={() => setSheet((current) => current?.type === 'settings' ? null : { type: 'settings' })}
      />
      {info ? (
        <GridSystem
          lanes={lanes}
          info={info}
          metadata={metadata}
          onOpenEffect={openEffect}
          quickEdit={quickEdit}
          selection={sheet?.type === 'parameter' ? sheet : null}
          footswitches={footswitches}
          onQuickEdit={toggleQuickEdit}
          onQuickBypass={bypassEffect}
          onQuickRemove={removeEffect}
          onFootswitchLearn={learnFootswitch}
          onFootswitchUnassign={removeFootswitchAssignment}
          onAdd={(lane) => info?.offline ? showError('Daisy unavailable; retry refresh') : setSheet({ type: 'library', lane })}
          onRoute={(lane) => info?.offline ? showError('Daisy unavailable; retry refresh') : setSheet({ type: 'route', lane })}
          onMove={moveEffect}
        />
      ) : <div class="boot-state"><span class="spinner" />CONNECTING TO DSP</div>}

      {sheet?.type === 'settings' && (
        <SettingsSheet
          connection={connection}
          daisyOnline={daisyOnline}
          sampleRate={info?.sample_rate}
          cpuUsage={cpuUsage}
          uiPreferences={uiPreferences}
          onUiPreference={(name, value) => setUiPreferences((current) => {
            const next = { ...current, [name]: value };
            saveUiPreferences(next);
            return next;
          })}
          onDaisyReconnect={() => initialize({ background: true })}
          onClose={() => setSheet(null)}
        />
      )}
      {sheet?.type === 'library' && info && (
        <EffectLibrarySheet
          lane={sheet.lane}
          effects={info.effects}
          onChoose={(name) => mutate(() => commands.add(sheet.lane, name), {
            laneIndexes: [sheet.lane],
            closeSheet: true,
          })}
          onClose={() => setSheet(null)}
        />
      )}
      {sheet?.type === 'parameter' && selectedEffect && (
        <ParameterSheet
          selection={sheet}
          effect={selectedEffect}
          metadata={metadata[selectedEffect.name]}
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
          onClose={() => setSheet(null)}
        />
      )}
      {sheet?.type === 'route' && routedLane && info && (
        <RouteSheet
          lane={routedLane}
          info={info}
          onRoute={(input, output) => mutate(() => commands.route(routedLane.lane, input, output), {
            laneIndexes: [routedLane.lane],
          })}
          onLevel={(value) => mutate(() => commands.level(routedLane.lane, value), {
            laneIndexes: [routedLane.lane],
          })}
          onClear={() => {
            if (confirm(`Clear lane ${routedLane.lane + 1}?`)) {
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
    </div>
  );
}

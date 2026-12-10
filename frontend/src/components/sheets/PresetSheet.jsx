import { useMemo, useState } from 'preact/hooks';
import { Sheet } from './Sheet.jsx';

const SLOT_LETTERS = ['A', 'B', 'C', 'D'];

function presetLocation(id) {
  const match = /^(\d{1,2})([A-D])$/.exec(id || '');
  return match ? { bank: Number(match[1]), slot: match[2] } : null;
}

export function PresetSheet({ activePreset, catalog, available, writable, busy, error, onLoad, onSave, onRename, onRemove, onRefresh, onClose }) {
  const [editor, setEditor] = useState(null);
  const [name, setName] = useState('');
  const [newBank, setNewBank] = useState(activePreset?.bank || 1);
  const [newSlot, setNewSlot] = useState(activePreset?.slot || 'A');
  const presetGroups = useMemo(() => {
    const groups = new Map();
    catalog.forEach((preset) => {
      const location = presetLocation(preset.id);
      if (!location) return;
      if (!groups.has(location.bank)) groups.set(location.bank, []);
      groups.get(location.bank).push({ ...preset, ...location });
    });
    return [...groups.entries()]
      .sort(([bankA], [bankB]) => bankA - bankB)
      .map(([bank, presets]) => ({
        bank,
        presets: presets.sort((a, b) => a.slot.localeCompare(b.slot)),
      }));
  }, [catalog]);
  const presetsById = useMemo(() => new Map(catalog.map((preset) => [preset.id, preset])), [catalog]);

  const beginRename = (preset) => {
    setEditor({ mode: 'rename', id: preset.id });
    setName(preset.name);
  };
  const beginCreate = () => {
    setEditor({ mode: 'create' });
    setName('');
  };
  const chooseBank = (value) => setNewBank(Math.max(1, Math.min(99, Number(value) || 1)));

  return (
    <Sheet
      title="Preset Browser"
      eyebrow="Chimera library · ESP32 SD"
      onClose={onClose}
      className="preset-browser"
      actions={<button type="button" class="preset-close" onClick={onClose}>Back to effects</button>}
    >
      <div class="preset-toolbar">
        <button type="button" class="preset-new" onClick={beginCreate} disabled={busy || !writable}>New preset</button>
        <span>{catalog.length} preset{catalog.length === 1 ? '' : 's'}</span>
        <button type="button" class="preset-refresh" onClick={onRefresh} disabled={busy}>Refresh</button>
      </div>

      {!available && <div class="preset-unavailable" role="status"><strong>Preset storage unavailable</strong><span>{error || 'Insert a writable SD card to load and save presets.'}</span></div>}

      {editor?.mode === 'create' && (
        <form class="preset-create-form" onSubmit={(event) => {
          event.preventDefault();
          const nextName = name.trim();
          const id = `${newBank}${newSlot}`;
          if (!nextName) return;
          const existing = presetsById.get(id);
          if (existing && !confirm(`Overwrite ${id} — ${existing.name}?`)) return;
          setEditor(null);
          onSave(id, nextName);
        }}>
          <label>Bank<input type="number" min="1" max="99" value={newBank} onInput={(event) => chooseBank(event.currentTarget.value)} /></label>
          <label>Slot<select value={newSlot} onChange={(event) => setNewSlot(event.currentTarget.value)}>{SLOT_LETTERS.map((slot) => <option value={slot} key={slot}>{slot}</option>)}</select></label>
          <label class="preset-create-name">Name<input autoFocus maxLength="40" value={name} onInput={(event) => setName(event.currentTarget.value)} placeholder="Preset name" /></label>
          <button type="submit" disabled={!name.trim()}>Save current</button>
          <button type="button" onClick={() => setEditor(null)}>Cancel</button>
        </form>
      )}

      <div class="preset-list" aria-busy={busy}>
        {presetGroups.length === 0 && available && <div class="preset-empty" role="status"><strong>No presets saved</strong><span>Use New preset to save the current effect setup.</span></div>}
        {presetGroups.map(({ bank, presets }) => (
          <section class="preset-group" aria-labelledby={`preset-bank-${bank}`} key={bank}>
            <h3 id={`preset-bank-${bank}`}>Bank {bank}</h3>
            {presets.map((preset) => {
              const active = activePreset?.id === preset.id;
              return (
                <article class={`preset-row ${active ? 'is-active' : ''}`} key={preset.id}>
                  <strong class="preset-id"><small>Slot</small>{preset.slot}</strong>
                  <span class="preset-name">{preset.name}</span>
                  <div class="preset-actions">
                    <button type="button" onClick={() => onLoad(preset.id)} disabled={busy || !available}>Load</button>
                    <button type="button" onClick={() => {
                      if (confirm(`Overwrite ${preset.id} — ${preset.name}?`)) onSave(preset.id, preset.name);
                    }} disabled={busy || !writable}>Save current</button>
                    <button type="button" onClick={() => beginRename(preset)} disabled={busy || !writable}>Rename</button>
                    <button type="button" class="danger-action" onClick={() => {
                      if (confirm(`Remove ${preset.id} — ${preset.name}?`)) onRemove(preset.id);
                    }} disabled={busy || !writable}>Remove</button>
                  </div>
                  {editor?.mode === 'rename' && editor.id === preset.id && (
                    <form class="preset-name-form" onSubmit={(event) => {
                      event.preventDefault();
                      const nextName = name.trim();
                      if (!nextName) return;
                      setEditor(null);
                      onRename(preset.id, nextName);
                    }}>
                      <input autoFocus maxLength="40" value={name} onInput={(event) => setName(event.currentTarget.value)} placeholder="Preset name" aria-label={`Name for preset ${preset.id}`} />
                      <button type="submit" disabled={!name.trim()}>Rename</button>
                      <button type="button" onClick={() => setEditor(null)}>Cancel</button>
                    </form>
                  )}
                </article>
              );
            })}
          </section>
        ))}
      </div>
    </Sheet>
  );
}

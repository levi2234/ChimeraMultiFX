import { useEffect, useMemo, useState } from 'preact/hooks';
import { Sheet } from './Sheet.jsx';

const SLOT_LETTERS = ['A', 'B', 'C', 'D'];

export function PresetSheet({ activePreset, catalog, available, writable, busy, error, onLoad, onSave, onRename, onRemove, onRefresh, onClose }) {
  const [bank, setBank] = useState(activePreset?.bank || 1);
  const [editor, setEditor] = useState(null);
  const [name, setName] = useState('');
  const presetsById = useMemo(() => new Map(catalog.map((preset) => [preset.id, preset])), [catalog]);

  useEffect(() => {
    if (activePreset?.bank) setBank(activePreset.bank);
  }, [activePreset?.bank]);

  const chooseBank = (value) => setBank(Math.max(1, Math.min(99, Number(value) || 1)));
  const beginEditor = (id, mode, currentName = '') => {
    setEditor({ id, mode });
    setName(currentName);
  };
  const saveCurrent = (preset, id) => {
    if (preset) {
      if (confirm(`Overwrite ${id} — ${preset.name}?`)) onSave(id, preset.name);
    } else {
      beginEditor(id, 'save');
    }
  };

  return (
    <Sheet
      title="Preset Browser"
      eyebrow="Chimera library · ESP32 SD"
      onClose={onClose}
      className="preset-browser"
      actions={<button type="button" class="preset-close" onClick={onClose}>Back to effects</button>}
    >
      <div class="preset-toolbar">
        <button type="button" onClick={() => chooseBank(bank - 1)} disabled={busy || bank <= 1} aria-label="Previous bank">−</button>
        <label>Bank<input type="number" min="1" max="99" value={bank} onInput={(event) => chooseBank(event.currentTarget.value)} /></label>
        <button type="button" onClick={() => chooseBank(bank + 1)} disabled={busy || bank >= 99} aria-label="Next bank">+</button>
        <button type="button" class="preset-refresh" onClick={onRefresh} disabled={busy}>Refresh</button>
      </div>

      {!available && <div class="preset-unavailable" role="status"><strong>Preset storage unavailable</strong><span>{error || 'Insert a writable SD card to load and save presets.'}</span></div>}

      <div class="preset-list" aria-busy={busy}>
        {SLOT_LETTERS.map((letter) => {
          const id = `${bank}${letter}`;
          const preset = presetsById.get(id);
          const active = activePreset?.id === id;
          return (
            <article class={`preset-row ${active ? 'is-active' : ''}`} key={id}>
              <strong class="preset-id">{id}</strong>
              <span class="preset-name">{preset?.name || 'Empty slot'}</span>
              <div class="preset-actions">
                <button type="button" onClick={() => onLoad(id)} disabled={busy || !available || !preset}>Load</button>
                <button type="button" onClick={() => saveCurrent(preset, id)} disabled={busy || !writable}>Save current</button>
                <button type="button" onClick={() => beginEditor(id, 'rename', preset.name)} disabled={busy || !writable || !preset}>Rename</button>
                <button type="button" class="danger-action" onClick={() => {
                  if (confirm(`Remove ${id} — ${preset.name}?`)) onRemove(id);
                }} disabled={busy || !writable || !preset}>Remove</button>
              </div>
              {editor?.id === id && (
                <form class="preset-name-form" onSubmit={(event) => {
                  event.preventDefault();
                  const nextName = name.trim();
                  if (!nextName) return;
                  const mode = editor.mode;
                  setEditor(null);
                  if (mode === 'rename') onRename(id, nextName);
                  else onSave(id, nextName);
                }}>
                  <input autoFocus maxLength="40" value={name} onInput={(event) => setName(event.currentTarget.value)} placeholder="Preset name" aria-label={`Name for preset ${id}`} />
                  <button type="submit" disabled={!name.trim()}>{editor.mode === 'rename' ? 'Rename' : 'Save'}</button>
                  <button type="button" onClick={() => setEditor(null)}>Cancel</button>
                </form>
              )}
            </article>
          );
        })}
      </div>
    </Sheet>
  );
}

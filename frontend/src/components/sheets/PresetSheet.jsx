import { useMemo, useState } from 'preact/hooks';
import { CustomSelect } from '../CustomSelect.jsx';
import { useConfirmDialog } from '../ConfirmDialog.jsx';
import { Sheet, SheetCloseButton } from './Sheet.jsx';

const SLOT_LETTERS = ['A', 'B', 'C', 'D'];

function presetLocation(id) {
  const match = /^(\d{1,2})([A-D])$/.exec(id || '');
  return match ? { bank: Number(match[1]), slot: match[2] } : null;
}

function PresetActionIcon({ name }) {
  const paths = {
    load: <><path d="M12 3v11m-4-4 4 4 4-4" /><path d="M5 16v4h14v-4" /></>,
    save: <><path d="M5 3h12l3 3v15H4V3z" /><path d="M8 3v6h8V3M8 21v-7h8v7" /></>,
    rename: <><path d="m4 16.5-.8 3.3 3.3-.8L19 6.5 17 4.5z" /><path d="m15.5 6 2.5 2.5" /></>,
    remove: <><path d="M4 7h16M10 11v6m4-6v6M6 7l1 14h10l1-14" /><path d="M9 7V4h6v3" /></>,
  };
  return <svg viewBox="0 0 24 24" aria-hidden="true">{paths[name]}</svg>;
}

export function PresetSheet({ activePreset, catalog, available, writable, busy, error, onLoad, onSave, onRename, onRemove, onRefresh, onClose }) {
  const requestConfirm = useConfirmDialog();
  const [editor, setEditor] = useState(null);
  const [name, setName] = useState('');
  const [newBank, setNewBank] = useState(activePreset?.bank || 1);
  const [newSlot, setNewSlot] = useState(activePreset?.slot || 'A');
  const [search, setSearch] = useState('');
  const [bankFilter, setBankFilter] = useState('');
  const [slotFilter, setSlotFilter] = useState('');
  const presetEntries = useMemo(() => catalog
    .map((preset) => {
      const location = presetLocation(preset.id);
      return location ? { ...preset, ...location } : null;
    })
    .filter(Boolean)
    .sort((a, b) => a.bank - b.bank || a.slot.localeCompare(b.slot)), [catalog]);
  const banks = useMemo(() => [...new Set(presetEntries.map((preset) => preset.bank))].sort((a, b) => a - b), [presetEntries]);
  const filteredPresets = useMemo(() => {
    const normalizedSearch = search.trim().toLowerCase();
    return presetEntries.filter((preset) => {
      const matchesSearch = !normalizedSearch || `${preset.id} ${preset.name}`.toLowerCase().includes(normalizedSearch);
      const matchesBank = !bankFilter || preset.bank === Number(bankFilter);
      const matchesSlot = !slotFilter || preset.slot === slotFilter;
      return matchesSearch && matchesBank && matchesSlot;
    });
  }, [presetEntries, search, bankFilter, slotFilter]);
  const presetsById = useMemo(() => new Map(catalog.map((preset) => [preset.id, preset])), [catalog]);
  const presetToolbar = (
    <>
      <div class="preset-browser-controls">
        <label class="preset-search">
          <span aria-hidden="true">⌕</span>
          <input type="search" value={search} onInput={(event) => setSearch(event.currentTarget.value)} placeholder="Search presets" aria-label="Search presets" />
        </label>
        <details class="preset-location-filter">
          <summary>Find by bank or slot <span aria-hidden="true">⌄</span></summary>
          <div class="preset-location-options">
            <label>Bank
              <CustomSelect
                ariaLabel="Filter by bank"
                value={bankFilter}
                onChange={setBankFilter}
                options={[[ '', 'All banks' ], ...banks.map((bank) => [bank, `Bank ${bank}`])]}
              />
            </label>
            <label>Slot
              <CustomSelect
                ariaLabel="Filter by slot"
                value={slotFilter}
                onChange={setSlotFilter}
                options={[[ '', 'All slots' ], ...SLOT_LETTERS.map((slot) => [slot, `Slot ${slot}`])]}
              />
            </label>
            {(bankFilter || slotFilter) && <button type="button" class="preset-filter-clear" onClick={() => { setBankFilter(''); setSlotFilter(''); }}>Clear location</button>}
          </div>
        </details>
        <div class="preset-list-tools">
          <span class="preset-result-count">
            {filteredPresets.length === presetEntries.length
              ? `${presetEntries.length} preset${presetEntries.length === 1 ? '' : 's'}`
              : `${filteredPresets.length} of ${presetEntries.length}`}
          </span>
          <button type="button" class="preset-refresh" onClick={onRefresh} disabled={busy}>Refresh</button>
        </div>
      </div>
      <SheetCloseButton onClick={onClose} label="Close preset browser" />
    </>
  );

  const beginRename = (preset) => {
    setEditor({ mode: 'rename', id: preset.id });
    setName(preset.name);
  };
  const beginCreate = () => {
    setEditor({ mode: 'create' });
    setName('');
    setSearch('');
    setBankFilter('');
    setSlotFilter('');
  };
  const chooseBank = (value) => setNewBank(Math.max(1, Math.min(99, Number(value) || 1)));

  return (
    <Sheet
      title="Preset Browser"
      onClose={onClose}
      className="preset-browser"
      actions={presetToolbar}
    >
      {!available && <div class="preset-unavailable" role="status"><strong>Preset storage unavailable</strong><span>{error || 'Insert a writable SD card to load and save presets.'}</span></div>}

      <div class="preset-list" aria-busy={busy}>
        {editor?.mode === 'create' ? (
          <form class="preset-create-form" onSubmit={async (event) => {
            event.preventDefault();
            const nextName = name.trim();
            const id = `${newBank}${newSlot}`;
            if (!nextName) return;
            const existing = presetsById.get(id);
            if (existing && !await requestConfirm({
              title: `Overwrite preset ${id}?`,
              message: `“${existing.name}” will be replaced with the current setup.`,
              confirmLabel: 'Overwrite',
              tone: 'danger',
            })) return;
            setEditor(null);
            onSave(id, nextName);
          }}>
            <label>Bank<input type="number" min="1" max="99" value={newBank} onInput={(event) => chooseBank(event.currentTarget.value)} /></label>
            <label>Slot<CustomSelect ariaLabel="New preset slot" value={newSlot} onChange={setNewSlot} options={SLOT_LETTERS.map((slot) => [slot, slot])} /></label>
            <label class="preset-create-name">Name<input autoFocus maxLength="40" value={name} onInput={(event) => setName(event.currentTarget.value)} placeholder="Preset name" /></label>
            <button type="submit" disabled={!name.trim() || busy || !writable}>Save current</button>
            <button type="button" onClick={() => setEditor(null)}>Cancel</button>
          </form>
        ) : (
          <button type="button" class="preset-row preset-add-row" onClick={beginCreate} disabled={busy || !writable} aria-label="Create a new preset">
            <strong class="preset-id" aria-hidden="true">＋</strong>
            <span class="preset-name">New preset</span>
            <span class="preset-add-hint">Save current setup</span>
          </button>
        )}
        {presetEntries.length === 0 && available && <div class="preset-empty" role="status"><strong>No presets saved yet</strong><span>Choose the row above to save the current setup.</span></div>}
        {presetEntries.length > 0 && filteredPresets.length === 0 && <div class="preset-empty" role="status"><strong>No matching presets</strong><span>Adjust your search or bank and slot filters.</span></div>}
        {filteredPresets.map((preset) => {
          const active = activePreset?.id === preset.id;
          return (
            <article class={`preset-row ${active ? 'is-active' : ''}`} key={preset.id}>
              <strong class="preset-id" aria-label={`Bank ${preset.bank}, slot ${preset.slot}`}>{preset.id}</strong>
              <span class="preset-name">{preset.name}</span>
              <div class="preset-actions">
                <button type="button" aria-label={`Load preset ${preset.id}`} title={`Load ${preset.name}`} onClick={() => onLoad(preset.id)} disabled={busy || !available}><PresetActionIcon name="load" /></button>
                <button type="button" onClick={async () => {
                  if (await requestConfirm({
                    title: `Overwrite preset ${preset.id}?`,
                    message: `“${preset.name}” will be replaced with the current setup.`,
                    confirmLabel: 'Overwrite',
                    tone: 'danger',
                  })) onSave(preset.id, preset.name);
                }} aria-label={`Save current setup to ${preset.id}`} title={`Save current setup to ${preset.name}`} disabled={busy || !writable}><PresetActionIcon name="save" /></button>
                <button type="button" aria-label={`Rename preset ${preset.id}`} title={`Rename ${preset.name}`} onClick={() => beginRename(preset)} disabled={busy || !writable}><PresetActionIcon name="rename" /></button>
                <button type="button" class="danger-action" onClick={() => {
                  void requestConfirm({
                    title: `Remove preset ${preset.id}?`,
                    message: `“${preset.name}” will be deleted from storage.`,
                    confirmLabel: 'Remove preset',
                    tone: 'danger',
                  }).then((accepted) => { if (accepted) onRemove(preset.id); });
                }} aria-label={`Remove preset ${preset.id}`} title={`Remove ${preset.name}`} disabled={busy || !writable}><PresetActionIcon name="remove" /></button>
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
      </div>
    </Sheet>
  );
}

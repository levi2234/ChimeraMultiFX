import { useState } from 'preact/hooks';
import { effectColor, effectGlyph, effectLabel, groupEffectsByType } from '../../effects.js';
import { Sheet } from './Sheet.jsx';

export function EffectLibrarySheet({ lane, effects, onChoose, onClose }) {
  const groupedEffects = groupEffectsByType(effects);
  const [selectedType, setSelectedType] = useState(groupedEffects[0]?.id);
  const selectedGroup = groupedEffects.find((group) => group.id === selectedType) || groupedEffects[0];

  return (
    <Sheet title="Effects" eyebrow={`LANE ${lane + 1}`} onClose={onClose} className="library-sheet cortex-library-sheet">
      <div class="cortex-library">
        <nav class="cortex-category-rail" aria-label="Effect categories">
          {groupedEffects.map((group) => (
            <button
              type="button"
              class={`cortex-category ${group.id === selectedGroup?.id ? 'is-selected' : ''}`}
              style={{ '--effect-color': effectColor(group.effects[0]) }}
              onClick={() => setSelectedType(group.id)}
              aria-label={group.label}
              aria-pressed={group.id === selectedGroup?.id}
              key={group.id}
            >
              <span aria-hidden="true">{effectGlyph(group.effects[0])}</span>
            </button>
          ))}
        </nav>
        <section class="cortex-effect-browser" aria-label={`${selectedGroup?.label || 'Effect'} list`}>
          <header class="cortex-tabs">
            <button type="button" class="is-selected">{selectedGroup?.label || 'Effects'}</button>
          </header>
          <div class="cortex-effect-list">
            {selectedGroup?.effects.map((name) => (
              <button type="button" class="cortex-effect-option" style={{ '--effect-color': effectColor(name) }} onClick={() => onChoose(name)} key={name}>
                <span>{effectLabel(name)}</span>
              </button>
            ))}
          </div>
        </section>
      </div>
    </Sheet>
  );
}

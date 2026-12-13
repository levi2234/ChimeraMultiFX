import { useEffect, useRef, useState } from 'preact/hooks';
import { effectColor, effectGlyph, effectLabel, groupEffectsByType } from '../../effects.js';
import { Sheet } from './Sheet.jsx';

function CategoryIcon({ type }) {
  const paths = {
    distortion: <path d="M13.3 2.8 5.9 13h5.2l-.5 8.2L18.2 11h-5.3l.4-8.2Z" />,
    modulation: <path d="M3 12c2.9-7.4 5.8-7.4 8.7 0s5.8 7.4 8.7 0" />,
    time: <><circle cx="12" cy="12" r="8.2" /><path d="M12 7v5l3.5 2" /></>,
    dynamics: <><path d="M5 18V9m7 9V5m7 13v-6" /><path d="M3 19h18" /></>,
    utility: <><path d="M8 3v5m8-5v5M6 8h12v3a6 6 0 0 1-12 0V8Z" /><path d="M12 17v4" /></>,
    filter: <path d="M4 5h16l-6.1 7v5.4L10 19v-7L4 5Z" />,
  };

  return (
    <svg class={type === 'distortion' ? 'is-filled' : ''} viewBox="0 0 24 24" aria-hidden="true" focusable="false">
      {paths[type] || paths.dynamics}
    </svg>
  );
}

function ChevronIcon({ direction = 'right' }) {
  const path = direction === 'left' ? 'm14.5 5-7 7 7 7' : 'm9.5 5 7 7-7 7';
  return <svg viewBox="0 0 24 24" aria-hidden="true" focusable="false"><path d={path} /></svg>;
}

function CloseIcon() {
  return <svg viewBox="0 0 24 24" aria-hidden="true" focusable="false"><path d="m6 6 12 12M18 6 6 18" /></svg>;
}

export function EffectLibrarySheet({ lane, effects, onChoose, onClose }) {
  const groupedEffects = groupEffectsByType(effects);
  const [selectedType, setSelectedType] = useState(groupedEffects[0]?.id);
  const [selectedSubcategory, setSelectedSubcategory] = useState(null);
  const [compactDrawer, setCompactDrawer] = useState(false);
  const topicTriggerRef = useRef(null);
  const drawerBackRef = useRef(null);
  const restoreTopicFocusRef = useRef(false);
  const selectedGroup = groupedEffects.find((group) => group.id === selectedType) || groupedEffects[0];
  const selectedSubgroup = selectedGroup?.subgroups.find((group) => group.id === selectedSubcategory);
  const hideTopicsForCompactDrawer = compactDrawer && Boolean(selectedSubgroup);

  useEffect(() => {
    const mediaQuery = window.matchMedia('(max-width: 840px)');
    const updateCompactDrawer = () => setCompactDrawer(mediaQuery.matches);
    updateCompactDrawer();
    if (mediaQuery.addEventListener) mediaQuery.addEventListener('change', updateCompactDrawer);
    else mediaQuery.addListener?.(updateCompactDrawer);
    return () => {
      if (mediaQuery.removeEventListener) mediaQuery.removeEventListener('change', updateCompactDrawer);
      else mediaQuery.removeListener?.(updateCompactDrawer);
    };
  }, []);

  useEffect(() => {
    if (selectedType && groupedEffects.some((group) => group.id === selectedType)) return;
    if (groupedEffects[0]?.id) setSelectedType(groupedEffects[0].id);
  }, [groupedEffects, selectedType]);

  useEffect(() => {
    if (selectedSubgroup) {
      drawerBackRef.current?.focus({ preventScroll: true });
    } else if (restoreTopicFocusRef.current) {
      topicTriggerRef.current?.focus({ preventScroll: true });
      restoreTopicFocusRef.current = false;
    }
  }, [selectedSubcategory, selectedSubgroup?.id]);

  function chooseCategory(group) {
    restoreTopicFocusRef.current = false;
    setSelectedType(group.id);
    setSelectedSubcategory(null);
  }

  function openTopic(group, event) {
    topicTriggerRef.current = event.currentTarget;
    setSelectedSubcategory(group.id);
  }

  function returnToTopics() {
    restoreTopicFocusRef.current = true;
    setSelectedSubcategory(null);
  }

  return (
    <Sheet title="Effects" eyebrow={`LANE ${lane + 1}`} onClose={onClose} className={`library-sheet cortex-library-sheet ${selectedSubgroup ? 'has-effects-drawer' : ''}`}>
      <div class="cortex-library">
        <header class="cortex-library-header">
          <button type="button" class="cortex-close-button" onClick={onClose} aria-label="Close effects drawer">
            <CloseIcon />
          </button>
        </header>

        <nav class="cortex-category-rail" aria-label="Effect categories">
          {groupedEffects.map((group) => (
            <button
              type="button"
              class={`cortex-category ${group.id === selectedGroup?.id ? 'is-selected' : ''}`}
              style={{ '--effect-color': effectColor(group.effects[0]) }}
              onClick={() => chooseCategory(group)}
              aria-pressed={group.id === selectedGroup?.id}
              aria-label={group.label}
              key={group.id}
            >
              <span class="cortex-category-icon"><CategoryIcon type={group.id} /></span>
              <span class="cortex-category-label">{group.label}</span>
              <span class="cortex-category-short">{group.shortLabel}</span>
            </button>
          ))}
        </nav>

        <div class={`cortex-browser-stage ${selectedSubgroup ? 'has-active-topic' : ''}`}>
          <section
            class={`cortex-topic-browser ${hideTopicsForCompactDrawer ? 'is-covered' : ''}`}
            aria-label={`${selectedGroup?.label || 'Effect'} topics`}
            aria-hidden={hideTopicsForCompactDrawer}
            inert={hideTopicsForCompactDrawer}
          >
            <div class="cortex-topic-list">
              {selectedGroup?.subgroups.map((group) => (
                <button
                  type="button"
                  class={`cortex-topic-option ${group.id === selectedSubcategory ? 'is-selected' : ''}`}
                  style={{ '--effect-color': effectColor(group.effects[0]) }}
                  onClick={(event) => openTopic(group, event)}
                  aria-label={`${group.label}, ${group.effects.length} effects`}
                  aria-expanded={group.id === selectedSubcategory}
                  aria-controls="cortex-effects-drawer"
                  key={group.id}
                >
                  <span class="cortex-topic-name">{group.label}</span>
                  <small class="cortex-topic-count">{group.effects.length}</small>
                  <span class="cortex-row-chevron"><ChevronIcon /></span>
                </button>
              ))}
            </div>
          </section>

          <section
            id="cortex-effects-drawer"
            class={`cortex-effects-drawer ${selectedSubgroup ? 'is-open' : ''}`}
            aria-label={`${selectedSubgroup?.label || 'Topic'} effects`}
            aria-hidden={!selectedSubgroup}
            inert={!selectedSubgroup}
          >
            <header class="cortex-topic-heading">
              <button ref={drawerBackRef} type="button" class="cortex-back-button" onClick={returnToTopics}>
                <ChevronIcon direction="left" />
                <span>Topics</span>
              </button>
              <strong>{selectedSubgroup?.label}</strong>
            </header>
            <div class="cortex-effect-list">
              {selectedSubgroup?.effects.map((name) => (
                <button
                  type="button"
                  class="cortex-effect-option"
                  style={{ '--effect-color': effectColor(name) }}
                  onClick={() => onChoose(name)}
                  aria-label={`Add ${effectLabel(name)}`}
                  key={name}
                >
                  <span class="cortex-effect-icon" aria-hidden="true">{effectGlyph(name)}</span>
                  <span class="cortex-effect-name">{effectLabel(name)}</span>
                  <span class="cortex-row-chevron"><ChevronIcon /></span>
                </button>
              ))}
            </div>
          </section>
        </div>
      </div>
    </Sheet>
  );
}

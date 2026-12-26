import { createPortal } from 'preact/compat';
import { useEffect, useRef, useState } from 'preact/hooks';

let selectSequence = 0;

function normalizeOptions(options) {
  return options.map((option) => Array.isArray(option)
    ? { value: option[0], label: option[1] }
    : option);
}

export function CustomSelect({
  id,
  className = '',
  value,
  options: sourceOptions = [],
  onChange,
  ariaLabel,
  placeholder = 'Choose an option',
  disabled = false,
}) {
  const options = normalizeOptions(sourceOptions);
  const triggerRef = useRef(null);
  const menuRef = useRef(null);
  const generatedId = useRef('');
  const focusIndex = useRef(0);
  const [open, setOpen] = useState(false);
  const [position, setPosition] = useState(null);
  if (!generatedId.current) generatedId.current = `custom-select-${++selectSequence}`;
  const controlId = id || generatedId.current;
  const menuId = `${controlId}-listbox`;
  const selectedIndex = options.findIndex((option) => String(option.value) === String(value));
  const selected = selectedIndex >= 0 ? options[selectedIndex] : null;

  const placeMenu = () => {
    const rect = triggerRef.current?.getBoundingClientRect();
    if (!rect) return;
    const edge = 8;
    const gap = 5;
    const maxHeight = Math.max(120, Math.min(320, window.innerHeight - edge * 2));
    const estimatedHeight = Math.min(maxHeight, Math.max(44, options.length * 46 + 8));
    const roomBelow = window.innerHeight - rect.bottom - edge;
    const roomAbove = rect.top - edge;
    const openAbove = roomBelow < estimatedHeight && roomAbove > roomBelow;
    const width = Math.min(Math.max(rect.width, 150), window.innerWidth - edge * 2);
    const left = Math.max(edge, Math.min(rect.left, window.innerWidth - width - edge));
    const top = openAbove
      ? Math.max(edge, rect.top - Math.min(estimatedHeight, roomAbove) - gap)
      : Math.min(window.innerHeight - edge - estimatedHeight, rect.bottom + gap);
    setPosition({ top, left, width, maxHeight: Math.min(maxHeight, openAbove ? roomAbove : roomBelow) });
  };

  const closeMenu = (restoreFocus = false) => {
    setOpen(false);
    if (restoreFocus) window.requestAnimationFrame(() => triggerRef.current?.focus());
  };

  const chooseOption = (option) => {
    onChange?.(option.value);
    closeMenu(true);
  };

  const toggleMenu = () => {
    if (disabled) return;
    if (open) {
      closeMenu();
      return;
    }
    focusIndex.current = selectedIndex >= 0 ? selectedIndex : 0;
    placeMenu();
    setOpen(true);
  };

  useEffect(() => {
    if (!open) return undefined;
    const handleOutsidePointer = (event) => {
      if (!triggerRef.current?.contains(event.target) && !menuRef.current?.contains(event.target)) closeMenu();
    };
    const reposition = () => placeMenu();
    document.addEventListener('pointerdown', handleOutsidePointer, true);
    window.addEventListener('resize', reposition);
    window.addEventListener('scroll', reposition, true);
    const animation = window.requestAnimationFrame(() => {
      const optionsInMenu = menuRef.current?.querySelectorAll('[role="option"]');
      optionsInMenu?.[focusIndex.current]?.focus();
    });
    return () => {
      document.removeEventListener('pointerdown', handleOutsidePointer, true);
      window.removeEventListener('resize', reposition);
      window.removeEventListener('scroll', reposition, true);
      window.cancelAnimationFrame(animation);
    };
  }, [open]);

  const handleTriggerKeyDown = (event) => {
    if (event.key === 'ArrowDown' || event.key === 'ArrowUp') {
      event.preventDefault();
      if (!open) toggleMenu();
      else menuRef.current?.querySelectorAll('[role="option"]')?.[focusIndex.current]?.focus();
    } else if (event.key === 'Escape' && open) {
      event.preventDefault();
      closeMenu(true);
    }
  };

  const handleMenuKeyDown = (event) => {
    const optionNodes = [...(menuRef.current?.querySelectorAll('[role="option"]') || [])];
    const currentIndex = optionNodes.indexOf(document.activeElement);
    let nextIndex = currentIndex;
    if (event.key === 'ArrowDown') nextIndex = (currentIndex + 1) % optionNodes.length;
    else if (event.key === 'ArrowUp') nextIndex = (currentIndex - 1 + optionNodes.length) % optionNodes.length;
    else if (event.key === 'Home') nextIndex = 0;
    else if (event.key === 'End') nextIndex = optionNodes.length - 1;
    else if (event.key === 'Escape') {
      event.preventDefault();
      closeMenu(true);
      return;
    } else if (event.key === 'Tab') {
      closeMenu();
      return;
    } else if (event.key === 'Enter' || event.key === ' ') {
      event.preventDefault();
      if (currentIndex >= 0) chooseOption(options[currentIndex]);
      return;
    } else return;
    event.preventDefault();
    focusIndex.current = nextIndex;
    optionNodes[nextIndex]?.focus();
  };

  const menu = open && position && createPortal(
    <div
      class="custom-select-menu"
      id={menuId}
      ref={menuRef}
      role="listbox"
      aria-label={ariaLabel || 'Options'}
      style={{ top: `${position.top}px`, left: `${position.left}px`, width: `${position.width}px`, maxHeight: `${position.maxHeight}px` }}
      onKeyDown={handleMenuKeyDown}
    >
      {options.map((option, index) => (
        <div
          class={`custom-select-option${index === selectedIndex ? ' is-selected' : ''}`}
          key={`${String(option.value)}-${index}`}
          id={`${menuId}-option-${index}`}
          role="option"
          aria-selected={index === selectedIndex}
          tabIndex={0}
          onFocus={() => { focusIndex.current = index; }}
          onClick={() => chooseOption(option)}
        >{option.label}</div>
      ))}
    </div>,
    document.body,
  );

  return (
    <div class="custom-select">
      <button
        id={controlId}
        ref={triggerRef}
        type="button"
        class={`custom-select-trigger ${className}`.trim()}
        role="combobox"
        aria-label={ariaLabel}
        aria-haspopup="listbox"
        aria-expanded={open}
        aria-controls={menuId}
        disabled={disabled}
        onClick={toggleMenu}
        onKeyDown={handleTriggerKeyDown}
      >
        <span class="custom-select-value">{selected?.label ?? placeholder}</span>
        <svg class="custom-select-chevron" viewBox="0 0 12 12" aria-hidden="true"><path d="m2 4 4 4 4-4" /></svg>
      </button>
      {menu}
    </div>
  );
}

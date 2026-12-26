import { useEffect, useRef, useState } from 'preact/hooks';

const LETTER_ROWS = ['qwertyuiop', 'asdfghjkl', 'zxcvbnm'];
const SYMBOL_ROWS = ['1234567890', '@#$%&-+()', "?!'\";:/"];
const NUMERIC_ROWS = ['123', '456', '789'];
const TEXT_INPUT_TYPES = new Set(['text', 'search', 'email', 'url', 'tel', 'password', 'number']);

function getTextField(target) {
  if (!(target instanceof Element)) return null;
  const field = target.closest('input, textarea, [contenteditable="true"]');
  if (!field || field.disabled || field.readOnly) return null;
  if (field instanceof HTMLInputElement && !TEXT_INPUT_TYPES.has(field.type)) return null;
  return field;
}

function setFieldValue(field, value) {
  const prototype = field instanceof HTMLTextAreaElement
    ? HTMLTextAreaElement.prototype
    : HTMLInputElement.prototype;
  const setter = Object.getOwnPropertyDescriptor(prototype, 'value')?.set;
  if (setter) setter.call(field, value);
  else field.value = value;
  field.dispatchEvent(new Event('input', { bubbles: true }));
}

function insertIntoField(field, text, remove = false) {
  if (field.isContentEditable) {
    if (remove) document.execCommand('delete');
    else document.execCommand('insertText', false, text);
    return;
  }

  const value = field.value;
  const isNumber = field instanceof HTMLInputElement && field.type === 'number';
  let start = isNumber ? value.length : (field.selectionStart ?? value.length);
  let end = isNumber ? value.length : (field.selectionEnd ?? start);
  let inserted = text;

  if (remove) {
    inserted = '';
    if (start === end && start > 0) {
      start -= 1;
      const code = value.charCodeAt(start);
      if (code >= 0xdc00 && code <= 0xdfff && start > 0) start -= 1;
    }
  } else if (text === '\n' && field instanceof HTMLInputElement) {
    return;
  }

  const nextValue = `${value.slice(0, start)}${inserted}${value.slice(end)}`;
  if (field.maxLength > 0 && nextValue.length > field.maxLength) return;
  setFieldValue(field, nextValue);

  const caret = start + inserted.length;
  if (!isNumber && typeof field.setSelectionRange === 'function') {
    field.focus({ preventScroll: true });
    field.setSelectionRange(caret, caret);
  }
}

function KeyboardKey({ className = '', label, ariaLabel, onPress, wide = false }) {
  return (
    <button
      type="button"
      class={`touch-keyboard-key${wide ? ' is-wide' : ''}${className ? ` ${className}` : ''}`}
      aria-label={ariaLabel || label}
      onPointerDown={(event) => event.preventDefault()}
      onClick={onPress}
    >{label}</button>
  );
}

export function TouchKeyboard() {
  const [field, setField] = useState(null);
  const [shifted, setShifted] = useState(false);
  const [symbols, setSymbols] = useState(false);
  const fieldRef = useRef(null);
  const keyboardRef = useRef(null);

  useEffect(() => {
    const close = (blur = false) => {
      const current = fieldRef.current;
      fieldRef.current = null;
      setField(null);
      setShifted(false);
      setSymbols(false);
      if (blur && current && document.activeElement === current) current.blur();
    };

    const open = (nextField) => {
      if (!nextField || !nextField.isConnected) return;
      if (fieldRef.current === nextField) return;
      fieldRef.current = nextField;
      setField(nextField);
      setShifted(false);
      setSymbols(false);
      window.requestAnimationFrame(() => {
        window.requestAnimationFrame(() => {
          const keyboard = keyboardRef.current;
          const rect = nextField.getBoundingClientRect();
          const keyboardTop = keyboard?.getBoundingClientRect().top ?? window.innerHeight - 220;
          if (rect.bottom > keyboardTop - 8) nextField.scrollIntoView({ block: 'center', behavior: 'smooth' });
        });
      });
    };

    const onFocusIn = (event) => {
      if (keyboardRef.current?.contains(event.target)) return;
      const nextField = getTextField(event.target);
      if (nextField) open(nextField);
      else close();
    };

    const onPointerDown = (event) => {
      if (keyboardRef.current?.contains(event.target)) return;
      const nextField = getTextField(event.target);
      if (nextField) open(nextField);
      else close(true);
    };

    const onKeyDown = (event) => {
      if (event.key === 'Escape' && fieldRef.current) {
        event.preventDefault();
        close(true);
      }
    };

    const onSubmit = (event) => {
      const current = fieldRef.current;
      if (current && event.target instanceof HTMLFormElement && event.target.contains(current)) {
        window.setTimeout(() => {
          if (current !== fieldRef.current) return;
          if (!current.isConnected) close();
        }, 0);
      }
    };

    document.addEventListener('focusin', onFocusIn, true);
    document.addEventListener('pointerdown', onPointerDown, true);
    document.addEventListener('keydown', onKeyDown, true);
    document.addEventListener('submit', onSubmit, true);
    return () => {
      document.removeEventListener('focusin', onFocusIn, true);
      document.removeEventListener('pointerdown', onPointerDown, true);
      document.removeEventListener('keydown', onKeyDown, true);
      document.removeEventListener('submit', onSubmit, true);
    };
  }, []);

  if (!field) return null;

  const numeric = field instanceof HTMLInputElement && field.type === 'number';
  const rows = numeric ? NUMERIC_ROWS : (symbols ? SYMBOL_ROWS : LETTER_ROWS);
  const insert = (text) => {
    insertIntoField(field, shifted && !symbols ? text.toUpperCase() : text);
    if (shifted) setShifted(false);
  };
  const backspace = () => insertIntoField(field, '', true);
  const pressEnter = () => {
    if (field instanceof HTMLTextAreaElement) {
      insert('\n');
      return;
    }
    if (field.form?.requestSubmit) field.form.requestSubmit();
    else field.blur();
  };
  const close = () => {
    const current = fieldRef.current;
    fieldRef.current = null;
    setField(null);
    if (document.activeElement === current) current.blur();
  };

  return (
    <section class="touch-keyboard" ref={keyboardRef} aria-label="On-screen keyboard">
      <div class="touch-keyboard-head">
        <span>CHIMERA · TOUCH KEYBOARD</span>
        <button type="button" class="touch-keyboard-done" onPointerDown={(event) => event.preventDefault()} onClick={close}>DONE</button>
      </div>
      <div class={`touch-keyboard-layout${numeric ? ' is-numeric' : ''}`}>
        {rows.map((row, rowIndex) => (
          <div class={`touch-keyboard-row${rowIndex === 1 && !numeric ? ' is-indented' : ''}${rowIndex === 2 && !numeric ? ' has-modifiers' : ''}`} key={`row-${rowIndex}`}>
            {rowIndex === 2 && !numeric && (
              <KeyboardKey className={`is-function${shifted ? ' is-active' : ''}`} label="⇧" ariaLabel="Shift" onPress={() => setShifted((value) => !value)} />
            )}
            {Array.from(row).map((character, keyIndex) => (
              <KeyboardKey
                key={`${rowIndex}-${keyIndex}`}
                label={shifted && !symbols && !numeric ? character.toUpperCase() : character}
                onPress={() => insert(character)}
              />
            ))}
            {rowIndex === 2 && !numeric && (
              <KeyboardKey className="is-function" label="⌫" ariaLabel="Backspace" onPress={backspace} />
            )}
          </div>
        ))}
        {numeric ? (
          <div class="touch-keyboard-row touch-keyboard-row--bottom is-numeric-bottom">
            <KeyboardKey className="is-function" label="−" onPress={() => insert('-')} />
            <KeyboardKey className="is-space" label="0" onPress={() => insert('0')} />
            <KeyboardKey className="is-function" label="." onPress={() => insert('.')} />
            <KeyboardKey className="is-function" label="⌫" ariaLabel="Backspace" onPress={backspace} />
            <KeyboardKey className="is-enter" label="↵" ariaLabel="Enter" onPress={pressEnter} />
          </div>
        ) : (
          <div class="touch-keyboard-row touch-keyboard-row--bottom">
            <KeyboardKey className="is-function" label={symbols ? 'ABC' : '?123'} onPress={() => { setSymbols((value) => !value); setShifted(false); }} />
            <KeyboardKey className="is-function" label="," onPress={() => insert(',')} />
            <KeyboardKey className="is-space" label="space" ariaLabel="Space" onPress={() => insert(' ')} />
            <KeyboardKey className="is-function" label="." onPress={() => insert('.')} />
            <KeyboardKey className="is-function" label="@" onPress={() => insert('@')} />
            <KeyboardKey className="is-enter" label="↵" ariaLabel="Enter" onPress={pressEnter} />
          </div>
        )}
      </div>
    </section>
  );
}

export function SheetCloseButton({ onClick, label = 'Close panel' }) {
  return (
    <button type="button" class="sheet-close-button" onClick={onClick} aria-label={label} title={label}>
      <svg viewBox="0 0 24 24" aria-hidden="true" focusable="false">
        <path d="m6 6 12 12M18 6 6 18" />
      </svg>
    </button>
  );
}

export function Sheet({ title, eyebrow, onClose, children, className = '', style, actions = null }) {
  const isLeftDrawer = className.includes('cortex-library-sheet') || className.includes('input-route-sheet');
  const isRightDrawer = className.includes('output-route-sheet');
  const isFullScreen = className.includes('settings-sheet') || className.includes('preset-browser')
    || className.includes('tuner-sheet') || className.includes('looper-sheet');
  const layerClass = `sheet-layer${isLeftDrawer ? ' is-left-drawer' : ''}${isRightDrawer ? ' is-right-drawer' : ''}${isFullScreen ? ' is-full-screen' : ''}`;

  return (
    <div class={layerClass} role="presentation">
      <button class="sheet-backdrop" type="button" onClick={onClose} aria-label="Close panel" />
      <section class={`bottom-sheet ${className}`} style={style} role="dialog" aria-modal="true" aria-label={title}>
        <header class="sheet-header">
          <div>{eyebrow && <small>{eyebrow}</small>}<h2>{title}</h2></div>
          {actions && <div class="sheet-header-actions">{actions}</div>}
        </header>
        {children}
      </section>
    </div>
  );
}

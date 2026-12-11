export function Sheet({ title, eyebrow, onClose, children, className = '', style, actions = null }) {
  const layerClass = className.includes('cortex-library-sheet')
    ? 'sheet-layer is-left-drawer'
    : `sheet-layer${className.includes('settings-sheet') || className.includes('preset-browser') || className.includes('tuner-sheet') || className.includes('looper-sheet') ? ' is-full-screen' : ''}`;

  return (
    <div class={layerClass} role="presentation">
      <button class="sheet-backdrop" type="button" onClick={onClose} aria-label="Close panel" />
      <section class={`bottom-sheet ${className}`} style={style} role="dialog" aria-modal="true" aria-label={title}>
        <header class="sheet-header">
          <div><small>{eyebrow}</small><h2>{title}</h2></div>
          {actions && <div class="sheet-header-actions">{actions}</div>}
        </header>
        {children}
      </section>
    </div>
  );
}

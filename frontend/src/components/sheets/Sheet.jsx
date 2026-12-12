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

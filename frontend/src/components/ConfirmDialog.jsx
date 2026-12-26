import { createContext } from 'preact';
import { useCallback, useContext, useEffect, useRef, useState } from 'preact/hooks';

const ConfirmContext = createContext(() => Promise.resolve(false));

export function useConfirmDialog() {
  return useContext(ConfirmContext);
}

function ConfirmDialog({ request, onResolve }) {
  const dialogRef = useRef(null);
  const cancelRef = useRef(null);

  useEffect(() => {
    if (!request) return undefined;
    cancelRef.current?.focus();
    const handleKeyDown = (event) => {
      if (event.key === 'Escape') {
        event.preventDefault();
        onResolve(false);
      } else if (event.key === 'Tab') {
        const buttons = [...(dialogRef.current?.querySelectorAll('button:not(:disabled)') || [])];
        if (!buttons.length) return;
        const first = buttons[0];
        const last = buttons[buttons.length - 1];
        if (event.shiftKey && document.activeElement === first) {
          event.preventDefault();
          last.focus();
        } else if (!event.shiftKey && document.activeElement === last) {
          event.preventDefault();
          first.focus();
        }
      }
    };
    document.addEventListener('keydown', handleKeyDown);
    return () => document.removeEventListener('keydown', handleKeyDown);
  }, [request, onResolve]);

  if (!request) return null;
  const { title, message, confirmLabel, cancelLabel, tone } = request.options;
  const dialogId = `confirm-dialog-${request.id}`;

  return (
    <div class="confirm-layer" onClick={(event) => {
      if (event.target === event.currentTarget) onResolve(false);
    }}>
      <section
        class={`confirm-dialog ${tone === 'danger' ? 'is-danger' : ''}`}
        ref={dialogRef}
        role="alertdialog"
        aria-modal="true"
        aria-labelledby={`${dialogId}-title`}
        aria-describedby={`${dialogId}-message`}
      >
        <span class="confirm-dialog-mark" aria-hidden="true">?</span>
        <div class="confirm-dialog-copy">
          <h2 id={`${dialogId}-title`}>{title || 'Are you sure?'}</h2>
          <p id={`${dialogId}-message`}>{message}</p>
        </div>
        <div class="confirm-dialog-actions">
          <button type="button" class="confirm-cancel" ref={cancelRef} onClick={() => onResolve(false)}>
            {cancelLabel || 'Cancel'}
          </button>
          <button type="button" class="confirm-accept" onClick={() => onResolve(true)}>
            {confirmLabel || 'Continue'}
          </button>
        </div>
      </section>
    </div>
  );
}

export function ConfirmDialogProvider({ children }) {
  const [activeRequest, setActiveRequest] = useState(null);
  const activeRef = useRef(null);
  const queueRef = useRef([]);
  const sequenceRef = useRef(0);

  const confirm = useCallback((options) => new Promise((resolve) => {
    const request = {
      id: ++sequenceRef.current,
      options: typeof options === 'string' ? { message: options } : options,
      restoreFocus: document.activeElement,
      resolve,
    };
    if (activeRef.current) {
      queueRef.current.push(request);
      return;
    }
    activeRef.current = request;
    setActiveRequest(request);
  }), []);

  const resolveActive = useCallback((accepted) => {
    const request = activeRef.current;
    if (!request) return;
    request.resolve(accepted);
    const nextRequest = queueRef.current.shift() || null;
    activeRef.current = nextRequest;
    setActiveRequest(nextRequest);
    if (!nextRequest && request.restoreFocus?.isConnected) {
      window.requestAnimationFrame(() => request.restoreFocus.focus?.());
    }
  }, []);

  useEffect(() => () => {
    activeRef.current?.resolve(false);
    queueRef.current.forEach((request) => request.resolve(false));
  }, []);

  return (
    <ConfirmContext.Provider value={confirm}>
      {children}
      <ConfirmDialog request={activeRequest} onResolve={resolveActive} />
    </ConfirmContext.Provider>
  );
}

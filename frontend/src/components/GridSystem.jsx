import { useEffect, useLayoutEffect, useRef, useState } from 'preact/hooks';
import { Lane } from './Lane.jsx';

function position(element) {
  return { lane: Number(element.dataset.lane), slot: Number(element.dataset.slot) };
}

function cablePath(x1, y1, x2, y2) {
  const laneGapY = (y1 + y2) / 2;
  return `M ${x1} ${y1} V ${laneGapY} H ${x2} V ${y2}`;
}

function connectionTargetAtPoint(x, y) {
  const element = document.elementFromPoint(x, y);
  const directTarget = element?.closest('[data-connection-target-lane]');
  if (directTarget) return directTarget;
  const effect = element?.closest('.effect-node');
  return effect?.closest('.effect-position')?.querySelector('[data-connection-target-lane]') || null;
}

export function GridSystem({ lanes, metadata, telemetry, onOpenEffect, quickEdit, selection, footswitches, onQuickEdit, onQuickBypass, onQuickRemove, onFootswitchLearn, onFootswitchUnassign, onAdd, onRoute, onMove, onConnectEffect, onDisconnectEffect }) {
  const rootRef = useRef(null);
  const overlayRef = useRef(null);
  const dragRef = useRef(null);
  const overRef = useRef(null);
  const connectionOverRef = useRef(null);
  const suppressClickUntil = useRef(0);
  const positionsRef = useRef(new Map());
  const [splitWires, setSplitWires] = useState({ width: 1, height: 1, paths: [] });
  const [connectionPreview, setConnectionPreview] = useState(null);

  useLayoutEffect(() => {
    const root = rootRef.current;
    if (!root) return;

    const current = new Map();
    root.querySelectorAll('.effect-node-wrap[data-effect-name]').forEach((node) => {
      const name = node.dataset.effectName;
      const entries = current.get(name) || [];
      entries.push({ node, rect: node.getBoundingClientRect() });
      current.set(name, entries);
    });

    current.forEach((entries, name) => {
      const previous = [...(positionsRef.current.get(name) || [])];
      entries.forEach(({ node, rect }) => {
        if (!previous.length) return;
        let matchIndex = 0;
        let matchDistance = Infinity;
        previous.forEach((oldRect, index) => {
          const distance = Math.hypot(rect.left - oldRect.left, rect.top - oldRect.top);
          if (distance < matchDistance) {
            matchDistance = distance;
            matchIndex = index;
          }
        });
        const [oldRect] = previous.splice(matchIndex, 1);
        const deltaX = oldRect.left - rect.left;
        const deltaY = oldRect.top - rect.top;
        if (Math.abs(deltaX) < 1 && Math.abs(deltaY) < 1) return;
        node.animate(
          [
            { transform: `translate(${deltaX}px, ${deltaY}px)`, opacity: 0.78 },
            { transform: 'translate(0, 0)', opacity: 1 },
          ],
          { duration: 420, easing: 'cubic-bezier(.22, .75, .2, 1)' },
        );
      });
    });

    positionsRef.current = new Map(
      [...current].map(([name, entries]) => [name, entries.map(({ rect }) => rect)]),
    );
  }, [lanes]);

  useLayoutEffect(() => {
    const root = rootRef.current;
    const overlay = overlayRef.current;
    if (!root || !overlay) return;

    const updateWires = () => {
      const bounds = overlay.getBoundingClientRect();
      const paths = [];
      lanes.forEach((lane) => {
        lane.effects.forEach((effect) => {
          if (!Number.isInteger(effect.input_from_lane) || !Number.isInteger(effect.input_from_slot)
            || effect.input_from_lane < 0 || effect.input_from_slot < 0) return;
          const source = root.querySelector(`[data-connection-source-lane="${effect.input_from_lane}"][data-connection-source-slot="${effect.input_from_slot}"]`);
          const target = root.querySelector(`[data-connection-target-lane="${lane.lane}"][data-connection-target-slot="${effect.slot}"]`);
          if (!source || !target) return;
          const sourceRect = source.getBoundingClientRect();
          const targetRect = target.getBoundingClientRect();
          const x1 = sourceRect.right - bounds.left;
          const y1 = sourceRect.top + sourceRect.height / 2 - bounds.top;
          const x2 = targetRect.left - bounds.left;
          const y2 = targetRect.top + targetRect.height / 2 - bounds.top;
          paths.push({ id: `link-${effect.input_from_lane}-${effect.input_from_slot}-${lane.lane}-${effect.slot}`, d: cablePath(x1, y1, x2, y2), explicit: true });
        });
        if (lane.lane % 2 !== 0 || lane.split_slot < 0) return;
        const branch = lanes[lane.lane + 1];
        const laneRow = root.querySelector(`.lane-row[data-lane-index="${lane.lane}"]`);
        const branchRow = root.querySelector(`.lane-row[data-lane-index="${lane.lane + 1}"]`);
        const source = lane.split_slot > 0
          ? root.querySelector(`[data-connection-source-lane="${lane.lane}"][data-connection-source-slot="${lane.split_slot - 1}"]`)
          : laneRow?.querySelector('.endpoint-input');
        const target = branch?.effects?.length
          ? root.querySelector(`[data-connection-target-lane="${lane.lane + 1}"][data-connection-target-slot="0"]`)
          : branchRow?.querySelector('.endpoint-input');
        if (!source || !target) return;

        const sourceRect = source.getBoundingClientRect();
        const targetRect = target.getBoundingClientRect();
        const x1 = sourceRect.right - bounds.left;
        const y1 = sourceRect.top + sourceRect.height / 2 - bounds.top;
        const x2 = branch?.effects?.length
          ? targetRect.left + targetRect.width / 2 - bounds.left
          : targetRect.right - bounds.left;
        const y2 = targetRect.top + targetRect.height / 2 - bounds.top;
        paths.push({ id: `split-${lane.lane}`, d: cablePath(x1, y1, x2, y2) });
      });

      setSplitWires({ width: Math.max(1, root.clientWidth), height: Math.max(1, root.scrollHeight), paths });
    };
    let frame = 0;
    const scheduleUpdate = () => {
      window.cancelAnimationFrame(frame);
      frame = window.requestAnimationFrame(updateWires);
    };

    updateWires();
    root.addEventListener('scroll', scheduleUpdate, { passive: true });
    const chainScrolls = [...root.querySelectorAll('.chain-scroll')];
    chainScrolls.forEach((element) => element.addEventListener('scroll', scheduleUpdate, { passive: true }));
    window.addEventListener('resize', scheduleUpdate);
    return () => {
      window.cancelAnimationFrame(frame);
      root.removeEventListener('scroll', scheduleUpdate);
      chainScrolls.forEach((element) => element.removeEventListener('scroll', scheduleUpdate));
      window.removeEventListener('resize', scheduleUpdate);
    };
  }, [lanes]);

  useEffect(() => {
    const root = rootRef.current;
    if (!root) return;

    const clearOver = () => {
      overRef.current?.classList.remove('is-drop-target');
      overRef.current = null;
    };
    const markOver = (zone) => {
      if (!zone || overRef.current === zone) return;
      clearOver();
      overRef.current = zone;
      zone.classList.add('is-drop-target');
    };
    const clearConnectionOver = () => {
      connectionOverRef.current?.classList.remove('is-connection-target', 'is-invalid-connection-target');
      connectionOverRef.current = null;
    };
    const markConnectionOver = (target, valid) => {
      if (target === connectionOverRef.current) return;
      clearConnectionOver();
      connectionOverRef.current = target;
      target?.classList.add(valid ? 'is-connection-target' : 'is-invalid-connection-target');
    };
    const clearConnectionTargets = () => {
      clearConnectionOver();
      root.querySelectorAll('[data-connection-target-lane]').forEach((target) => {
        target.classList.remove('is-connectable');
      });
    };
    const sourcePoint = (lane, slot) => {
      const port = root.querySelector(`[data-connection-source-lane="${lane}"][data-connection-source-slot="${slot}"]`);
      const bounds = overlayRef.current?.getBoundingClientRect();
      if (!port || !bounds) return null;
      const rect = port.getBoundingClientRect();
      return { x: rect.right - bounds.left, y: rect.top + rect.height / 2 - bounds.top };
    };
    const isForwardTarget = (source, target) => {
      const targetLane = Number(target?.dataset.connectionTargetLane);
      const targetSlot = Number(target?.dataset.connectionTargetSlot);
      return Number.isInteger(targetLane) && Number.isInteger(targetSlot)
        && (source?.lane < targetLane || (source?.lane === targetLane && source?.slot < targetSlot));
    };
    const showForwardTargets = (source) => {
      root.querySelectorAll('[data-connection-target-lane]').forEach((target) => {
        if (isForwardTarget(source, target)) target.classList.add('is-connectable');
      });
    };
    const finishMove = (from, target) => {
      if (!from || !target) return;
      let slot = target.slot;
      if (from.lane === target.lane) {
        if (slot === from.slot || slot === from.slot + 1) return;
        if (slot > from.slot) slot -= 1;
      }
      onMove(from.lane, from.slot, target.lane, slot);
    };

    const onDragStart = (event) => {
      const node = event.target.closest('.effect-node');
      if (!node) return;
      if (event.target.closest('.effect-quick-action')) return;
      const source = position(node);
      const anchor = sourcePoint(source.lane, source.slot);
      dragRef.current = { type: 'effect', source, node, desktop: true, startX: anchor?.x, startY: anchor?.y };
      node.classList.add('is-dragging');
      event.dataTransfer.effectAllowed = 'all';
      event.dataTransfer.setData('text/plain', `${node.dataset.lane}:${node.dataset.slot}`);
      showForwardTargets(source);
    };
    const onDragOver = (event) => {
      const drag = dragRef.current;
      const target = connectionTargetAtPoint(event.clientX, event.clientY);
      if (isForwardTarget(drag?.source, target)) {
        event.preventDefault();
        event.dataTransfer.dropEffect = 'link';
        clearOver();
        markConnectionOver(target, true);
        const bounds = overlayRef.current?.getBoundingClientRect();
        if (bounds && Number.isFinite(drag.startX) && Number.isFinite(drag.startY)) {
          setConnectionPreview({
            d: cablePath(drag.startX, drag.startY, event.clientX - bounds.left, event.clientY - bounds.top),
            valid: true,
          });
        }
        return;
      }
      clearConnectionOver();
      setConnectionPreview(null);
      const zone = event.target.closest('.drop-zone');
      if (!zone) return;
      event.preventDefault();
      markOver(zone);
    };
    const onDrop = (event) => {
      const drag = dragRef.current;
      const target = connectionTargetAtPoint(event.clientX, event.clientY);
      if (isForwardTarget(drag?.source, target)) {
        event.preventDefault();
        onConnectEffect(drag.source.lane, drag.source.slot, Number(target.dataset.connectionTargetLane), Number(target.dataset.connectionTargetSlot));
        drag.node?.classList.remove('is-dragging', 'is-connecting');
        dragRef.current = null;
        clearOver();
        clearConnectionTargets();
        setConnectionPreview(null);
        return;
      }
      const zone = event.target.closest('.drop-zone');
      if (!zone) return;
      event.preventDefault();
      finishMove(drag?.source, position(zone));
      clearOver();
    };
    const onDragEnd = () => {
      dragRef.current?.node?.classList.remove('is-dragging', 'is-connecting');
      dragRef.current = null;
      clearOver();
      clearConnectionTargets();
      setConnectionPreview(null);
    };
    const onPointerDown = (event) => {
      const outputPort = event.target.closest('[data-connection-source-lane]');
      if (outputPort) {
        const sourceLane = Number(outputPort.dataset.connectionSourceLane);
        const sourceSlot = Number(outputPort.dataset.connectionSourceSlot);
        const portRect = outputPort.getBoundingClientRect();
        const overlayRect = overlayRef.current?.getBoundingClientRect();
        if (!overlayRect || !Number.isInteger(sourceSlot)) return;
        dragRef.current = {
          type: 'connection',
          id: event.pointerId,
          sourceLane,
          sourceSlot,
          element: outputPort,
          x: event.clientX,
          y: event.clientY,
          startX: portRect.right - overlayRect.left,
          startY: portRect.top + portRect.height / 2 - overlayRect.top,
          dragging: false,
        };
        outputPort.setPointerCapture(event.pointerId);
        event.preventDefault();
        showForwardTargets({ lane: sourceLane, slot: sourceSlot });
        return;
      }
      if (event.pointerType === 'mouse') return;
      const node = event.target.closest('.effect-node');
      if (!node) return;
      if (event.target.closest('.effect-quick-action')) return;
      const source = position(node);
      const anchor = sourcePoint(source.lane, source.slot);
      dragRef.current = {
        type: 'effect',
        id: event.pointerId,
        node,
        source,
        x: event.clientX,
        y: event.clientY,
        dragging: false,
        wasDraggable: node.draggable,
        startX: anchor?.x,
        startY: anchor?.y,
        connecting: false,
      };
      node.draggable = false;
      node.setPointerCapture(event.pointerId);
      showForwardTargets(source);
    };
    const onPointerMove = (event) => {
      const drag = dragRef.current;
      if (!drag || drag.desktop || drag.id !== event.pointerId) return;
      if (drag.type === 'connection') {
        if (!drag.dragging && Math.hypot(event.clientX - drag.x, event.clientY - drag.y) > 8) {
          drag.dragging = true;
          drag.element.classList.add('is-connecting');
        }
        if (!drag.dragging) return;
        event.preventDefault();
        const target = connectionTargetAtPoint(event.clientX, event.clientY);
        if (target !== connectionOverRef.current) {
          clearConnectionOver();
          connectionOverRef.current = target;
          if (target) {
            const isValid = isForwardTarget({ lane: drag.sourceLane, slot: drag.sourceSlot }, target);
            target.classList.add(isValid ? 'is-connection-target' : 'is-invalid-connection-target');
          }
        }
        const overlayRect = overlayRef.current?.getBoundingClientRect();
        if (overlayRect) {
          const isValid = isForwardTarget({ lane: drag.sourceLane, slot: drag.sourceSlot }, target);
          setConnectionPreview({
            d: cablePath(
              drag.startX,
              drag.startY,
              event.clientX - overlayRect.left,
              event.clientY - overlayRect.top,
            ),
            valid: Boolean(isValid),
          });
        }
        return;
      }
      if (!drag.dragging && Math.hypot(event.clientX - drag.x, event.clientY - drag.y) > 12) {
        drag.dragging = true;
      }
      if (!drag.dragging) return;
      event.preventDefault();
      const target = connectionTargetAtPoint(event.clientX, event.clientY);
      if (isForwardTarget(drag.source, target)) {
        drag.connecting = true;
        drag.node.classList.remove('is-dragging');
        drag.node.classList.add('is-connecting');
        clearOver();
        markConnectionOver(target, true);
        const bounds = overlayRef.current?.getBoundingClientRect();
        if (bounds && Number.isFinite(drag.startX) && Number.isFinite(drag.startY)) {
          setConnectionPreview({
            d: cablePath(drag.startX, drag.startY, event.clientX - bounds.left, event.clientY - bounds.top),
            valid: true,
          });
        }
        return;
      }
      drag.connecting = false;
      drag.node.classList.remove('is-connecting');
      drag.node.classList.add('is-dragging');
      clearConnectionOver();
      setConnectionPreview(null);
      markOver(document.elementFromPoint(event.clientX, event.clientY)?.closest('.drop-zone'));
    };
    const onPointerUp = (event) => {
      const drag = dragRef.current;
      if (!drag || drag.desktop || drag.id !== event.pointerId) return;
      if (drag.type === 'connection') {
        const target = connectionTargetAtPoint(event.clientX, event.clientY) || connectionOverRef.current;
        if (drag.dragging) {
          if (event.type !== 'pointercancel' && isForwardTarget({ lane: drag.sourceLane, slot: drag.sourceSlot }, target)) {
            onConnectEffect(drag.sourceLane, drag.sourceSlot, Number(target.dataset.connectionTargetLane), Number(target.dataset.connectionTargetSlot));
          }
          suppressClickUntil.current = performance.now() + 400;
          event.preventDefault();
        }
        drag.element.classList.remove('is-connecting');
        dragRef.current = null;
        clearConnectionTargets();
        setConnectionPreview(null);
        return;
      }
      if (drag.dragging) {
        const target = connectionTargetAtPoint(event.clientX, event.clientY) || connectionOverRef.current;
        if (event.type !== 'pointercancel' && isForwardTarget(drag.source, target)) {
          onConnectEffect(
            drag.source.lane,
            drag.source.slot,
            Number(target.dataset.connectionTargetLane),
            Number(target.dataset.connectionTargetSlot),
          );
        } else if (overRef.current) {
          finishMove(drag.source, position(overRef.current));
        }
        suppressClickUntil.current = performance.now() + 400;
        event.preventDefault();
      }
      drag.node.classList.remove('is-dragging', 'is-connecting');
      drag.node.draggable = drag.wasDraggable;
      dragRef.current = null;
      clearOver();
      clearConnectionTargets();
      setConnectionPreview(null);
    };
    const onClickCapture = (event) => {
      if (performance.now() < suppressClickUntil.current) {
        event.preventDefault();
        event.stopPropagation();
      }
    };

    root.addEventListener('dragstart', onDragStart);
    root.addEventListener('dragover', onDragOver);
    root.addEventListener('drop', onDrop);
    root.addEventListener('dragend', onDragEnd);
    root.addEventListener('pointerdown', onPointerDown);
    root.addEventListener('pointermove', onPointerMove, { passive: false });
    root.addEventListener('pointerup', onPointerUp);
    root.addEventListener('pointercancel', onPointerUp);
    root.addEventListener('click', onClickCapture, true);
    return () => {
      root.removeEventListener('dragstart', onDragStart);
      root.removeEventListener('dragover', onDragOver);
      root.removeEventListener('drop', onDrop);
      root.removeEventListener('dragend', onDragEnd);
      root.removeEventListener('pointerdown', onPointerDown);
      root.removeEventListener('pointermove', onPointerMove);
      root.removeEventListener('pointerup', onPointerUp);
      root.removeEventListener('pointercancel', onPointerUp);
      root.removeEventListener('click', onClickCapture, true);
    };
  }, [onConnectEffect, onMove]);

  const laneProps = {
    metadata,
    telemetry,
    onOpenEffect,
    quickEdit,
    selection,
    footswitches,
    onQuickEdit,
    onQuickBypass,
    onQuickRemove,
    onFootswitchLearn,
    onFootswitchUnassign,
    onAdd,
    onRoute,
    onDisconnectEffect,
  };

  return (
    <main class="grid-system" ref={rootRef}>
      <svg
        ref={overlayRef}
        class="connection-overlay"
        width={splitWires.width}
        height={splitWires.height}
        viewBox={`0 0 ${splitWires.width} ${splitWires.height}`}
        aria-hidden="true"
      >
        {splitWires.paths.map(({ id, d, explicit }) => <path class={`connection-wire ${explicit ? 'is-explicit' : ''}`} d={d} key={id} />)}
        {connectionPreview && (
          <path class={`connection-wire is-preview ${connectionPreview.valid ? '' : 'is-invalid'}`} d={connectionPreview.d} />
        )}
      </svg>
      {lanes.map((lane) => {
        const branchFrom = lane.lane % 2 === 1 && lanes[lane.lane - 1]?.split_slot >= 0
          ? lane.lane - 1
          : -1;
        return <Lane key={lane.lane} lane={lane} branchFrom={branchFrom} {...laneProps} />;
      })}
    </main>
  );
}

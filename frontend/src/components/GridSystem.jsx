import { useEffect, useLayoutEffect, useRef, useState } from 'preact/hooks';
import { Lane } from './Lane.jsx';

function position(element) {
  return { lane: Number(element.dataset.lane), slot: Number(element.dataset.slot) };
}

function cablePath(x1, y1, x2, y2) {
  const laneGapY = (y1 + y2) / 2;
  return `M ${x1} ${y1} V ${laneGapY} H ${x2} V ${y2}`;
}

function laneBoundaryY(laneIndex, root, overlayBounds) {
  const lane = root.querySelector(`.lane-row[data-lane-index="${laneIndex}"]`);
  const nextLane = root.querySelector(`.lane-row[data-lane-index="${laneIndex + 1}"]`);
  if (!lane || !nextLane) return null;
  const laneRect = lane.getBoundingClientRect();
  const nextRect = nextLane.getBoundingClientRect();
  return ((laneRect.bottom + nextRect.top) / 2) - overlayBounds.top;
}

function laneCrossingX(laneIndex, preferredX, root, overlayBounds) {
  const lane = root.querySelector(`.lane-row[data-lane-index="${laneIndex}"]`);
  const chain = lane?.querySelector('.chain-scroll');
  if (!chain) return preferredX;

  const chainRect = chain.getBoundingClientRect();
  const left = Math.max(chainRect.left, overlayBounds.left) - overlayBounds.left + 5;
  const right = Math.min(chainRect.right, overlayBounds.right) - overlayBounds.left - 5;
  if (right <= left) return preferredX;

  const obstacles = [...lane.querySelectorAll('.effect-node-wrap')]
    .map((node) => node.getBoundingClientRect())
    .filter((rect) => rect.right > overlayBounds.left && rect.left < overlayBounds.right)
    .map((rect) => ({
      left: Math.max(left, rect.left - overlayBounds.left - 5),
      right: Math.min(right, rect.right - overlayBounds.left + 5),
    }))
    .sort((a, b) => a.left - b.left);

  const gaps = [];
  let cursor = left;
  obstacles.forEach((obstacle) => {
    if (obstacle.left - cursor >= 6) gaps.push({ left: cursor, right: obstacle.left });
    cursor = Math.max(cursor, obstacle.right);
  });
  if (right - cursor >= 6) gaps.push({ left: cursor, right });
  if (!gaps.length) return Math.max(left, Math.min(right, preferredX));

  return gaps
    .map((gap) => Math.max(gap.left + 2, Math.min(gap.right - 2, preferredX)))
    .reduce((best, candidate) => Math.abs(candidate - preferredX) < Math.abs(best - preferredX)
      ? candidate
      : best);
}

function routedCablePath(source, target, sourceLane, targetLane, root, overlayBounds) {
  if (!Number.isInteger(sourceLane) || !Number.isInteger(targetLane) || targetLane <= sourceLane) {
    return cablePath(source.x, source.y, target.x, target.y);
  }

  let path = `M ${source.x} ${source.y}`;
  let crossingX = source.x;
  for (let laneIndex = sourceLane; laneIndex < targetLane; laneIndex += 1) {
    const boundaryY = laneBoundaryY(laneIndex, root, overlayBounds);
    if (boundaryY === null) return cablePath(source.x, source.y, target.x, target.y);
    path += ` V ${boundaryY}`;
    const nextLane = laneIndex + 1;
    crossingX = nextLane === targetLane
      ? target.x
      : laneCrossingX(nextLane, crossingX, root, overlayBounds);
    path += ` H ${crossingX}`;
    if (nextLane < targetLane) {
      const nextBoundaryY = laneBoundaryY(nextLane, root, overlayBounds);
      if (nextBoundaryY === null) return cablePath(source.x, source.y, target.x, target.y);
      path += ` V ${nextBoundaryY}`;
    }
  }
  return `${path} V ${target.y}`;
}

function centerInOverlay(element, overlayBounds) {
  const rect = element.getBoundingClientRect();
  return {
    x: rect.left + rect.width / 2 - overlayBounds.left,
    y: rect.top + rect.height / 2 - overlayBounds.top,
  };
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
          const sourcePoint = centerInOverlay(source, bounds);
          const targetPoint = centerInOverlay(target, bounds);
          paths.push({
            id: `link-${effect.input_from_lane}-${effect.input_from_slot}-${lane.lane}-${effect.slot}`,
            d: routedCablePath(
              sourcePoint,
              targetPoint,
              effect.input_from_lane,
              lane.lane,
              root,
              bounds,
            ),
            explicit: true,
          });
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

        const sourcePoint = centerInOverlay(source, bounds);
        const targetRect = target.getBoundingClientRect();
        const targetPoint = centerInOverlay(target, bounds);
        const x2 = branch?.effects?.length
          ? targetPoint.x
          : targetRect.right - bounds.left;
        paths.push({
          id: `split-${lane.lane}`,
          d: routedCablePath(
            sourcePoint,
            { x: x2, y: targetPoint.y },
            lane.lane,
            lane.lane + 1,
            root,
            bounds,
          ),
        });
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
      return centerInOverlay(port, bounds);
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
          const targetLane = Number(target.dataset.connectionTargetLane);
          const targetPoint = centerInOverlay(target, bounds);
          setConnectionPreview({
            d: routedCablePath(
              { x: drag.startX, y: drag.startY },
              targetPoint,
              drag.source.lane,
              targetLane,
              root,
              bounds,
            ),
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
        const overlayRect = overlayRef.current?.getBoundingClientRect();
        if (!overlayRect || !Number.isInteger(sourceSlot)) return;
        const start = centerInOverlay(outputPort, overlayRect);
        dragRef.current = {
          type: 'connection',
          id: event.pointerId,
          sourceLane,
          sourceSlot,
          element: outputPort,
          x: event.clientX,
          y: event.clientY,
          startX: start.x,
          startY: start.y,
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
          const targetLane = Number(target?.dataset.connectionTargetLane);
          const targetPoint = isValid
            ? centerInOverlay(target, overlayRect)
            : { x: event.clientX - overlayRect.left, y: event.clientY - overlayRect.top };
          setConnectionPreview({
            d: isValid
              ? routedCablePath(
                { x: drag.startX, y: drag.startY },
                targetPoint,
                drag.sourceLane,
                targetLane,
                root,
                overlayRect,
              )
              : cablePath(
                drag.startX,
                drag.startY,
                targetPoint.x,
                targetPoint.y,
              ),
            valid: Boolean(isValid),
          });
        }
        return;
      }
      if (drag.type === 'effect' && !drag.dragging) {
        const deltaX = event.clientX - drag.x;
        const deltaY = event.clientY - drag.y;
        if (Math.abs(deltaY) > 8 && Math.abs(deltaY) > Math.abs(deltaX) * 1.15) {
          drag.type = 'scroll';
          drag.lastY = event.clientY;
          drag.node.classList.remove('is-dragging', 'is-connecting');
          clearOver();
          clearConnectionTargets();
          setConnectionPreview(null);
          root.scrollTop -= deltaY;
          event.preventDefault();
          return;
        }
      }
      if (drag.type === 'scroll') {
        root.scrollTop -= event.clientY - drag.lastY;
        drag.lastY = event.clientY;
        event.preventDefault();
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
          const targetLane = Number(target.dataset.connectionTargetLane);
          const targetPoint = centerInOverlay(target, bounds);
          setConnectionPreview({
            d: routedCablePath(
              { x: drag.startX, y: drag.startY },
              targetPoint,
              drag.source.lane,
              targetLane,
              root,
              bounds,
            ),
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
      if (drag.type === 'scroll') {
        drag.node.draggable = drag.wasDraggable;
        suppressClickUntil.current = performance.now() + 400;
        event.preventDefault();
        dragRef.current = null;
        clearOver();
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

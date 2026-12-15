const REQUEST_TIMEOUT_MS = 1500;
const HTTP_REQUEST_TIMEOUT_MS = 1500;
const HTTP_LARGE_READ_TIMEOUT_MS = 9000;
const HEALTH_REQUEST_TIMEOUT_MS = 700;
const HTTP_READ_ATTEMPTS = 1;
const HTTP_COMMANDS = new Set(['info', 'status', 'cpu_usage', 'expression values']);

function isAbortError(problem) {
  return problem?.name === 'AbortError' || /signal.*aborted|aborted/i.test(problem?.message || '');
}

function requestTimeoutMs(command) {
  return command.startsWith('status') || command === 'info' || command.startsWith('effect ')
    ? HTTP_LARGE_READ_TIMEOUT_MS
    : HTTP_REQUEST_TIMEOUT_MS;
}

async function bridgeHealth() {
  const controller = new AbortController();
  const timer = window.setTimeout(() => controller.abort(), HEALTH_REQUEST_TIMEOUT_MS);
  try {
    const request = await fetch('/health', { cache: 'no-store', signal: controller.signal });
    if (!request.ok) throw new Error(`Bridge health HTTP ${request.status}`);
    return request.json();
  } catch (problem) {
    if (isAbortError(problem)) throw new Error('Bridge health timeout');
    throw problem;
  } finally {
    window.clearTimeout(timer);
  }
}

export class CommandManager {
  constructor(onConnection = () => {}) {
    this.onConnection = onConnection;
    this.socket = null;
    this.pending = null;
    this.connectionPromise = null;
    this.reconnectTimer = null;
    this.reconnectDelayMs = 500;
    this.queue = Promise.resolve();
    this.active = false;
    this.eventListeners = new Set();
  }

  openEventSocket() {
    if (this.socket && this.socket.readyState === 1) return Promise.resolve(true);
    if (this.socket && this.socket.readyState === 0 && this.connectionPromise) return this.connectionPromise;
    if (!('WebSocket' in window)) return Promise.resolve(false);
    const socket = new WebSocket(`${location.protocol === 'https:' ? 'wss' : 'ws'}://${location.hostname}:81/ws`);
    this.socket = socket;
    let connectionPromise;
    connectionPromise = new Promise((resolve) => {
      let settled = false;
      const finish = (value) => {
        if (settled) return;
        settled = true;
        clearTimeout(timer);
        if (this.connectionPromise === connectionPromise) this.connectionPromise = null;
        resolve(value);
      };
      const timer = setTimeout(() => {
        finish(false);
        socket.close();
      }, 1500);

      socket.onopen = () => {
        if (this.socket !== socket) {
          socket.close();
          finish(false);
          return;
        }
        clearTimeout(this.reconnectTimer);
        this.reconnectTimer = null;
        this.reconnectDelayMs = 500;
        this.onConnection('websocket');
        finish(true);
      };
      socket.onmessage = (event) => {
        const message = String(event.data).trim();
        if (message.startsWith('EVENT ')) {
          const fields = message.split(/\s+/);
          let bridgeEvent = { type: 'unknown', raw: message };
          if (fields[1] === 'slot_changed' && fields.length === 5) {
            bridgeEvent = {
              type: fields[1],
              lane: Number(fields[2]),
              slot: Number(fields[3]),
              enabled: fields[4] === '1',
            };
          } else if (fields[1] === 'effect_param_changed' && fields.length === 6) {
            bridgeEvent = {
              type: fields[1],
              lane: Number(fields[2]),
              slot: Number(fields[3]),
              parameter: fields[4],
              value: Number(fields[5]),
            };
          } else if ((fields[1] === 'footswitch_action_assigned'
            || fields[1] === 'footswitch_action_unassigned') && fields.length >= 5) {
            bridgeEvent = fields[3] === 'looper_command'
              ? {
                type: fields[1],
                button: Number(fields[2]),
                typeName: fields[3],
                track: Number(fields[4]),
              }
              : fields[3] === 'patch_select'
                ? {
                  type: fields[1],
                  button: Number(fields[2]),
                  typeName: fields[3],
                  patchKey: fields[4],
                  mask: fields[5],
                }
              : {
                type: fields[1],
                button: Number(fields[2]),
                typeName: fields[3],
                lane: Number(fields[4]),
                slot: Number(fields[5]),
                parameter: fields[6] || '',
              };
          } else if ((fields[1] === 'footswitch_assigned' || fields[1] === 'footswitch_unassigned')
            && fields.length === 5) {
            bridgeEvent = {
              type: fields[1],
              button: Number(fields[2]),
              lane: Number(fields[3]),
              slot: Number(fields[4]),
            };
          } else if (fields[1] === 'footswitch_learn_started' && fields.length === 4) {
            bridgeEvent = {
              type: fields[1],
              lane: Number(fields[2]),
              slot: Number(fields[3]),
            };
          } else if (fields[1] === 'footswitch_action_learn_started' && fields.length >= 4) {
            bridgeEvent = fields[2] === 'looper_command'
              ? { type: fields[1], typeName: fields[2], track: Number(fields[3]) }
              : fields[2] === 'patch_select'
                ? { type: fields[1], typeName: fields[2], patchKey: fields[3], mask: fields[4] }
              : {
                type: fields[1],
                typeName: fields[2],
                lane: Number(fields[3]),
                slot: Number(fields[4]),
                parameter: fields[5] || '',
              };
          } else if (fields[1] === 'footswitch_learn_cancelled') {
            bridgeEvent = { type: fields[1] };
          } else if (fields[1] === 'patch_selected' && fields.length === 4) {
            bridgeEvent = { type: fields[1], patchKey: fields[2], mask: fields[3] };
          }
          this.eventListeners.forEach((listener) => listener(bridgeEvent));
          return;
        }
        if (!this.pending) return;
        const pending = this.pending;
        this.pending = null;
        clearTimeout(pending.timer);
        pending.resolve(message);
      };
      socket.onerror = () => {
        finish(false);
        socket.close();
      };
      socket.onclose = () => {
        finish(false);
        if (this.socket === socket) {
          this.socket = null;
          this.onConnection('http');
          this.scheduleReconnect();
        }
        if (this.pending?.socket === socket) {
          clearTimeout(this.pending.timer);
          this.pending.reject(new Error('WebSocket disconnected'));
          this.pending = null;
        }
      };
    });
    this.connectionPromise = connectionPromise;
    return connectionPromise;
  }

  scheduleReconnect() {
    if (this.reconnectTimer || !('WebSocket' in window)) return;
    const delay = this.reconnectDelayMs;
    this.reconnectDelayMs = Math.min(delay * 2, 8000);
    this.reconnectTimer = window.setTimeout(() => {
      this.reconnectTimer = null;
      this.openEventSocket().catch(() => {});
    }, delay);
  }

  subscribe(listener) {
    this.eventListeners.add(listener);
    return () => this.eventListeners.delete(listener);
  }

  send(command, options = {}) {
    if (options.dropIfBusy && this.active) {
      return Promise.reject(new Error('Bridge busy'));
    }
    this.queue = this.queue.catch(() => {}).then(async () => {
      this.active = true;
      try { return await this.request(command); }
      finally { this.active = false; }
    });
    return this.queue;
  }

  async request(command) {
    const staleRead = command === 'info' || command === 'status' || command === 'cpu_usage';
    if (staleRead) {
      const health = await bridgeHealth();
      if (health.uart_backoff_active) {
        throw new Error(`Daisy unavailable; retry in ${Math.ceil(health.uart_backoff_remaining_ms / 1000)}s`);
      }
    }

    let response;
    const requiresHttp = HTTP_COMMANDS.has(command) || command.startsWith('status ') || command.startsWith('effect ');
    if (!requiresHttp && this.socket && this.socket.readyState === 1) {
      const socket = this.socket;
      response = await new Promise((resolve, reject) => {
        const timer = setTimeout(() => {
          if (this.pending?.socket === socket) this.pending = null;
          socket.close();
          reject(new Error(`Daisy timeout: ${command}`));
        }, REQUEST_TIMEOUT_MS);
        this.pending = { resolve, reject, timer, socket };
        socket.send(command);
      });
    } else {
      response = await this.requestHttp(command, requiresHttp ? HTTP_READ_ATTEMPTS : 1);
    }
    if (response.startsWith('ERR')) throw new Error(response);
    return response;
  }

  async requestHttp(command, attempts) {
    let lastError;
    for (let attempt = 0; attempt < attempts; attempt += 1) {
      const controller = new AbortController();
      const timer = window.setTimeout(() => controller.abort(), requestTimeoutMs(command));
      try {
        const request = await fetch(`/api/daisy/command?cmd=${encodeURIComponent(command)}`, {
          signal: controller.signal,
        });
        const response = (await request.text()).trim();
        if (!request.ok) throw new Error(response || `HTTP ${request.status}`);
        return response;
      } catch (problem) {
        lastError = isAbortError(problem) ? new Error(`Daisy timeout: ${command}`) : problem;
      } finally {
        window.clearTimeout(timer);
      }
    }
    throw lastError;
  }

  json(command, options) { return this.send(command, options).then(parseProtocolJson); }
  info() { return this.json('info'); }
  status() { return this.json('status'); }
  statusLane(lane) { return this.json(`status lane ${lane}`); }
  statusSlot(lane, slot) { return this.json(`status slot ${lane} ${slot}`); }
  telemetry(lane, slot, options) { return this.send(`telemetry ${lane} ${slot}`, options).then(parseProtocolJson); }
  cpuUsage(options) { return this.send('cpu_usage', options).then(parseCpuUsage); }
  tempo() { return this.json('tempo'); }
  expression() { return this.json('expression'); }
  expressionValues(options) { return this.json('expression values', options); }
  tapTempo() { return this.json('tempo tap'); }
  setTempo(bpm) { return this.json(`tempo set ${bpm}`); }
  looperStatus(options) { return this.json('looper status', options); }
  looperTrigger(track) { return this.send(`looper trigger ${track}`); }
  looperClear(track) { return this.send(`looper clear ${track}`); }
  add(lane, effect) { return this.send(`add ${lane} ${effect}`); }
  insert(lane, slot, effect) { return this.send(`insert ${lane} ${slot} ${effect}`); }
  remove(lane, slot) { return this.send(`remove ${lane} ${slot}`); }
  clear(lane) { return this.send(`clear ${lane}`); }
  move(fromLane, fromSlot, toLane, toSlot) { return this.send(`move ${fromLane} ${fromSlot} ${toLane} ${toSlot}`); }
  route(lane, input, output) { return this.send(`route ${lane} ${input} ${output}`); }
  split(lane, slot) { return this.send(`split ${lane} ${slot}`); }
  unsplit(lane) { return this.send(`unsplit ${lane}`); }
  connectEffects(sourceLane, sourceSlot, targetLane, targetSlot) {
    return this.send(`connect ${sourceLane} ${sourceSlot} ${targetLane} ${targetSlot}`);
  }
  disconnect(targetLane, targetSlot) { return this.send(`disconnect ${targetLane} ${targetSlot}`); }
  set(lane, slot, parameter, value) { return this.send(`set ${lane} ${slot} ${parameter} ${value}`); }
  bypass(lane, slot, enabled) { return this.send(`bypass ${lane} ${slot} ${enabled ? 1 : 0}`); }
  applyEffectStates(mask) { return this.send(`states 0x${mask}`); }
  level(lane, value) { return this.send(`level ${lane} ${value}`); }
  inputLevel(lane, value) { return this.send(`input_level ${lane} ${value}`); }
}

function parseProtocolJson(text) {
  try { return JSON.parse(text); }
  catch {
    try { return JSON.parse(`{${text}}`); }
    catch { throw new Error(`Invalid JSON from Daisy: ${text.slice(0, 80)}`); }
  }
}

function parseCpuUsage(text) {
  const match = text.match(/CPU Usage:\s*([0-9]+(?:\.[0-9]+)?)%/i);
  if (!match) throw new Error(`Invalid CPU usage from Daisy: ${text.slice(0, 80)}`);
  return Number(match[1]);
}

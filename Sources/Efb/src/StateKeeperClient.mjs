export const COMMAND_EVENT = "MSFS.StateKeeper.Command.v1";
export const STATE_EVENT = "MSFS.StateKeeper.State.v1";

export class StateKeeperClient {
  constructor(registerCommBusListener, options = {}) {
    this.registerCommBusListener = registerCommBusListener;
    this.listener = null;
    this.subscribers = new Set();
    this.connectionSubscribers = new Set();
    this.state = defaultState();
    this.connected = false;
    this.lastStateAt = 0;
    this.heartbeatIntervalMs = options.heartbeatIntervalMs ?? 2000;
    this.connectionTimeoutMs = options.connectionTimeoutMs ?? 6000;
    this.heartbeat = null;
    this.receiveStateHandler = (payload) => this.receiveState(payload);
  }

  connect() {
    if (this.listener) {
      return this.listener;
    }
    const runtime = getRuntimeGlobal();
    const registerCommBusListener = this.registerCommBusListener ?? runtime.RegisterCommBusListener;
    if (typeof registerCommBusListener !== "function") {
      throw new Error("RegisterCommBusListener is unavailable; run this view inside the MSFS 2024 EFB.");
    }
    this.listener = registerCommBusListener(() => this.requestState());
    this.listener.on(STATE_EVENT, this.receiveStateHandler);
    this.requestState();
    this.heartbeat = runtime.setInterval(() => {
      if (this.lastStateAt > 0 && Date.now() - this.lastStateAt > this.connectionTimeoutMs) {
        this.setConnected(false);
      }
      this.requestState();
    }, this.heartbeatIntervalMs);
    return this.listener;
  }

  disconnect() {
    if (this.listener && typeof this.listener.off === "function") {
      this.listener.off(STATE_EVENT, this.receiveStateHandler);
    }
    if (this.heartbeat !== null) {
      getRuntimeGlobal().clearInterval(this.heartbeat);
      this.heartbeat = null;
    }
    this.listener = null;
    this.lastStateAt = 0;
    this.setConnected(false);
  }

  subscribe(callback) {
    this.subscribers.add(callback);
    callback(this.state);
    return () => this.subscribers.delete(callback);
  }

  subscribeConnection(callback) {
    this.connectionSubscribers.add(callback);
    callback(this.connected);
    return () => this.connectionSubscribers.delete(callback);
  }

  requestState() {
    return this.send("get_state");
  }

  restoreNow() {
    return this.send("restore_now");
  }

  learnCurrent() {
    return this.send("learn_current");
  }

  setAutoRestore(enabled) {
    return this.send("set_auto_restore", { enabled: Boolean(enabled) });
  }

  setRecording(enabled) {
    return this.send("set_recording", { enabled: Boolean(enabled) });
  }

  setBulkChangeThreshold(threshold) {
    return this.send("set_bulk_change_threshold", { threshold: Math.trunc(Number(threshold)) });
  }

  send(command, fields = {}) {
    if (!this.listener) {
      return false;
    }
    const payload = JSON.stringify({ protocol: 1, command, ...fields });
    if (typeof this.listener.callWasm === "function") {
      this.listener.callWasm(COMMAND_EVENT, payload);
      return true;
    }
    return false;
  }

  receiveState(payload) {
    try {
      const parsed = typeof payload === "string" ? JSON.parse(payload) : payload;
      if (!parsed || parsed.protocol !== 1) {
        return false;
      }
      this.lastStateAt = Date.now();
      this.setConnected(true);
      this.state = { ...defaultState(), ...parsed };
      for (const callback of this.subscribers) {
        callback(this.state);
      }
      return true;
    } catch (_error) {
      return false;
    }
  }

  setConnected(connected) {
    if (this.connected === connected) {
      return;
    }
    this.connected = connected;
    for (const callback of this.connectionSubscribers) {
      callback(connected);
    }
  }
}

function getRuntimeGlobal() {
  if (typeof window !== "undefined") {
    return window;
  }
  if (typeof globalThis !== "undefined") {
    return globalThis;
  }
  throw new Error("No JavaScript runtime global object is available.");
}

export function defaultState() {
  return {
    protocol: 1,
    phase: "boot",
    profile_exists: false,
    auto_restore: true,
    recording_enabled: true,
    bulk_change_threshold: 3,
    bulk_restore_active: false,
    identity: { title: "", atc_id: "", atc_model: "" },
    current_values: {},
    saved_values: {},
  };
}

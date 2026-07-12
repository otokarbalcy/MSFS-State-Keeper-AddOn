import { strict as assert } from "node:assert";
import { COMMAND_EVENT, STATE_EVENT, StateKeeperClient } from "../Sources/Efb/src/StateKeeperClient.mjs";

const calls = [];
const handlers = new Map();
const listener = {
  on(name, callback) { handlers.set(name, callback); },
  off(name, callback) {
    if (handlers.get(name) === callback) handlers.delete(name);
  },
  callWasm(name, payload) { calls.push([name, JSON.parse(payload)]); },
};

const client = new StateKeeperClient((ready) => {
  if (ready) ready();
  return listener;
}, { heartbeatIntervalMs: 60000, connectionTimeoutMs: 120000 });
client.connect();
assert.equal(calls[0][0], COMMAND_EVENT);
assert.equal(calls[0][1].command, "get_state");

let observed = null;
let connected = false;
client.subscribe((state) => { observed = state; });
client.subscribeConnection((value) => { connected = value; });
handlers.get(STATE_EVENT)(JSON.stringify({
  protocol: 1,
  phase: "armed",
  profile_exists: true,
  bulk_change_threshold: 5,
  bulk_restore_active: true,
}));
assert.equal(observed.phase, "armed");
assert.equal(observed.profile_exists, true);
assert.equal(observed.bulk_change_threshold, 5);
assert.equal(observed.bulk_restore_active, true);
assert.equal(connected, true);

client.setAutoRestore(true);
assert.deepEqual(calls.at(-1), [COMMAND_EVENT, { protocol: 1, command: "set_auto_restore", enabled: true }]);
client.setBulkChangeThreshold(4);
assert.deepEqual(calls.at(-1), [COMMAND_EVENT, { protocol: 1, command: "set_bulk_change_threshold", threshold: 4 }]);
client.restoreNow();
assert.equal(calls.at(-1)[1].command, "restore_now");
assert.equal(client.receiveState("not-json"), false);
client.disconnect();
assert.equal(connected, false);
assert.equal(handlers.has(STATE_EVENT), false);

const browserCalls = [];
const browserHandlers = new Map();
const browserListener = {
  on(name, callback) { browserHandlers.set(name, callback); },
  off(name, callback) {
    if (browserHandlers.get(name) === callback) browserHandlers.delete(name);
  },
  callWasm(name, payload) { browserCalls.push([name, JSON.parse(payload)]); },
};
const previousWindow = globalThis.window;
globalThis.window = {
  RegisterCommBusListener(ready) {
    if (ready) ready();
    return browserListener;
  },
  setInterval() { return 1; },
  clearInterval() {},
};
try {
  const browserClient = new StateKeeperClient(undefined, { heartbeatIntervalMs: 60000 });
  browserClient.connect();
  assert.equal(browserCalls.at(-1)[1].command, "get_state", "window runtime resolves CommBus without globalThis service");
  browserClient.disconnect();
} finally {
  if (previousWindow === undefined) delete globalThis.window;
  else globalThis.window = previousWindow;
}

console.log("All EFB CommBus client tests passed.");

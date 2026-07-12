export interface StateKeeperIdentity {
  title: string;
  atc_id: string;
  atc_model: string;
}

export interface StateKeeperState {
  protocol: 1;
  phase: string;
  profile_exists: boolean;
  auto_restore: boolean;
  recording_enabled: boolean;
  bulk_change_threshold: number;
  bulk_restore_active: boolean;
  identity: StateKeeperIdentity;
  current_values: Record<string, number>;
  saved_values: Record<string, number>;
}

export interface StateKeeperClientOptions {
  heartbeatIntervalMs?: number;
  connectionTimeoutMs?: number;
}

export declare const COMMAND_EVENT: string;
export declare const STATE_EVENT: string;

export declare class StateKeeperClient {
  constructor(registerCommBusListener?: unknown, options?: StateKeeperClientOptions);
  connect(): unknown;
  disconnect(): void;
  subscribe(callback: (state: StateKeeperState) => void): () => boolean;
  subscribeConnection(callback: (connected: boolean) => void): () => boolean;
  requestState(): boolean;
  restoreNow(): boolean;
  learnCurrent(): boolean;
  setAutoRestore(enabled: boolean): boolean;
  setRecording(enabled: boolean): boolean;
  setBulkChangeThreshold(threshold: number): boolean;
}

export declare function defaultState(): StateKeeperState;

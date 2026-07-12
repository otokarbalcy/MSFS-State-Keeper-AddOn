import {
  App,
  AppBootMode,
  AppInstallProps,
  AppSuspendMode,
  AppView,
  AppViewProps,
  Efb,
  GamepadUiView,
  RequiredProps,
  Switch,
  TTButton,
  TVNode,
  UiViewProps,
} from "@efb/efb-api";
import { FSComponent, Subject, VNode } from "@microsoft/msfs-sdk";
import { StateKeeperClient, StateKeeperState } from "./StateKeeperClient.mjs";

import "./StateKeeperApp.scss";

declare const BASE_URL: string;
declare const Include: { addScript(path: string): void } | undefined;

if (typeof Include !== "undefined") {
  Include.addScript("/JS/Services/CommBus.js");
}
console.log("[MSFS State Keeper EFB] bundle loaded");
window.addEventListener("error", (event) => {
  console.error("[MSFS State Keeper EFB] uncaught error", event.error ?? event.message);
});
window.addEventListener("unhandledrejection", (event) => {
  console.error("[MSFS State Keeper EFB] unhandled promise rejection", event.reason);
});

const PHASE_LABELS: Record<string, string> = {
  boot: "Starting",
  wait_flight: "Waiting for flight",
  stabilizing: "Stabilizing cockpit",
  armed: "Profile ready",
  restoring: "Restoring profile",
  guard: "Protecting restored profile",
  recording: "Recording cockpit changes",
  paused: "Recording paused",
};

interface StateKeeperPageProps extends RequiredProps<UiViewProps, "appViewService"> {}

interface StateKeeperDiagnosticPageProps extends RequiredProps<UiViewProps, "appViewService"> {
  message: string;
}

class StateKeeperDiagnosticPage extends GamepadUiView<HTMLDivElement, StateKeeperDiagnosticPageProps> {
  public readonly tabName = "State Keeper error";

  public render(): TVNode<HTMLDivElement> {
    return (
      <div ref={this.gamepadUiViewRef} class="state-keeper state-keeper__fatal">
        <h1>MSFS State Keeper</h1>
        <h2>EFB view could not start</h2>
        <p>{this.props.message}</p>
        <p>Open Developer Mode - Tools - Console and filter for MSFS State Keeper EFB.</p>
      </div>
    );
  }
}

class StateKeeperPage extends GamepadUiView<HTMLDivElement, StateKeeperPageProps> {
  public readonly tabName = "State Keeper";

  private readonly client = new StateKeeperClient();
  private readonly connectionLabel = Subject.create("Connecting to module...");
  private readonly connectionClass = Subject.create("state-keeper__connection state-keeper__connection--offline");
  private readonly phaseLabel = Subject.create("Starting");
  private readonly aircraftLabel = Subject.create("No aircraft detected");
  private readonly profileLabel = Subject.create("No profile");
  private readonly trackedLabel = Subject.create("0 values");
  private readonly bulkRetryLabel = Subject.create("Idle");
  private readonly bulkThresholdLabel = Subject.create("3");
  private readonly savedValuesText = Subject.create("No saved values.");
  private readonly notice = Subject.create("The standalone module continues working while EFB is closed.");
  private readonly autoRestore = Subject.create(true);
  private readonly recording = Subject.create(true);
  private readonly controlsDisabled = Subject.create(true);
  private readonly restoreDisabled = Subject.create(true);
  private readonly learnLabel = Subject.create("Learn current");

  private unsubscribeState?: () => boolean;
  private unsubscribeConnection?: () => boolean;
  private learnConfirmationTimer?: number;
  private connectRetryTimer?: number;
  private learnConfirmationArmed = false;
  private bulkThreshold = 3;
  private currentState?: StateKeeperState;

  public onAfterRender(node: VNode): void {
    super.onAfterRender(node);
    console.log("[MSFS State Keeper EFB] page rendered");
    this.unsubscribeState = this.client.subscribe((state) => this.renderState(state));
    this.unsubscribeConnection = this.client.subscribeConnection((connected) => this.renderConnection(connected));
    this.connectClient();
  }

  public onResume(): void {
    this.client.requestState();
  }

  public destroy(): void {
    if (this.learnConfirmationTimer !== undefined) {
      window.clearTimeout(this.learnConfirmationTimer);
    }
    if (this.connectRetryTimer !== undefined) {
      window.clearTimeout(this.connectRetryTimer);
    }
    this.unsubscribeState?.();
    this.unsubscribeConnection?.();
    this.client.disconnect();
    super.destroy();
  }

  private connectClient(attempt = 0): void {
    try {
      this.client.connect();
      this.notice.set("The standalone module continues working while EFB is closed.");
    } catch (error) {
      this.renderConnection(false);
      if (attempt < 10) {
        this.notice.set("Loading the EFB CommBus service...");
        this.connectRetryTimer = window.setTimeout(() => this.connectClient(attempt + 1), 500);
      } else {
        const message = error instanceof Error ? error.message : String(error);
        this.notice.set(`CommBus unavailable: ${message}`);
      }
    }
  }

  private renderConnection(connected: boolean): void {
    this.connectionLabel.set(connected ? "Connected to State Keeper" : "Waiting for State Keeper module");
    this.connectionClass.set(
      connected
        ? "state-keeper__connection state-keeper__connection--online"
        : "state-keeper__connection state-keeper__connection--offline",
    );
    this.controlsDisabled.set(!connected);
    this.restoreDisabled.set(!connected || !Boolean(this.currentState?.profile_exists));
  }

  private renderState(state: StateKeeperState): void {
    this.currentState = state;
    const identity = state.identity ?? { title: "", atc_id: "", atc_model: "" };
    this.aircraftLabel.set([identity.title, identity.atc_id].filter(Boolean).join(" - ") || "No aircraft detected");
    this.phaseLabel.set(PHASE_LABELS[state.phase] ?? state.phase);
    this.profileLabel.set(state.profile_exists ? "Saved profile available" : "No saved profile");
    this.autoRestore.set(Boolean(state.auto_restore));
    this.recording.set(Boolean(state.recording_enabled));
    this.bulkThreshold = Math.min(24, Math.max(1, Math.trunc(Number(state.bulk_change_threshold) || 3)));
    this.bulkThresholdLabel.set(String(this.bulkThreshold));
    this.bulkRetryLabel.set(state.bulk_restore_active ? "Retrying until matched" : "Idle");
    this.restoreDisabled.set(!state.profile_exists);

    const entries = Object.entries(state.saved_values ?? {}).sort(([left], [right]) => left.localeCompare(right));
    this.trackedLabel.set(`${entries.length} ${entries.length === 1 ? "value" : "values"}`);
    this.savedValuesText.set(
      entries.length > 0
        ? entries.map(([key, value]) => `${formatKey(key)}: ${formatValue(value)}`).join("\n")
        : "No saved values.",
    );
  }

  private restoreNow(): void {
    if (this.client.restoreNow()) {
      this.notice.set("Restore command sent.");
    }
  }

  private learnCurrent(): void {
    if (!this.learnConfirmationArmed) {
      this.learnConfirmationArmed = true;
      this.learnLabel.set("Confirm learn current");
      this.notice.set("Press again within 6 seconds to overwrite the active profile with current cockpit values.");
      this.learnConfirmationTimer = window.setTimeout(() => this.resetLearnConfirmation(), 6000);
      return;
    }
    this.resetLearnConfirmation();
    if (this.client.learnCurrent()) {
      this.notice.set("Learn-current command sent.");
    }
  }

  private resetLearnConfirmation(): void {
    this.learnConfirmationArmed = false;
    this.learnLabel.set("Learn current");
    if (this.learnConfirmationTimer !== undefined) {
      window.clearTimeout(this.learnConfirmationTimer);
      this.learnConfirmationTimer = undefined;
    }
  }

  private adjustBulkThreshold(delta: number): void {
    const next = Math.min(24, Math.max(1, this.bulkThreshold + delta));
    if (next === this.bulkThreshold) {
      return;
    }
    if (this.client.setBulkChangeThreshold(next)) {
      this.bulkThreshold = next;
      this.bulkThresholdLabel.set(String(next));
      this.notice.set(`Bulk threshold set to ${next}; retry starts above this value.`);
    }
  }

  public render(): TVNode<HTMLDivElement> {
    return (
      <div ref={this.gamepadUiViewRef} class="state-keeper">
        <header class="state-keeper__header">
          <img src={`${BASE_URL}/Assets/app-icon.svg`} class="state-keeper__icon" />
          <div>
            <h1>MSFS State Keeper</h1>
            <p>{this.aircraftLabel}</p>
          </div>
        </header>

        <div class={this.connectionClass}>
          <span class="state-keeper__connection-dot" />
          <span>{this.connectionLabel}</span>
        </div>

        <section class="state-keeper__card state-keeper__status-card">
          <div><span>State</span><strong>{this.phaseLabel}</strong></div>
          <div><span>Profile</span><strong>{this.profileLabel}</strong></div>
          <div><span>Tracked</span><strong>{this.trackedLabel}</strong></div>
          <div><span>Bulk retry</span><strong>{this.bulkRetryLabel}</strong></div>
        </section>

        <section class="state-keeper__actions">
          <TTButton
            key="Restore now"
            appViewService={this.props.appViewService}
            callback={() => this.restoreNow()}
            disabled={this.restoreDisabled}
          />
          <TTButton
            key={this.learnLabel}
            type="secondary"
            appViewService={this.props.appViewService}
            callback={() => this.learnCurrent()}
            disabled={this.controlsDisabled}
          />
        </section>

        <section class="state-keeper__card state-keeper__settings">
          <label class="state-keeper__setting-row">
            <span><strong>Automatic restore</strong><small>Restore the matching profile after cockpit stabilization.</small></span>
            <Switch
              appViewService={this.props.appViewService}
              checked={this.autoRestore}
              callback={(checked) => this.client.setAutoRestore(checked)}
              disabled={this.controlsDisabled}
            />
          </label>
          <label class="state-keeper__setting-row">
            <span><strong>Record cockpit changes</strong><small>Update allowlisted values after the restore guard.</small></span>
            <Switch
              appViewService={this.props.appViewService}
              checked={this.recording}
              callback={(checked) => this.client.setRecording(checked)}
              disabled={this.controlsDisabled}
            />
          </label>
          <div class="state-keeper__setting-row">
            <span><strong>Bulk threshold</strong><small>Retry restore when simultaneous profile mismatches exceed this value.</small></span>
            <div class="state-keeper__threshold-control">
              <TTButton
                key="Decrease bulk threshold"
                type="secondary"
                appViewService={this.props.appViewService}
                callback={() => this.adjustBulkThreshold(-1)}
                disabled={this.controlsDisabled}
              />
              <strong>{this.bulkThresholdLabel}</strong>
              <TTButton
                key="Increase bulk threshold"
                type="secondary"
                appViewService={this.props.appViewService}
                callback={() => this.adjustBulkThreshold(1)}
                disabled={this.controlsDisabled}
              />
            </div>
          </div>
        </section>

        <p class="state-keeper__notice">{this.notice}</p>

        <details class="state-keeper__card state-keeper__values">
          <summary>Saved values</summary>
          <pre>{this.savedValuesText}</pre>
        </details>
      </div>
    );
  }
}

class StateKeeperAppView extends AppView<RequiredProps<AppViewProps, "bus">> {
  protected defaultView = "StateKeeper";

  protected registerViews(): void {
    this.appViewService.registerPage("StateKeeper", () => {
      try {
        return <StateKeeperPage appViewService={this.appViewService} />;
      } catch (error) {
        const message = error instanceof Error ? `${error.name}: ${error.message}` : String(error);
        console.error("[MSFS State Keeper EFB] page construction failed", error);
        return <StateKeeperDiagnosticPage appViewService={this.appViewService} message={message} />;
      }
    });
  }

  public render(): VNode {
    return <div class="state-keeper-app">{super.render()}</div>;
  }
}

class MSFSStateKeeper extends App {
  public BootMode = AppBootMode.WARM;
  public SuspendMode = AppSuspendMode.SLEEP;

  public get name(): string {
    return "MSFS State Keeper";
  }

  public get icon(): string {
    return `${BASE_URL}/Assets/app-icon.svg`;
  }

  public async install(_props: AppInstallProps): Promise<void> {
    Efb.loadCss(`${BASE_URL}/StateKeeperApp.css`);
  }

  public get compatibleAircraftModels(): string[] | undefined {
    return undefined;
  }

  public render(): TVNode<StateKeeperAppView> {
    return <StateKeeperAppView bus={this.bus} />;
  }
}

function formatKey(key: string): string {
  return key.replace(/_/g, " ").replace(":", " ");
}

function formatValue(value: number): string {
  return Number.isFinite(value) ? Number(value.toFixed(4)).toString() : String(value);
}

Efb.use(MSFSStateKeeper);

#include <MSFS/MSFS.h>
#include <MSFS/MSFS_CommBus.h>
#include <MSFS/MSFS_WindowsTypes.h>
#include <SimConnect.h>

#include "ProfileCodec.h"
#include "StateKeeperEngine.h"

#include <chrono>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

namespace {

constexpr const char* kProfilePath = "/work/state_keeper_profiles.json";
constexpr const char* kProfileBackupPath = "/work/state_keeper_profiles.bak.json";
constexpr const char* kProfileTempPath = "/work/state_keeper_profiles.tmp.json";
constexpr const char* kCommandEvent = "MSFS.StateKeeper.Command.v1";
constexpr const char* kStateEvent = "MSFS.StateKeeper.State.v1";
constexpr unsigned int kParameterCount = 24;
constexpr double kRepositoryRetrySeconds = 1.0;
constexpr double kRepositoryMissingGraceSeconds = 10.0;

enum class RepositoryLoadStatus {
    Loaded,
    Missing,
    Invalid,
};

enum DataDefinitionId : unsigned int {
    DefinitionSnapshot = 1,
};

enum DataRequestId : unsigned int {
    RequestSnapshot = 1,
};

enum SystemEventId : unsigned int {
    EventSimStart = 1,
    EventAircraftLoaded,
    EventFlightLoaded,
    EventSimStop,
};

enum ClientEventId : unsigned int {
    ClientEventBase = 1000,
};

struct SimSnapshot {
    char title[128];
    char atc_id[128];
    char atc_model[128];
    char flight_number[128];
    double values[kParameterCount];
};

HANDLE g_simconnect = 0;
statekeeper::StateKeeperEngine g_engine;
double g_last_save = 0.0;
double g_last_publish = -1.0;
double g_repository_missing_since = -1.0;
double g_repository_next_retry = 0.0;
bool g_repository_ready = false;
bool g_repository_issue_logged = false;

double now_seconds() {
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

void log_line(const char* text) {
    std::fprintf(stderr, "[MSFS State Keeper] %s\n", text);
}

bool read_text_file(const char* path, std::string& text) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return false;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    text = buffer.str();
    return input.good() || input.eof();
}

bool write_text_file(const char* path, const std::string& text) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        return false;
    }
    output.write(text.data(), static_cast<std::streamsize>(text.size()));
    output.flush();
    return output.good();
}

RepositoryLoadStatus load_repository(statekeeper::Repository& repository) {
    std::string text;
    std::string error;
    bool found_file = false;

    if (read_text_file(kProfilePath, text)) {
        found_file = true;
        if (statekeeper::decode_repository_json(text, repository, error)) {
            return RepositoryLoadStatus::Loaded;
        }
    }

    text.clear();
    error.clear();
    if (read_text_file(kProfileBackupPath, text)) {
        found_file = true;
        statekeeper::Repository backup;
        if (statekeeper::decode_repository_json(text, backup, error)) {
            repository = std::move(backup);
            return RepositoryLoadStatus::Loaded;
        }
    }

    return found_file ? RepositoryLoadStatus::Invalid : RepositoryLoadStatus::Missing;
}

bool ensure_repository_ready(double now, bool confirm_missing) {
    if (g_repository_ready) {
        return true;
    }
    if (now < g_repository_next_retry) {
        return false;
    }
    g_repository_next_retry = now + kRepositoryRetrySeconds;

    statekeeper::Repository repository;
    const RepositoryLoadStatus status = load_repository(repository);
    if (status == RepositoryLoadStatus::Loaded) {
        g_engine = statekeeper::StateKeeperEngine(std::move(repository));
        g_repository_ready = true;
        g_repository_missing_since = -1.0;
        g_repository_issue_logged = false;
        log_line("profile repository loaded");
        return true;
    }

    if (status == RepositoryLoadStatus::Invalid) {
        if (!g_repository_issue_logged) {
            log_line("profile repository and backup are invalid; writes remain locked");
            g_repository_issue_logged = true;
        }
        g_repository_missing_since = -1.0;
        return false;
    }

    if (!confirm_missing) {
        return false;
    }
    if (g_repository_missing_since < 0.0) {
        g_repository_missing_since = now;
        if (!g_repository_issue_logged) {
            log_line("profile repository not visible in flight; waiting before first-profile creation");
            g_repository_issue_logged = true;
        }
        return false;
    }
    if (now - g_repository_missing_since < kRepositoryMissingGraceSeconds) {
        return false;
    }

    g_engine = statekeeper::StateKeeperEngine({});
    g_repository_ready = true;
    g_repository_issue_logged = false;
    log_line("no profile repository confirmed after startup grace; enabling first-profile creation");
    return true;
}

bool save_repository() {
    if (!g_repository_ready) {
        log_line("profile write blocked until repository hydration completes");
        return false;
    }
    const std::string text = statekeeper::encode_repository_json(g_engine.repository());
    if (!write_text_file(kProfileTempPath, text)) {
        log_line("profile write failed");
        return false;
    }
    std::remove(kProfileBackupPath);
    std::rename(kProfilePath, kProfileBackupPath);
    std::remove(kProfilePath);
    if (std::rename(kProfileTempPath, kProfilePath) != 0) {
        log_line("profile replacement failed");
        return false;
    }
    g_engine.clear_dirty();
    g_last_save = now_seconds();
    return true;
}

void publish_state(bool force = false) {
    const double now = now_seconds();
    if (!force && g_last_publish >= 0.0 && now - g_last_publish < 1.0) {
        return;
    }
    const std::string state = g_engine.state_json();
    fsCommBusCall(kStateEvent, state.data(), static_cast<unsigned int>(state.size()), FsCommBusBroadcast_JS);
    g_last_publish = now;
}

void execute_pending_actions() {
    if (g_simconnect == 0) {
        return;
    }
    for (const auto& action : g_engine.take_restore_actions()) {
        const auto* catalog = &statekeeper::parameter_catalog();
        unsigned int index = 0;
        for (; index < catalog->size(); ++index) {
            if ((*catalog)[index].key == action.key) {
                break;
            }
        }
        if (index >= catalog->size()) {
            continue;
        }
        const HRESULT result = SimConnect_TransmitClientEvent(
            g_simconnect,
            SIMCONNECT_OBJECT_ID_USER,
            static_cast<SIMCONNECT_CLIENT_EVENT_ID>(ClientEventBase + index),
            action.event_value,
            SIMCONNECT_GROUP_PRIORITY_HIGHEST,
            SIMCONNECT_EVENT_FLAG_GROUPID_IS_PRIORITY);
        if (result != S_OK) {
            log_line("restore event transmission failed");
        }
    }
}

void run_periodic_work() {
    const double now = now_seconds();
    if (g_repository_ready) {
        g_engine.tick(now);
        execute_pending_actions();
        if (g_engine.dirty() && now - g_last_save >= g_engine.repository().settings.save_debounce_seconds) {
            save_repository();
        }
    }
    publish_state(false);
}

void process_snapshot(const SimSnapshot& snapshot) {
    statekeeper::Identity identity;
    identity.title = snapshot.title;
    identity.atc_id = snapshot.atc_id;
    identity.atc_model = snapshot.atc_model;
    identity.flight_number = snapshot.flight_number;

    const double now = now_seconds();
    if (!identity.ready() || !ensure_repository_ready(now, true)) {
        return;
    }

    statekeeper::Values values;
    const auto& catalog = statekeeper::parameter_catalog();
    for (unsigned int index = 0; index < kParameterCount && index < catalog.size(); ++index) {
        values[catalog[index].key] = snapshot.values[index];
    }
    g_engine.on_snapshot(identity, values, now);
    if (g_engine.take_bulk_change_suppressed()) {
        log_line(g_engine.bulk_restore_active()
            ? "bulk cockpit change detected; saved profile preserved and restore retry started"
            : "bulk cockpit change ignored; saved profile preserved");
    }
    execute_pending_actions();
}

void CALLBACK dispatch_proc(SIMCONNECT_RECV* data, DWORD, void*) {
    switch (data->dwID) {
    case SIMCONNECT_RECV_ID_EVENT: {
        const auto* event = reinterpret_cast<SIMCONNECT_RECV_EVENT*>(data);
        const double now = now_seconds();
        ensure_repository_ready(now, false);
        if (g_repository_ready) {
            if (event->uEventID == EventSimStart) g_engine.on_system_event(statekeeper::SystemEvent::SimStart, now);
            else if (event->uEventID == EventAircraftLoaded) g_engine.on_system_event(statekeeper::SystemEvent::AircraftLoaded, now);
            else if (event->uEventID == EventFlightLoaded) g_engine.on_system_event(statekeeper::SystemEvent::FlightLoaded, now);
            else if (event->uEventID == EventSimStop) g_engine.on_system_event(statekeeper::SystemEvent::SimStop, now);
        } else if (event->uEventID == EventSimStop) {
            g_repository_missing_since = -1.0;
        }
        break;
    }
    case SIMCONNECT_RECV_ID_SIMOBJECT_DATA: {
        const auto* object_data = reinterpret_cast<SIMCONNECT_RECV_SIMOBJECT_DATA*>(data);
        if (object_data->dwRequestID == RequestSnapshot) {
            const auto* snapshot = reinterpret_cast<const SimSnapshot*>(&object_data->dwData);
            process_snapshot(*snapshot);
        }
        break;
    }
    case SIMCONNECT_RECV_ID_QUIT:
        if (g_repository_ready) {
            g_engine.on_system_event(statekeeper::SystemEvent::Quit, now_seconds());
        }
        break;
    default:
        break;
    }
    run_periodic_work();
}

bool configure_simconnect() {
    if (SimConnect_Open(&g_simconnect, "MSFS State Keeper Add-on", 0, 0, 0, 0) != S_OK) {
        g_simconnect = 0;
        return false;
    }

    SimConnect_SubscribeToSystemEvent(g_simconnect, EventSimStart, "SimStart");
    SimConnect_SubscribeToSystemEvent(g_simconnect, EventAircraftLoaded, "AircraftLoaded");
    SimConnect_SubscribeToSystemEvent(g_simconnect, EventFlightLoaded, "FlightLoaded");
    SimConnect_SubscribeToSystemEvent(g_simconnect, EventSimStop, "SimStop");

    SimConnect_AddToDataDefinition(g_simconnect, DefinitionSnapshot, "TITLE", nullptr, SIMCONNECT_DATATYPE_STRING128);
    SimConnect_AddToDataDefinition(g_simconnect, DefinitionSnapshot, "ATC ID", nullptr, SIMCONNECT_DATATYPE_STRING128);
    SimConnect_AddToDataDefinition(g_simconnect, DefinitionSnapshot, "ATC MODEL", nullptr, SIMCONNECT_DATATYPE_STRING128);
    SimConnect_AddToDataDefinition(g_simconnect, DefinitionSnapshot, "ATC FLIGHT NUMBER", nullptr, SIMCONNECT_DATATYPE_STRING128);

    const auto& catalog = statekeeper::parameter_catalog();
    for (unsigned int index = 0; index < catalog.size(); ++index) {
        const auto& spec = catalog[index];
        SimConnect_AddToDataDefinition(g_simconnect, DefinitionSnapshot, spec.simvar, spec.unit, SIMCONNECT_DATATYPE_FLOAT64);
        SimConnect_MapClientEventToSimEvent(
            g_simconnect,
            static_cast<SIMCONNECT_CLIENT_EVENT_ID>(ClientEventBase + index),
            spec.event_name);
    }

    const HRESULT request = SimConnect_RequestDataOnSimObject(
        g_simconnect,
        RequestSnapshot,
        DefinitionSnapshot,
        SIMCONNECT_OBJECT_ID_USER,
        SIMCONNECT_PERIOD_SECOND,
        SIMCONNECT_DATA_REQUEST_FLAG_DEFAULT,
        0,
        0,
        0);
    if (request != S_OK) {
        return false;
    }
    return SimConnect_CallDispatch(g_simconnect, dispatch_proc, nullptr) == S_OK;
}

bool command_enabled(const std::string& command) {
    return command.find("\"enabled\":true") != std::string::npos
        || command.find("\"enabled\": true") != std::string::npos;
}

bool command_unsigned_field(const std::string& command, const char* field, unsigned int& value) {
    const std::string token = std::string("\"") + field + "\"";
    std::size_t position = command.find(token);
    if (position == std::string::npos) {
        return false;
    }
    position = command.find(':', position + token.size());
    if (position == std::string::npos) {
        return false;
    }
    ++position;
    while (position < command.size() && std::isspace(static_cast<unsigned char>(command[position]))) {
        ++position;
    }
    char* end = nullptr;
    const unsigned long parsed = std::strtoul(command.c_str() + position, &end, 10);
    if (end == command.c_str() + position || parsed < 1 || parsed > kParameterCount) {
        return false;
    }
    value = static_cast<unsigned int>(parsed);
    return true;
}

void on_command(const char* buffer, unsigned int size, void*) {
    const double now = now_seconds();
    if (!ensure_repository_ready(now, false)) {
        publish_state(true);
        return;
    }
    const std::string command(buffer, size);
    if (command.find("restore_now") != std::string::npos) {
        g_engine.restore_now(now);
        execute_pending_actions();
    } else if (command.find("learn_current") != std::string::npos) {
        g_engine.learn_current();
    } else if (command.find("set_auto_restore") != std::string::npos) {
        g_engine.set_auto_restore(command_enabled(command));
    } else if (command.find("set_recording") != std::string::npos) {
        g_engine.set_recording(command_enabled(command));
    } else if (command.find("set_bulk_change_threshold") != std::string::npos) {
        unsigned int threshold = 0;
        if (command_unsigned_field(command, "threshold", threshold)) {
            g_engine.set_bulk_change_threshold(threshold);
        }
    }
    publish_state(true);
}

}  // namespace

extern "C" MSFS_CALLBACK void module_init(void) {
    g_engine = statekeeper::StateKeeperEngine();
    g_repository_ready = false;
    g_repository_missing_since = -1.0;
    g_repository_next_retry = 0.0;
    g_repository_issue_logged = false;
    ensure_repository_ready(now_seconds(), false);
    fsCommBusRegister(kCommandEvent, on_command, nullptr);
    if (!configure_simconnect()) {
        log_line("SimConnect initialization failed");
    } else {
        log_line("standalone module initialized");
    }
    publish_state(true);
}

extern "C" MSFS_CALLBACK void module_deinit(void) {
    if (g_repository_ready && g_engine.dirty()) {
        save_repository();
    }
    fsCommBusUnregister(kCommandEvent, on_command);
    if (g_simconnect != 0) {
        SimConnect_Close(g_simconnect);
        g_simconnect = 0;
    }
    log_line("standalone module deinitialized");
}

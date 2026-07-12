#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace statekeeper {

enum class Phase {
    Boot,
    WaitFlight,
    Stabilizing,
    Armed,
    Restoring,
    Guard,
    Recording,
    Paused,
};

enum class SystemEvent {
    SimStart,
    AircraftLoaded,
    FlightLoaded,
    SimStop,
    Quit,
};

enum class Converter {
    FrequencyMhzBcd,
    FrequencyHz,
    AdfBcd32,
    Boolean,
    KohlsmanMb,
    HeadingBug,
    TransponderBcd,
};

struct ParameterSpec {
    const char* key;
    const char* simvar;
    const char* unit;
    const char* event_name;
    Converter converter;
    double epsilon;
};

struct Identity {
    std::string title;
    std::string atc_id;
    std::string atc_model;
    std::string flight_number;

    bool ready() const;
    std::string key() const;
};

using Values = std::map<std::string, double>;

struct Profile {
    Identity identity;
    std::string updated_utc;
    Values values;
};

struct Settings {
    bool auto_restore = true;
    bool auto_learn = true;
    bool recording_enabled = true;
    unsigned int bulk_change_threshold = 3;
    double stabilization_seconds = 10.0;
    double reset_guard_seconds = 12.0;
    double save_debounce_seconds = 5.0;
};

struct Repository {
    int schema_version = 1;
    Settings settings;
    std::map<std::string, Profile> profiles;
};

struct RestoreAction {
    std::string key;
    std::string event_name;
    std::uint32_t event_value = 0;
    double source_value = 0.0;
};

const std::vector<ParameterSpec>& parameter_catalog();
const ParameterSpec* find_parameter(const std::string& key);
std::uint32_t convert_event_value(const ParameterSpec& spec, double value);
const char* phase_name(Phase phase);

}  // namespace statekeeper

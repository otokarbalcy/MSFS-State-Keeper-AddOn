#include "StateKeeperTypes.h"

#include <cmath>
#include <iomanip>
#include <sstream>

namespace statekeeper {
namespace {

std::uint32_t decimal_digits_to_bcd(std::uint32_t value, int width) {
    std::uint32_t result = 0;
    std::uint32_t divisor = 1;
    for (int i = 1; i < width; ++i) {
        divisor *= 10;
    }
    for (int i = 0; i < width; ++i) {
        result = (result << 4) | ((value / divisor) % 10);
        divisor = divisor > 1 ? divisor / 10 : 1;
    }
    return result;
}

const std::vector<ParameterSpec> kParameters = {
    {"COM_ACTIVE_FREQUENCY:1", "COM ACTIVE FREQUENCY:1", "MHz", "COM_RADIO_SET", Converter::FrequencyMhzBcd, 0.0005},
    {"COM_STANDBY_FREQUENCY:1", "COM STANDBY FREQUENCY:1", "MHz", "COM_STBY_RADIO_SET", Converter::FrequencyMhzBcd, 0.0005},
    {"COM_ACTIVE_FREQUENCY:2", "COM ACTIVE FREQUENCY:2", "MHz", "COM2_RADIO_SET", Converter::FrequencyMhzBcd, 0.0005},
    {"COM_STANDBY_FREQUENCY:2", "COM STANDBY FREQUENCY:2", "MHz", "COM2_STBY_RADIO_SET", Converter::FrequencyMhzBcd, 0.0005},
    {"NAV_ACTIVE_FREQUENCY:1", "NAV ACTIVE FREQUENCY:1", "MHz", "NAV1_RADIO_SET", Converter::FrequencyMhzBcd, 0.0005},
    {"NAV_STANDBY_FREQUENCY:1", "NAV STANDBY FREQUENCY:1", "MHz", "NAV1_STBY_SET", Converter::FrequencyMhzBcd, 0.0005},
    {"NAV_ACTIVE_FREQUENCY:2", "NAV ACTIVE FREQUENCY:2", "MHz", "NAV2_RADIO_SET", Converter::FrequencyMhzBcd, 0.0005},
    {"NAV_STANDBY_FREQUENCY:2", "NAV STANDBY FREQUENCY:2", "MHz", "NAV2_STBY_SET", Converter::FrequencyMhzBcd, 0.0005},
    {"NAV_ACTIVE_FREQUENCY:3", "NAV ACTIVE FREQUENCY:3", "Hz", "NAV3_RADIO_SET_HZ", Converter::FrequencyHz, 1.0},
    {"NAV_STANDBY_FREQUENCY:3", "NAV STANDBY FREQUENCY:3", "Hz", "NAV3_STBY_SET_HZ", Converter::FrequencyHz, 1.0},
    {"TRANSPONDER_CODE:1", "TRANSPONDER CODE:1", "BCO16", "XPNDR_SET", Converter::TransponderBcd, 0.0},
    {"ADF_ACTIVE_FREQUENCY:1", "ADF ACTIVE FREQUENCY:1", "Frequency ADF BCD32", "ADF_ACTIVE_SET", Converter::AdfBcd32, 0.0},
    {"ADF_STANDBY_FREQUENCY:1", "ADF STANDBY FREQUENCY:1", "Hz", "ADF_STBY_SET", Converter::AdfBcd32, 1.0},
    {"ADF_ACTIVE_FREQUENCY:2", "ADF ACTIVE FREQUENCY:2", "Frequency ADF BCD32", "ADF2_ACTIVE_SET", Converter::AdfBcd32, 0.0},
    {"ADF_STANDBY_FREQUENCY:2", "ADF STANDBY FREQUENCY:2", "Hz", "ADF2_STBY_SET", Converter::AdfBcd32, 1.0},
    {"BRAKE_PARKING_POSITION", "BRAKE PARKING POSITION", "Bool", "PARKING_BRAKE_SET", Converter::Boolean, 0.0},
    {"KOHLSMAN_SETTING_MB:1", "KOHLSMAN SETTING MB:1", "Millibars", "KOHLSMAN_SET", Converter::KohlsmanMb, 0.01},
    {"LIGHT_STROBE_ON", "LIGHT STROBE ON", "Bool", "STROBES_SET", Converter::Boolean, 0.0},
    {"LIGHT_NAV_ON", "LIGHT NAV ON", "Bool", "NAV_LIGHTS_SET", Converter::Boolean, 0.0},
    {"LIGHT_BEACON_ON", "LIGHT BEACON ON", "Bool", "BEACON_LIGHTS_SET", Converter::Boolean, 0.0},
    {"LIGHT_TAXI_ON", "LIGHT TAXI ON", "Bool", "TAXI_LIGHTS_SET", Converter::Boolean, 0.0},
    {"LIGHT_LANDING_ON", "LIGHT LANDING ON", "Bool", "LANDING_LIGHTS_SET", Converter::Boolean, 0.0},
    {"AUTOPILOT_HEADING_LOCK_DIR", "AUTOPILOT HEADING LOCK DIR", "Degrees", "AP_HEADING_BUG_SET_EX1", Converter::HeadingBug, 0.01},
    {"PITOT_HEAT", "PITOT HEAT", "Bool", "PITOT_HEAT_SET", Converter::Boolean, 0.0},
};

}  // namespace

bool Identity::ready() const {
    return !title.empty() && !atc_id.empty() && !atc_model.empty() && !flight_number.empty();
}

std::string Identity::key() const {
    return title + "|" + atc_id;
}

const std::vector<ParameterSpec>& parameter_catalog() {
    return kParameters;
}

const ParameterSpec* find_parameter(const std::string& key) {
    for (const auto& spec : kParameters) {
        if (key == spec.key) {
            return &spec;
        }
    }
    return nullptr;
}

std::uint32_t convert_event_value(const ParameterSpec& spec, double value) {
    switch (spec.converter) {
    case Converter::FrequencyMhzBcd: {
        const auto digits = static_cast<std::uint32_t>(std::llround(value * 100.0)) % 10000;
        return decimal_digits_to_bcd(digits, 4);
    }
    case Converter::FrequencyHz: {
        const double hz = value < 10000.0 ? value * 1000000.0 : value;
        return static_cast<std::uint32_t>(std::llround(hz));
    }
    case Converter::AdfBcd32: {
        if (value >= 10000000.0) {
            return static_cast<std::uint32_t>(std::llround(value));
        }
        const double khz = value >= 10000.0 ? value / 1000.0 : value;
        return decimal_digits_to_bcd(static_cast<std::uint32_t>(std::llround(khz * 10000.0)), 8);
    }
    case Converter::Boolean:
        return std::llround(value) != 0 ? 1u : 0u;
    case Converter::KohlsmanMb:
        return static_cast<std::uint32_t>(std::llround(value * 16.0));
    case Converter::HeadingBug: {
        double degrees = std::fmod(value, 360.0);
        if (degrees < 0.0) {
            degrees += 360.0;
        }
        return static_cast<std::uint32_t>(std::llround(degrees * 16384.0 / 360.0)) % 16384;
    }
    case Converter::TransponderBcd: {
        const auto raw = static_cast<std::uint32_t>(std::llround(value));
        return raw > 9999 ? raw : decimal_digits_to_bcd(raw, 4);
    }
    }
    return 0;
}

const char* phase_name(Phase phase) {
    switch (phase) {
    case Phase::Boot: return "boot";
    case Phase::WaitFlight: return "wait_flight";
    case Phase::Stabilizing: return "stabilizing";
    case Phase::Armed: return "armed";
    case Phase::Restoring: return "restoring";
    case Phase::Guard: return "guard";
    case Phase::Recording: return "recording";
    case Phase::Paused: return "paused";
    }
    return "unknown";
}

}  // namespace statekeeper

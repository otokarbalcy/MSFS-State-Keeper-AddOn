#include "StateKeeperEngine.h"

#include <cmath>
#include <iomanip>
#include <sstream>

namespace statekeeper {
namespace {

bool values_equal(const ParameterSpec& spec, double left, double right) {
    return std::fabs(left - right) <= spec.epsilon;
}

std::string json_escape(const std::string& value) {
    std::ostringstream out;
    for (const unsigned char ch : value) {
        switch (ch) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default:
            if (ch < 0x20) {
                out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(ch)
                    << std::dec << std::setfill(' ');
            } else {
                out << static_cast<char>(ch);
            }
        }
    }
    return out.str();
}

void append_values_json(std::ostringstream& out, const Values& values) {
    out << '{';
    bool first = true;
    for (const auto& item : values) {
        if (!first) {
            out << ',';
        }
        first = false;
        out << '"' << json_escape(item.first) << "\":" << std::setprecision(15) << item.second;
    }
    out << '}';
}

}  // namespace

StateKeeperEngine::StateKeeperEngine(Repository repository) : repository_(std::move(repository)) {
    phase_ = Phase::WaitFlight;
}

void StateKeeperEngine::on_system_event(SystemEvent event, double now_seconds) {
    switch (event) {
    case SystemEvent::SimStart:
    case SystemEvent::AircraftLoaded:
    case SystemEvent::FlightLoaded:
        session_active_ = true;
        if (phase_ == Phase::WaitFlight) {
            phase_ = Phase::Stabilizing;
            ready_at_ = now_seconds + repository_.settings.stabilization_seconds;
        }
        break;
    case SystemEvent::SimStop:
    case SystemEvent::Quit:
        session_active_ = false;
        phase_ = Phase::WaitFlight;
        identity_ = {};
        current_values_.clear();
        previous_values_.clear();
        active_key_.clear();
        pending_actions_.clear();
        bulk_restore_active_ = false;
        bulk_change_suppressed_ = false;
        break;
    }
}

void StateKeeperEngine::on_snapshot(const Identity& identity, const Values& values, double now_seconds) {
    const Values filtered = filter_values(values);
    if (!identity.ready()) {
        return;
    }

    if (!session_active_) {
        session_active_ = true;
    }

    if (active_key_ != identity.key()) {
        begin_identity(identity, filtered, now_seconds);
        return;
    }

    bool bulk_change = false;
    if (phase_ == Phase::Recording && repository_.settings.recording_enabled) {
        bulk_change = record_changes(filtered);
    }
    previous_values_ = current_values_;
    current_values_ = filtered;
    if (bulk_change && repository_.settings.auto_restore) {
        bulk_restore_active_ = true;
        queue_restore(now_seconds);
    }
    tick(now_seconds);
}

void StateKeeperEngine::tick(double now_seconds) {
    if (!session_active_ || active_key_.empty()) {
        return;
    }

    if (phase_ == Phase::Stabilizing && now_seconds >= ready_at_) {
        const auto profile = repository_.profiles.find(active_key_);
        if (profile == repository_.profiles.end()) {
            if (repository_.settings.auto_learn && !current_values_.empty()) {
                learn_current();
            } else {
                phase_ = Phase::Armed;
            }
        } else if (repository_.settings.auto_restore) {
            bulk_restore_active_ = profile_mismatch_count(current_values_)
                > repository_.settings.bulk_change_threshold;
            queue_restore(now_seconds);
        } else {
            phase_ = Phase::Armed;
        }
    }

    if (phase_ == Phase::Guard && now_seconds >= guard_until_) {
        if (bulk_restore_active_ && repository_.settings.auto_restore
            && profile_mismatch_count(current_values_) > 0) {
            queue_restore(now_seconds);
        } else {
            bulk_restore_active_ = false;
            previous_values_ = current_values_;
            phase_ = repository_.settings.recording_enabled ? Phase::Recording : Phase::Paused;
        }
    }
}

bool StateKeeperEngine::restore_now(double now_seconds) {
    if (active_key_.empty() || !profile_exists() || current_values_.empty()) {
        return false;
    }
    bulk_restore_active_ = profile_mismatch_count(current_values_)
        > repository_.settings.bulk_change_threshold;
    queue_restore(now_seconds);
    return true;
}

bool StateKeeperEngine::learn_current() {
    if (active_key_.empty() || !identity_.ready() || current_values_.empty()) {
        return false;
    }
    Profile profile;
    profile.identity = identity_;
    profile.values = current_values_;
    repository_.profiles[active_key_] = std::move(profile);
    dirty_ = true;
    bulk_restore_active_ = false;
    phase_ = repository_.settings.recording_enabled ? Phase::Recording : Phase::Paused;
    previous_values_ = current_values_;
    return true;
}

void StateKeeperEngine::set_auto_restore(bool enabled) {
    if (repository_.settings.auto_restore != enabled) {
        repository_.settings.auto_restore = enabled;
        dirty_ = true;
    }
    if (!enabled) {
        bulk_restore_active_ = false;
    }
}

void StateKeeperEngine::set_recording(bool enabled) {
    if (repository_.settings.recording_enabled != enabled) {
        repository_.settings.recording_enabled = enabled;
        dirty_ = true;
    }
    if (!enabled && phase_ == Phase::Recording) {
        phase_ = Phase::Paused;
    } else if (enabled && phase_ == Phase::Paused && profile_exists()) {
        previous_values_ = current_values_;
        phase_ = Phase::Recording;
    }
}

void StateKeeperEngine::set_bulk_change_threshold(unsigned int threshold) {
    const auto maximum = static_cast<unsigned int>(parameter_catalog().size());
    const unsigned int clamped = threshold < 1 ? 1 : (threshold > maximum ? maximum : threshold);
    if (repository_.settings.bulk_change_threshold != clamped) {
        repository_.settings.bulk_change_threshold = clamped;
        dirty_ = true;
    }
}

Phase StateKeeperEngine::phase() const { return phase_; }
const Identity& StateKeeperEngine::identity() const { return identity_; }
const Values& StateKeeperEngine::current_values() const { return current_values_; }
const Repository& StateKeeperEngine::repository() const { return repository_; }
Repository& StateKeeperEngine::repository() { return repository_; }

bool StateKeeperEngine::profile_exists() const {
    return !active_key_.empty() && repository_.profiles.find(active_key_) != repository_.profiles.end();
}

bool StateKeeperEngine::bulk_restore_active() const { return bulk_restore_active_; }

std::vector<RestoreAction> StateKeeperEngine::take_restore_actions() {
    std::vector<RestoreAction> actions;
    actions.swap(pending_actions_);
    return actions;
}

bool StateKeeperEngine::take_bulk_change_suppressed() {
    const bool suppressed = bulk_change_suppressed_;
    bulk_change_suppressed_ = false;
    return suppressed;
}

bool StateKeeperEngine::dirty() const { return dirty_; }
void StateKeeperEngine::clear_dirty() { dirty_ = false; }

std::string StateKeeperEngine::state_json() const {
    std::ostringstream out;
    out << "{\"protocol\":1,\"phase\":\"" << phase_name(phase_) << "\",\"profile_exists\":"
        << (profile_exists() ? "true" : "false") << ",\"auto_restore\":"
        << (repository_.settings.auto_restore ? "true" : "false") << ",\"recording_enabled\":"
        << (repository_.settings.recording_enabled ? "true" : "false") << ",\"bulk_change_threshold\":"
        << repository_.settings.bulk_change_threshold << ",\"bulk_restore_active\":"
        << (bulk_restore_active_ ? "true" : "false") << ",\"identity\":{"
        << "\"title\":\"" << json_escape(identity_.title) << "\","
        << "\"atc_id\":\"" << json_escape(identity_.atc_id) << "\","
        << "\"atc_model\":\"" << json_escape(identity_.atc_model) << "\"},\"current_values\":";
    append_values_json(out, current_values_);
    out << ",\"saved_values\":";
    const auto profile = repository_.profiles.find(active_key_);
    if (profile == repository_.profiles.end()) {
        out << "{}";
    } else {
        append_values_json(out, profile->second.values);
    }
    out << '}';
    return out.str();
}

void StateKeeperEngine::begin_identity(const Identity& identity, const Values& values, double now_seconds) {
    identity_ = identity;
    active_key_ = identity.key();
    current_values_ = values;
    previous_values_ = values;
    pending_actions_.clear();
    bulk_restore_active_ = false;
    bulk_change_suppressed_ = false;
    phase_ = Phase::Stabilizing;
    ready_at_ = now_seconds + repository_.settings.stabilization_seconds;
}

void StateKeeperEngine::queue_restore(double now_seconds) {
    pending_actions_.clear();
    const auto profile_it = repository_.profiles.find(active_key_);
    if (profile_it == repository_.profiles.end()) {
        return;
    }

    phase_ = Phase::Restoring;
    for (const auto& saved : profile_it->second.values) {
        const auto* spec = find_parameter(saved.first);
        if (spec == nullptr) {
            continue;
        }
        const auto current = current_values_.find(saved.first);
        if (current != current_values_.end() && values_equal(*spec, saved.second, current->second)) {
            continue;
        }
        pending_actions_.push_back({spec->key, spec->event_name, convert_event_value(*spec, saved.second), saved.second});
    }
    guard_until_ = now_seconds + repository_.settings.reset_guard_seconds;
    phase_ = Phase::Guard;
}

bool StateKeeperEngine::record_changes(const Values& next_values) {
    auto profile = repository_.profiles.find(active_key_);
    if (profile == repository_.profiles.end()) {
        return false;
    }
    Values changed_values;
    for (const auto& next : next_values) {
        const auto* spec = find_parameter(next.first);
        if (spec == nullptr) {
            continue;
        }
        const auto previous = current_values_.find(next.first);
        if (previous == current_values_.end() || !values_equal(*spec, previous->second, next.second)) {
            const auto saved = profile->second.values.find(next.first);
            if (saved == profile->second.values.end() || !values_equal(*spec, saved->second, next.second)) {
                changed_values[next.first] = next.second;
            }
        }
    }
    if (changed_values.size() > repository_.settings.bulk_change_threshold) {
        bulk_change_suppressed_ = true;
        return true;
    }
    for (const auto& changed : changed_values) {
        profile->second.values[changed.first] = changed.second;
    }
    dirty_ = dirty_ || !changed_values.empty();
    return false;
}

std::size_t StateKeeperEngine::profile_mismatch_count(const Values& values) const {
    const auto profile = repository_.profiles.find(active_key_);
    if (profile == repository_.profiles.end()) {
        return 0;
    }
    std::size_t mismatches = 0;
    for (const auto& saved : profile->second.values) {
        const auto* spec = find_parameter(saved.first);
        if (spec == nullptr) {
            continue;
        }
        const auto current = values.find(saved.first);
        if (current == values.end() || !values_equal(*spec, saved.second, current->second)) {
            ++mismatches;
        }
    }
    return mismatches;
}

Values StateKeeperEngine::filter_values(const Values& values) const {
    Values filtered;
    for (const auto& item : values) {
        if (find_parameter(item.first) != nullptr && std::isfinite(item.second)) {
            filtered[item.first] = item.second;
        }
    }
    return filtered;
}

}  // namespace statekeeper

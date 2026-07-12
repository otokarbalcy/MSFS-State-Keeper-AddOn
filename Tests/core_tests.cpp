#include "ProfileCodec.h"
#include "StateKeeperEngine.h"
#include "StateKeeperTypes.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(1);
    }
}

statekeeper::Identity synthetic_identity() {
    return {"Synthetic Test Aircraft", "TEST-001", "SYNTH", "SK001"};
}

statekeeper::Values synthetic_values(double com1) {
    return {
        {"COM_ACTIVE_FREQUENCY:1", com1},
        {"COM_STANDBY_FREQUENCY:1", 121.5},
        {"LIGHT_NAV_ON", 1.0},
        {"TRANSPONDER_CODE:1", 7000.0},
    };
}

statekeeper::Values synthetic_bulk_defaults() {
    auto values = synthetic_values(118.0);
    values["COM_STANDBY_FREQUENCY:1"] = 122.8;
    values["LIGHT_NAV_ON"] = 0.0;
    values["TRANSPONDER_CODE:1"] = 1200.0;
    return values;
}

void test_converters() {
    const auto* com = statekeeper::find_parameter("COM_ACTIVE_FREQUENCY:1");
    const auto* xpdr = statekeeper::find_parameter("TRANSPONDER_CODE:1");
    const auto* heading = statekeeper::find_parameter("AUTOPILOT_HEADING_LOCK_DIR");
    require(com != nullptr && statekeeper::convert_event_value(*com, 123.45) == 0x2345, "COM BCD conversion");
    require(xpdr != nullptr && statekeeper::convert_event_value(*xpdr, 7000) == 0x7000, "XPDR BCD conversion");
    require(heading != nullptr && statekeeper::convert_event_value(*heading, 90.0) == 4096, "heading conversion");
}

statekeeper::Repository test_learning_and_recording() {
    statekeeper::Repository repository;
    require(repository.settings.auto_restore, "headless add-on enables automatic restore by default");
    repository.settings.stabilization_seconds = 2.0;
    repository.settings.reset_guard_seconds = 1.0;
    repository.settings.auto_learn = true;
    statekeeper::StateKeeperEngine engine(repository);

    engine.on_system_event(statekeeper::SystemEvent::SimStart, 0.0);
    engine.on_snapshot(synthetic_identity(), synthetic_values(118.0), 0.0);
    require(engine.phase() == statekeeper::Phase::Stabilizing, "new identity stabilizes");

    engine.on_snapshot(synthetic_identity(), synthetic_values(118.0), 2.0);
    require(engine.phase() == statekeeper::Phase::Recording, "first session auto-learns after stabilization");
    require(engine.profile_exists(), "learned profile exists");

    engine.clear_dirty();
    engine.on_snapshot(synthetic_identity(), synthetic_values(124.85), 3.0);
    require(engine.dirty(), "cockpit change marks repository dirty");
    const auto& saved = engine.repository().profiles.at(synthetic_identity().key()).values;
    require(std::fabs(saved.at("COM_ACTIVE_FREQUENCY:1") - 124.85) < 0.0001, "cockpit change updates profile");
    return engine.repository();
}

void test_codec(const statekeeper::Repository& repository) {
    const std::string encoded = statekeeper::encode_repository_json(repository);
    statekeeper::Repository decoded;
    std::string error;
    require(statekeeper::decode_repository_json(encoded, decoded, error), "repository JSON round-trip decodes");
    require(decoded.profiles.size() == 1, "repository JSON preserves profile count");
    require(decoded.profiles.begin()->second.identity.title == "Synthetic Test Aircraft", "repository JSON preserves identity");
    require(decoded.settings.bulk_change_threshold == 3, "repository JSON preserves the bulk threshold");
    require(!statekeeper::decode_repository_json("{broken", decoded, error), "invalid JSON is rejected");

    std::string legacy = encoded;
    const std::string threshold_line = "    \"bulk_change_threshold\": 3,\n";
    const auto threshold_position = legacy.find(threshold_line);
    require(threshold_position != std::string::npos, "encoded repository contains bulk threshold");
    legacy.erase(threshold_position, threshold_line.size());
    require(statekeeper::decode_repository_json(legacy, decoded, error), "legacy repository without bulk threshold decodes");
    require(decoded.settings.bulk_change_threshold == 3, "legacy repository receives default bulk threshold");
}

void test_restore(statekeeper::Repository repository) {
    repository.settings.auto_restore = true;
    repository.settings.auto_learn = false;
    repository.settings.stabilization_seconds = 1.0;
    statekeeper::StateKeeperEngine engine(std::move(repository));
    engine.on_system_event(statekeeper::SystemEvent::SimStart, 0.0);
    engine.on_snapshot(synthetic_identity(), synthetic_values(118.0), 0.0);
    engine.on_snapshot(synthetic_identity(), synthetic_values(118.0), 1.0);

    const auto actions = engine.take_restore_actions();
    require(engine.phase() == statekeeper::Phase::Guard, "automatic restore enters reset guard");
    require(actions.size() == 1, "restore sends only the differing parameter");
    require(actions.front().key == "COM_ACTIVE_FREQUENCY:1", "restore targets COM1");
    require(actions.front().event_value == 0x2485, "restore uses expected COM1 BCD payload");

    engine.on_snapshot(synthetic_identity(), synthetic_values(124.85), 1.5);
    engine.tick(2.0);
    require(engine.phase() == statekeeper::Phase::Recording, "guard transitions to recording");

    engine.clear_dirty();
    engine.on_snapshot(synthetic_identity(), synthetic_values(130.0), 3.0);
    require(engine.dirty(), "operator cockpit change after restore marks repository dirty");
    require(!engine.take_bulk_change_suppressed(), "single operator change is not classified as bulk");
    require(engine.take_restore_actions().empty(), "operator cockpit change does not trigger automatic re-restore");
    require(std::fabs(engine.repository().profiles.at(synthetic_identity().key()).values.at("COM_ACTIVE_FREQUENCY:1") - 130.0) < 0.0001,
        "operator cockpit change replaces the saved value during normal recording");
}

void test_bulk_restore_retries_until_converged(statekeeper::Repository repository) {
    repository.settings.auto_restore = true;
    repository.settings.auto_learn = false;
    repository.settings.bulk_change_threshold = 3;
    repository.settings.stabilization_seconds = 1.0;
    repository.settings.reset_guard_seconds = 1.0;
    statekeeper::StateKeeperEngine engine(std::move(repository));
    const auto defaults = synthetic_bulk_defaults();

    engine.on_snapshot(synthetic_identity(), defaults, 0.0);
    engine.on_snapshot(synthetic_identity(), defaults, 1.0);
    require(engine.bulk_restore_active(), "more than three startup mismatches latch bulk restore retry");
    require(engine.take_restore_actions().size() == 4, "bulk restore sends every mismatched value");

    engine.on_snapshot(synthetic_identity(), defaults, 2.0);
    require(engine.bulk_restore_active(), "unchanged bulk defaults keep retry active");
    require(engine.take_restore_actions().size() == 4, "bulk restore retries all remaining mismatches");

    auto partial = synthetic_values(124.85);
    partial["COM_ACTIVE_FREQUENCY:1"] = 118.0;
    engine.on_snapshot(synthetic_identity(), partial, 3.0);
    require(engine.bulk_restore_active(), "bulk retry remains latched when only one mismatch remains");
    const auto final_retry = engine.take_restore_actions();
    require(final_retry.size() == 1 && final_retry.front().key == "COM_ACTIVE_FREQUENCY:1",
        "bulk retry sends only the final remaining mismatch");

    engine.on_snapshot(synthetic_identity(), synthetic_values(124.85), 4.0);
    require(!engine.bulk_restore_active(), "bulk retry ends only after complete convergence");
    require(engine.phase() == statekeeper::Phase::Recording, "complete bulk convergence enables recording");
    require(engine.take_restore_actions().empty(), "complete bulk convergence queues no further restore");
    require(!engine.dirty(), "bulk retry never overwrites the repository");
}

void test_bulk_threshold_setting(statekeeper::Repository repository) {
    statekeeper::StateKeeperEngine engine(std::move(repository));
    engine.clear_dirty();
    engine.set_bulk_change_threshold(4);
    require(engine.repository().settings.bulk_change_threshold == 4, "bulk threshold setting updates repository");
    require(engine.dirty(), "bulk threshold setting is persisted");
    require(engine.state_json().find("\"bulk_change_threshold\":4") != std::string::npos,
        "bulk threshold is published in state JSON");

    statekeeper::Repository decoded;
    std::string error;
    require(statekeeper::decode_repository_json(
        statekeeper::encode_repository_json(engine.repository()), decoded, error),
        "updated bulk threshold repository decodes");
    require(decoded.settings.bulk_change_threshold == 4, "updated bulk threshold survives repository persistence");
}

void test_bulk_threshold_is_strictly_greater(statekeeper::Repository repository) {
    repository.settings.auto_restore = true;
    repository.settings.auto_learn = false;
    repository.settings.bulk_change_threshold = 4;
    repository.settings.stabilization_seconds = 1.0;
    repository.settings.reset_guard_seconds = 1.0;
    statekeeper::StateKeeperEngine engine(std::move(repository));
    const auto defaults = synthetic_bulk_defaults();

    engine.on_snapshot(synthetic_identity(), defaults, 0.0);
    engine.on_snapshot(synthetic_identity(), defaults, 1.0);
    require(!engine.bulk_restore_active(), "four mismatches do not exceed a threshold of four");
    require(engine.take_restore_actions().size() == 4, "normal one-shot restore still sends four mismatches");
    engine.on_snapshot(synthetic_identity(), defaults, 2.0);
    require(engine.phase() == statekeeper::Phase::Recording, "non-bulk restore does not retry without convergence");
    require(engine.take_restore_actions().empty(), "non-bulk restore remains one-shot");
}

void test_late_bulk_reset_starts_retry(statekeeper::Repository repository) {
    repository.settings.auto_restore = true;
    repository.settings.auto_learn = false;
    repository.settings.bulk_change_threshold = 3;
    repository.settings.stabilization_seconds = 1.0;
    repository.settings.reset_guard_seconds = 1.0;
    statekeeper::StateKeeperEngine engine(std::move(repository));

    engine.on_snapshot(synthetic_identity(), synthetic_values(118.0), 0.0);
    engine.on_snapshot(synthetic_identity(), synthetic_values(118.0), 1.0);
    engine.take_restore_actions();
    engine.on_snapshot(synthetic_identity(), synthetic_values(124.85), 1.5);
    engine.tick(2.0);
    require(engine.phase() == statekeeper::Phase::Recording, "late reset test reaches normal recording");

    engine.clear_dirty();
    engine.on_snapshot(synthetic_identity(), synthetic_bulk_defaults(), 3.0);
    require(engine.take_bulk_change_suppressed(), "late bulk reset is suppressed for persistence");
    require(engine.bulk_restore_active(), "late bulk reset starts latched restore retry");
    require(engine.phase() == statekeeper::Phase::Guard, "late bulk reset re-enters restore guard");
    require(engine.take_restore_actions().size() == 4, "late bulk reset immediately restores all mismatches");
    require(!engine.dirty(), "late bulk reset leaves the repository unchanged");
    engine.set_auto_restore(false);
    require(!engine.bulk_restore_active(), "disabling automatic restore cancels bulk retry immediately");
}

}  // namespace

int main() {
    test_converters();
    const auto repository = test_learning_and_recording();
    test_codec(repository);
    test_restore(repository);
    test_bulk_restore_retries_until_converged(repository);
    test_bulk_threshold_setting(repository);
    test_bulk_threshold_is_strictly_greater(repository);
    test_late_bulk_reset_starts_retry(repository);
    std::cout << "All State Keeper core tests passed.\n";
    return 0;
}

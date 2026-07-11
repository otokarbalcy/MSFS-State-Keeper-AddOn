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
    require(!statekeeper::decode_repository_json("{broken", decoded, error), "invalid JSON is rejected");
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

    engine.tick(2.0);
    require(engine.phase() == statekeeper::Phase::Recording, "guard transitions to recording");
}

}  // namespace

int main() {
    test_converters();
    const auto repository = test_learning_and_recording();
    test_codec(repository);
    test_restore(repository);
    std::cout << "All State Keeper core tests passed.\n";
    return 0;
}

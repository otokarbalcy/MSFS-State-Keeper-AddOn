#pragma once

#include "StateKeeperTypes.h"

#include <string>
#include <vector>

namespace statekeeper {

class StateKeeperEngine {
public:
    explicit StateKeeperEngine(Repository repository = {});

    void on_system_event(SystemEvent event, double now_seconds);
    void on_snapshot(const Identity& identity, const Values& values, double now_seconds);
    void tick(double now_seconds);

    bool restore_now(double now_seconds);
    bool learn_current();
    void set_auto_restore(bool enabled);
    void set_recording(bool enabled);

    Phase phase() const;
    const Identity& identity() const;
    const Values& current_values() const;
    const Repository& repository() const;
    Repository& repository();
    bool profile_exists() const;

    std::vector<RestoreAction> take_restore_actions();
    bool dirty() const;
    void clear_dirty();
    std::string state_json() const;

private:
    void begin_identity(const Identity& identity, const Values& values, double now_seconds);
    void queue_restore(double now_seconds);
    void record_changes(const Values& next_values);
    Values filter_values(const Values& values) const;

    Repository repository_;
    Phase phase_ = Phase::Boot;
    Identity identity_;
    Values current_values_;
    Values previous_values_;
    std::string active_key_;
    bool session_active_ = false;
    bool dirty_ = false;
    double ready_at_ = 0.0;
    double guard_until_ = 0.0;
    std::vector<RestoreAction> pending_actions_;
};

}  // namespace statekeeper

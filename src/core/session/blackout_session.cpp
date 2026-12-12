// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 shawtyknowmyname

#include "core/session/blackout_session.hpp"

#include "core/logging/log.hpp"

#include <chrono>
#include <utility>

namespace privacy_screen::core {

namespace {

// Short human-readable reason for the tray tooltip and toast subtitle.
std::string reason_for(trigger                                         source,
                       win::remote::remote_session_detector*           detector) {
    switch (source) {
        case trigger::hotkey:      return "hotkey";
        case trigger::tray_menu:   return "tray menu";
        case trigger::panic:       return "panic";
        case trigger::timeout:     return "timeout";
        case trigger::config:      return "config: always-on";
        case trigger::auto_remote:
            if (detector != nullptr) {
                const auto evidence = detector->last_evidence();
                if (!evidence.empty()) {
                    std::string out = "auto: ";
                    out.append(evidence);
                    return out;
                }
            }
            return "auto";
    }
    return {};
}

} // namespace

blackout_session::blackout_session(dependencies deps, infra::config::settings initial)
    : deps_(deps),
      settings_(std::move(initial)),
      policy_(settings_) {}

void blackout_session::update_settings(const infra::config::settings& updated) noexcept {
    settings_ = updated;
    policy_.update_settings(settings_);
}

void blackout_session::request_activate(trigger t) noexcept {
    if (deps_.events != nullptr) {
        deps_.events->push({session_event_kind::activate_requested, t});
    }
}

void blackout_session::request_deactivate(trigger t) noexcept {
    if (deps_.events != nullptr) {
        deps_.events->push({session_event_kind::deactivate_requested, t});
    }
}

void blackout_session::panic() noexcept {
    // Main-thread only. Restore and reset synchronously so `current_state()`
    // reports `idle` on return. The queued panic event then neutralises any
    // activate/deactivate intents still on the bus.
    if (deps_.screen != nullptr && !deps_.screen->restore_local()) {
        logging::error("Restoring the display failed");
    }
    if (machine_.current() != session_state::idle) {
        logging::info("State {} -> idle (panic)", to_string(machine_.current()));
    }
    machine_.reset_to_idle();
    arming_expiry_.reset();
    disarming_expiry_.reset();
    blank_pending_ = false;
    if (deps_.events != nullptr) {
        deps_.events->push({session_event_kind::panic, trigger::panic});
    }
}

void blackout_session::tick(time_point now) noexcept {
    const auto state = machine_.current();

    // Discard timers whose owning state we have left; otherwise a stale
    // arm would fire on a fresh cycle and skip the transition delay.
    if (arming_expiry_.has_value() && state != session_state::arming) {
        arming_expiry_.reset();
    }
    if (disarming_expiry_.has_value() && state != session_state::disarming) {
        disarming_expiry_.reset();
    }

    confirm_pending_blank();

    if (arming_expiry_.has_value() && now >= *arming_expiry_) {
        arming_expiry_.reset();
        if (deps_.events != nullptr) {
            deps_.events->push({session_event_kind::arming_elapsed, trigger::timeout});
        }
    }
    if (disarming_expiry_.has_value() && now >= *disarming_expiry_) {
        disarming_expiry_.reset();
        if (deps_.events != nullptr) {
            deps_.events->push({session_event_kind::disarming_elapsed, trigger::timeout});
        }
    }

    // Policy debounces, so at most one synthetic event per stable period.
    if (deps_.detector != nullptr) {
        const auto ds = deps_.detector->poll();
        if (auto ev = policy_.evaluate(machine_.current(), ds, now); ev.has_value()) {
            if (deps_.events != nullptr) {
                deps_.events->push(*ev);
            }
        }
    }

    if (deps_.events == nullptr) {
        return;
    }
    while (auto next = deps_.events->try_pop()) {
        const auto before  = machine_.current();
        const auto effects = machine_.apply(*next);

        // `timeout` is an internal timer event; keeping the user-facing reason stops the tooltip
        // from changing in the middle of a transition.
        if (effects.notify && next->source != trigger::timeout) {
            last_reason_ = reason_for(next->source, deps_.detector);
        }
        if (const auto after = machine_.current(); after != before) {
            logging::info("State {} -> {} ({})", to_string(before), to_string(after), last_reason_);
        }

        // Arm timers against the `now` sampled at tick entry so the
        // whole tick sees a consistent timeline.
        if (effects.start_arming_timer) {
            arming_expiry_ = now + std::chrono::milliseconds(settings_.transitions.arming_ms);
        }
        if (effects.start_disarming_timer) {
            disarming_expiry_
                = now + std::chrono::milliseconds(settings_.transitions.disarming_ms);
        }

        dispatch_effects(effects);
    }
}

void blackout_session::dispatch_effects(transition_effects fx) noexcept {
    bool blank_failed = false;
    if (fx.enter_blank) {
        if (deps_.screen != nullptr) {
            blank_failed   = !deps_.screen->blank_local();
            blank_pending_ = blank_failed;
            if (blank_failed) {
                logging::error("Blanking the display failed; retrying on every tick");
            }
        }
    }
    if (fx.enter_restore) {
        blank_pending_ = false;
        if (deps_.screen != nullptr && !deps_.screen->restore_local()) {
            logging::error("Restoring the display failed");
        }
    }

    if (!fx.notify) {
        return;
    }

    const auto s = machine_.current();

    if (deps_.tray != nullptr) {
        deps_.tray->set_state(s, last_reason_);
    }
    if (deps_.notifier != nullptr) {
        if (blank_failed) {
            deps_.notifier->announce_blank_failed();
        } else {
            deps_.notifier->announce_state(s, last_reason_);
        }
    }
    if (deps_.indicator != nullptr) {
        if (s == session_state::active) {
            deps_.indicator->show(s);
        } else {
            deps_.indicator->hide();
        }
    }
}

void blackout_session::confirm_pending_blank() noexcept {
    // The screen controller retries a failed blank on its own; the `active`
    // toast is held back until the display is actually blank.
    if (!blank_pending_ || deps_.screen == nullptr || !deps_.screen->is_blanked()) {
        return;
    }
    blank_pending_ = false;
    logging::info("Display blanked after retrying");
    if (deps_.notifier != nullptr) {
        deps_.notifier->announce_state(session_state::active, last_reason_);
    }
}

} // namespace privacy_screen::core

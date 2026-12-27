#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <chrono>
#include <unordered_map>
#include "coach.hpp"

using namespace geode::prelude;

namespace {
    std::unordered_map<std::string, coach::Level> s_levels;
    double s_lastReminder = -1e9;

    double nowMinutes() {
        using namespace std::chrono;
        return duration<double, std::ratio<60>>(steady_clock::now().time_since_epoch()).count();
    }

    int number(char const* key) {
        return static_cast<int>(Mod::get()->getSettingValue<int64_t>(key));
    }

    std::string text(char const* key) {
        return Mod::get()->getSettingValue<std::string>(key);
    }

    coach::Config readConfig() {
        coach::Config cfg;
        cfg.window = number("recent-attempts");
        cfg.dropPercent = number("drop-percent");
        cfg.farMode = text("far-mode");
        cfg.farPercent = number("far-percent");
        cfg.minSessionMinutes = number("min-session-minutes");
        cfg.cooldownMinutes = number("cooldown-minutes");
        cfg.idleResetMinutes = number("idle-reset-minutes");
        return cfg;
    }
}

class $modify(CoachPlayLayer, PlayLayer) {
    struct Fields {
        bool counted = false;
        std::string pending;
    };

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->counted = false;
        if (m_fields->pending.empty()) return;

        // Shown at the start of the next attempt, with the game paused.
        auto message = m_fields->pending;
        m_fields->pending.clear();
        this->pauseGame(false);
        createQuickPopup("Session Coach", message, "OK", "Snooze", [](auto, bool snooze) {
            // Pushes the cooldown forward so the next reminder waits for the snooze time.
            if (snooze) s_lastReminder = nowMinutes() + number("snooze-minutes") - number("cooldown-minutes");
        });
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        PlayLayer::destroyPlayer(player, object);

        if (object == m_anticheatSpike) return;
        if (m_fields->counted || !player->m_isDead) return;
        if (m_isPracticeMode || m_isTestMode || m_level->isPlatformer()) return;
        if (!Mod::get()->getSettingValue<bool>("enabled")) return;
        m_fields->counted = true;

        auto key = fmt::format("{}:{}", m_level->m_levelID.value(), std::string(m_level->m_levelName));
        auto result = coach::onDeath(
            s_levels[key], s_lastReminder, readConfig(), this->getCurrentPercent(), nowMinutes()
        );
        if (!result.remind) return;

        auto message = text("message");
        message = coach::fill(message, "{peak}", result.minutesSincePeak);
        message = coach::fill(message, "{break}", number("break-minutes"));
        message = coach::fill(message, "{recent}", static_cast<int>(result.recent));
        message = coach::fill(message, "{best}", static_cast<int>(result.best));

        if (text("style") == "Small toast") {
            Notification::create(message, NotificationIcon::Warning, static_cast<float>(number("toast-seconds")))->show();
        }
        else {
            m_fields->pending = message;
        }
    }
};

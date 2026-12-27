// Pure trigger logic, no game code, so it can be tested on its own.
#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace coach {

struct Config {
    int window = 50;
    int dropPercent = 70;
    std::string farMode = "Of session best";
    int farPercent = 50;
    int minSessionMinutes = 15;
    int cooldownMinutes = 10;
    int idleResetMinutes = 30;
};

struct Level {
    std::vector<float> runs;
    float bestRun = 0.f;
    float bestMedian = 0.f;
    double start = 0, last = 0, peak = 0; // in minutes
};

struct Result {
    bool remind = false;
    float recent = 0.f;
    float best = 0.f;
    int minutesSincePeak = 0;
};

inline float median(std::vector<float> v) {
    std::sort(v.begin(), v.end());
    auto n = v.size();
    return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2.f;
}

inline Result onDeath(Level& level, double& lastReminder, Config const& cfg, float percent, double now) {
    // A long gap counts as a break: start this level fresh.
    if (!level.runs.empty() && now - level.last >= cfg.idleResetMinutes) level = Level{};
    if (level.runs.empty()) level.start = now;
    level.last = now;
    level.runs.push_back(percent);
    if (level.runs.size() > 500) level.runs.erase(level.runs.begin());
    level.bestRun = std::max(level.bestRun, percent);

    Result out;
    auto window = static_cast<std::ptrdiff_t>(cfg.window);
    if (static_cast<std::ptrdiff_t>(level.runs.size()) < window) return out;

    out.recent = median(std::vector<float>(level.runs.end() - window, level.runs.end()));
    if (out.recent >= level.bestMedian) {
        level.bestMedian = out.recent;
        level.peak = now;
    }
    out.best = level.bestMedian;
    out.minutesSincePeak = static_cast<int>(now - level.peak);

    bool slipped = out.recent < out.best * cfg.dropPercent / 100.f;
    bool farEnough = true;
    if (cfg.farMode == "Of whole level") farEnough = percent >= cfg.farPercent;
    else if (cfg.farMode == "Of session best") farEnough = percent >= level.bestRun * cfg.farPercent / 100.f;

    if (slipped && farEnough
        && now - level.start >= cfg.minSessionMinutes
        && now - lastReminder >= cfg.cooldownMinutes) {
        out.remind = true;
        lastReminder = now;
    }
    return out;
}

inline std::string fill(std::string text, std::string const& key, int value) {
    auto const number = std::to_string(value);
    for (auto at = text.find(key); at != std::string::npos; at = text.find(key, at + number.size())) {
        text.replace(at, key.size(), number);
    }
    return text;
}

}

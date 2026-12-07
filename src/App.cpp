#include "App.hpp"

#include <algorithm>
#include <numeric>

namespace gt {

App::App() : stepUs_(240, 0.f) {
    const Preset& first = presets()[0];
    sim.configure(first.particles, first.types, 1);
    applyPreset(0);
    sim.setRulesImmediate(first.m);
    pendingCount = sim.count();
    pendingTypes = sim.types();
}

void App::applyPreset(int index) {
    preset = std::clamp(index, 0, presetCount() - 1);
    const Preset& p = presetAt(preset);

    const bool typesChanged = p.types != sim.types();
    if (typesChanged || (p.user && p.particles != sim.count())) sim.configure(p.particles, p.types, sim.seed());

    sim.params.rmax = p.rmax;
    sim.params.beta = p.beta;
    sim.params.forceScale = p.force;
    sim.params.coreStrength = p.core;
    sim.params.frictionHalfLife = p.halfLife;
    sim.params.walls = p.walls;
    sim.params.maxSpeed = p.maxSpeed;
    sim.params.jitter = p.jitter;
    sim.shape = p.shape;

    if (typesChanged) {
        sim.setRulesImmediate(p.m);
    } else {
        sim.setRulesTarget(p.m, morphSeconds);
    }
    pendingCount = sim.count();
    pendingTypes = sim.types();
    evolveTimer_ = 0.f;
}

int App::presetCount() const { return static_cast<int>(presets().size() + userPresets.size()); }

const Preset& App::presetAt(int index) const {
    const auto& builtin = presets();
    const size_t i = static_cast<size_t>(index);
    return i < builtin.size() ? builtin[i] : userPresets[i - builtin.size()];
}

void App::loadUserPresets(const std::string& path) {
    userPath_ = path;
    userPresets = gt::loadUserPresets(path);
}

bool App::saveUserPreset(const std::string& name) {
    Preset p{name, "User preset", sim.types(), sim.count(), sim.params.rmax, sim.params.beta, sim.params.forceScale,
             sim.params.frictionHalfLife, sim.params.walls, {}};
    p.core = sim.params.coreStrength;
    p.maxSpeed = sim.params.maxSpeed;
    p.jitter = sim.params.jitter;
    p.shape = sim.shape;
    p.user = true;
    for (int a = 0; a < kMaxTypes; ++a)
        for (int b = 0; b < kMaxTypes; ++b) p.m[a][b] = sim.ruleTarget(a, b);

    auto it = std::find_if(userPresets.begin(), userPresets.end(), [&](const Preset& u) { return u.name == name; });
    int slot;
    if (it != userPresets.end()) {
        *it = p;
        slot = static_cast<int>(it - userPresets.begin());
    } else {
        userPresets.push_back(p);
        slot = static_cast<int>(userPresets.size()) - 1;
    }
    preset = static_cast<int>(presets().size()) + slot;
    return !userPath_.empty() && saveUserPresets(userPath_, userPresets);
}

bool App::deleteUserPreset(int index) {
    const int base = static_cast<int>(presets().size());
    if (index < base || index >= presetCount()) return false;
    userPresets.erase(userPresets.begin() + (index - base));
    if (preset == index) preset = -1;
    else if (preset > index) --preset;
    return !userPath_.empty() && saveUserPresets(userPath_, userPresets);
}

void App::reset() {
    sim.reset();
    accumulator_ = 0.f;
}

void App::newSeed() {
    sim.configure(sim.count(), sim.types(), sim.seed() * 1664525u + 1013904223u);
    accumulator_ = 0.f;
}

void App::rebuild(int count, int types) {
    types = std::clamp(types, 2, kMaxTypes);
    const bool typesChanged = types != sim.types();
    sim.configure(count, types, sim.seed());
    if (typesChanged) {
        float m[kMaxTypes][kMaxTypes];
        for (int a = 0; a < kMaxTypes; ++a)
            for (int b = 0; b < kMaxTypes; ++b) m[a][b] = sim.rule(a, b);
        sim.setRulesImmediate(m);
    }
    accumulator_ = 0.f;
}

void App::randomizeRules() {
    float m[kMaxTypes][kMaxTypes];
    randomMatrix(m, sim.types(), sim.seed() + (++evolveCounter_) * 7919u);
    sim.setRulesTarget(m, morphSeconds);
}

void App::mutateRules(float amount) {
    float m[kMaxTypes][kMaxTypes];
    for (int a = 0; a < kMaxTypes; ++a)
        for (int b = 0; b < kMaxTypes; ++b) m[a][b] = sim.ruleTarget(a, b);
    mutateMatrix(m, sim.types(), sim.seed() + (++evolveCounter_) * 104729u, amount);
    sim.setRulesTarget(m, morphSeconds);
}

void App::update(float frameDt) {
    frameDt = std::min(frameDt, 0.1f);
    if (paused) return;

    accumulator_ += frameDt * speed;
    int steps = 0;
    while (accumulator_ >= kStep && steps < 6) {
        sim.step(kStep);
        stepUs_[stepPos_++ % stepUs_.size()] = sim.lastStepMicros();
        accumulator_ -= kStep;
        simTime += kStep;
        ++steps;
    }
    if (steps == 6) accumulator_ = 0.f;
    alpha = accumulator_ / kStep;

    if (evolve) {
        evolveTimer_ += frameDt * speed;
        if (evolveTimer_ >= evolveInterval) {
            evolveTimer_ = 0.f;
            const float saved = morphSeconds;
            morphSeconds = std::max(evolveInterval * 0.7f, 2.f);
            mutateRules(0.45f);
            morphSeconds = saved;
        }
    }
}

float App::stepAvgMs() const {
    const size_t n = std::min(stepPos_, stepUs_.size());
    if (!n) return 0.f;
    return std::accumulate(stepUs_.begin(), stepUs_.begin() + static_cast<std::ptrdiff_t>(n), 0.f) /
           static_cast<float>(n) / 1000.f;
}

float App::stepP95Ms() const {
    const size_t n = std::min(stepPos_, stepUs_.size());
    if (!n) return 0.f;
    std::vector<float> tmp(stepUs_.begin(), stepUs_.begin() + static_cast<std::ptrdiff_t>(n));
    const size_t k = static_cast<size_t>(static_cast<float>(n - 1) * 0.95f);
    std::nth_element(tmp.begin(), tmp.begin() + static_cast<std::ptrdiff_t>(k), tmp.end());
    return tmp[k] / 1000.f;
}

}  // namespace gt

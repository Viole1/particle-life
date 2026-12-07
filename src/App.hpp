#pragma once
#include <string>
#include <vector>

#include "ParticleLife.hpp"
#include "Presets.hpp"
#include "Renderer.hpp"

namespace gt {

// Application state: the simulation plus everything around it (presets, "live" mode, statistics).
class App {
public:
    static constexpr float kStep = 1.f / 60.f;

    App();

    void applyPreset(int index);
    int presetCount() const;  // built-in first, then user presets
    const Preset& presetAt(int index) const;
    void loadUserPresets(const std::string& path);
    // Saves the current state under a name (an existing name is overwritten). false means the file was not written.
    bool saveUserPreset(const std::string& name);
    bool deleteUserPreset(int index);
    void reset();
    void newSeed();
    void rebuild(int count, int types);
    void randomizeRules();
    void mutateRules(float amount);
    void update(float frameDt);

    float stepP95Ms() const;
    float stepAvgMs() const;

    ParticleLife sim;
    VisualSettings vs;

    bool paused = false;
    float speed = 1.f;
    int preset = 0;  // -1 if the active preset was deleted
    float morphSeconds = 3.f;

    std::vector<Preset> userPresets;

    bool evolve = false;
    float evolveInterval = 30.f;

    int pendingCount = 0;
    int pendingTypes = 0;

    float alpha = 1.f;
    float simTime = 0.f;

private:
    std::string userPath_;
    float accumulator_ = 0.f;
    float evolveTimer_ = 0.f;
    uint32_t evolveCounter_ = 0;
    std::vector<float> stepUs_;
    size_t stepPos_ = 0;
};

}  // namespace gt

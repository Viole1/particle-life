#pragma once
// Particle Life engine. Knows nothing about the display, the network, or pixel colors.
#include <array>
#include <cstdint>
#include <vector>

#include "Shapes.hpp"

namespace gt {

constexpr int kMaxTypes = 8;

enum class WallMode : int { Soft = 0, Wrap = 1 };

struct Particle {
    float x, y;    // current position
    float vx, vy;  // velocity
    float px, py;  // position on the previous step (for render-time interpolation)
    int type;
};

// Parameters that can be changed on the fly.
struct Params {
    float rmax = 90.f;               // interaction radius, world units
    float beta = 0.3f;               // fraction of the radius inside which everything repels
    float forceScale = 12.f;         // global force multiplier
    float coreStrength = 4.f;        // close-range repulsion stiffness: keeps colonies from collapsing to a point
    float maxSpeed = 170.f;          // speed cap, world units per second
    float frictionHalfLife = 0.04f;  // seconds for the speed to halve
    float wallMargin = 70.f;         // width of the soft zone near the walls
    float wallStrength = 40.f;
    WallMode walls = WallMode::Soft;
    bool rock = true;                // foreground "rock" acts as an obstacle
    float jitter = 0.f;              // thermal noise, adds liveliness
};

// A shape whose outline gently pulls all particles on top of the usual rules.
struct ShapeParams {
    bool enabled = false;
    int id = 0;
    float strength = 2.f;  // in the same units as the matrix values
    float size = 0.7f;     // shape radius as a fraction of half the world height
    float x = 0.5f, y = 0.5f;  // center as a fraction of the world size
    float angle = 0.f;     // current rotation, rad
    float spin = 0.f;      // rotation speed, rad/s
    bool filled = false;   // no force inside the outline: the shape is "filled"
};

struct Pointer {
    bool active = false;
    float x = 0, y = 0;
    float radius = 220.f;
    float strength = 0.f;  // >0 attracts, <0 repels
};

struct Rock {
    float x = 0, y = 0, r = 0;
};

class ParticleLife {
public:
    static constexpr float kWorldHeight = 900.f;

    ParticleLife();

    void configure(int count, int types, uint32_t seed);
    void reset();  // same seed, same start
    void step(float dt);
    void resizeWorld(float w, float h);
    void burst(float x, float y, float radius, float impulse);  // one-off shockwave

    // Matrix: rules[A][B] is what A does when B is nearby.
    void setRulesImmediate(const float (&m)[kMaxTypes][kMaxTypes]);
    void setRulesTarget(const float (&m)[kMaxTypes][kMaxTypes], float morphSeconds);
    void setRule(int a, int b, float v) { rules_[a][b] = target_[a][b] = v; }
    float rule(int a, int b) const { return rules_[a][b]; }
    float ruleTarget(int a, int b) const { return target_[a][b]; }
    void snapTargetToRules();
    bool morphing() const { return morphing_; }

    Params params;
    Pointer pointer;
    ShapeParams shape;

    int types() const { return types_; }
    int count() const { return static_cast<int>(p_.size()); }
    uint32_t seed() const { return seed_; }
    float worldW() const { return worldW_; }
    float worldH() const { return worldH_; }
    Rock rock() const;
    const std::vector<Particle>& particles() const { return p_; }

    float lastStepMicros() const { return stepUs_; }

private:
    void sortIntoCells();
    void computeForces(float dt);
    void integrate(float dt);

    std::vector<Particle> p_, tmp_;
    std::vector<int> cellStart_, cellOf_;
    int cols_ = 1, rows_ = 1;
    float cellW_ = 1, cellH_ = 1;

    ShapeField shapeField_;

    float rules_[kMaxTypes][kMaxTypes] = {};
    float target_[kMaxTypes][kMaxTypes] = {};
    float morphTau_ = 0.f;
    bool morphing_ = false;

    int types_ = 4;
    uint32_t seed_ = 1;
    float worldW_ = kWorldHeight * 16.f / 9.f;
    float worldH_ = kWorldHeight;
    float stepUs_ = 0.f;
    uint32_t stepCounter_ = 0;
};

}  // namespace gt

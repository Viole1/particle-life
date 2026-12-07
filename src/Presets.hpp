#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ParticleLife.hpp"

namespace gt {

struct Preset {
    std::string name;
    std::string blurb;
    int types;
    int particles;
    float rmax, beta, force, halfLife;
    WallMode walls;
    float m[kMaxTypes][kMaxTypes];
    float core = 4.f;  // close-range repulsion stiffness
    float maxSpeed = 170.f;
    float jitter = 0.f;
    ShapeParams shape;
    bool user = false;
    std::string nameRu, blurbRu;  // optional Russian display strings (built-in presets)

    const std::string& label(bool russian) const { return russian && !nameRu.empty() ? nameRu : name; }
    const std::string& description(bool russian) const { return russian && !blurbRu.empty() ? blurbRu : blurb; }
};

const std::vector<Preset>& presets();

// User presets are stored in a simple text file: [preset] blocks with key=value lines.
std::vector<Preset> loadUserPresets(const std::string& path);
bool saveUserPresets(const std::string& path, const std::vector<Preset>& list);  // false - the file could not be written

// A random matrix with "character": more attraction to one's own type, asymmetry between different ones.
void randomMatrix(float (&m)[kMaxTypes][kMaxTypes], int types, uint32_t seed);
// A small random matrix shift so the world slowly changes behavior.
void mutateMatrix(float (&m)[kMaxTypes][kMaxTypes], int types, uint32_t seed, float amount);

struct Rgb {
    float r, g, b;
};
const Rgb& paletteColor(int type);

}  // namespace gt

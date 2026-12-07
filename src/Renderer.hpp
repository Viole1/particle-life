#pragma once
#include <cstdint>
#include <vector>

#include "GLLoader.hpp"
#include "ParticleLife.hpp"

namespace gt {

struct VisualSettings {
    bool trails = true;
    float trailSeconds = 1.1f;   // trail fade time constant
    float trailIntensity = 0.05f;
    float particleSize = 2.4f;   // core radius, world units
    float glow = 1.0f;           // halo around the core
    float bloom = 0.9f;
    float exposure = 1.25f;
    float caustics = 0.6f;
    float vignette = 0.7f;
};

struct FrameInfo {
    float alpha = 1.f;      // fraction between the previous and current step
    float frameDt = 1.f / 60.f;
    float time = 0.f;
    bool showCursor = false;
    int cursorMode = 0;     // 1 attracts, -1 repels, 0 neutral
};

class Renderer {
public:
    bool init();
    void shutdown();
    void resize(int w, int h);
    void render(const ParticleLife& sim, const VisualSettings& vs, const FrameInfo& fi);
    // RGBA8, rows top to bottom
    std::vector<uint8_t> readFramebuffer() const;
    int width() const { return w_; }
    int height() const { return h_; }

private:
    struct Target {
        GLuint tex = 0, fbo = 0;
        int w = 0, h = 0;
    };
    static constexpr int kBloomLevels = 4;

    bool makeTarget(Target& t, int w, int h);
    void freeTarget(Target& t);
    void clearTarget(const Target& t);
    void drawFullscreen();
    void bindTarget(const Target& t);
    void bindTex(int unit, GLuint tex);

    int w_ = 0, h_ = 0;
    GLuint progParticle_[2] = {0, 0};  // [0] trail, [1] head
    GLuint progFade_ = 0, progCopy_ = 0, progExtract_ = 0, progBlur_ = 0, progFinal_ = 0;
    GLuint vaoEmpty_ = 0, vaoParticles_ = 0, vboParticles_ = 0;
    Target trail_, scene_;
    Target bloom_[kBloomLevels], bloomTmp_[kBloomLevels];
    std::vector<float> instances_;
    float meanSpeed_ = 60.f;
    bool trailNeedsClear_ = true;
};

}  // namespace gt

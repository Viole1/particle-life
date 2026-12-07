#include "Renderer.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "Presets.hpp"

namespace gt {
namespace {

const char* kFullscreenVS = R"(#version 330 core
out vec2 vUv;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vUv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

const char* kFadeFS = R"(#version 330 core
uniform float uFade;
out vec4 o;
void main() { o = vec4(0.0, 0.0, 0.0, uFade); }
)";

const char* kCopyFS = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uTex;
out vec4 o;
void main() { o = vec4(texture(uTex, vUv).rgb, 1.0); }
)";

const char* kExtractFS = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uTex;
uniform vec2 uTexel;
uniform float uThresh;
out vec4 o;
void main() {
    vec3 c = texture(uTex, vUv + uTexel * vec2(-0.5, -0.5)).rgb
           + texture(uTex, vUv + uTexel * vec2( 0.5, -0.5)).rgb
           + texture(uTex, vUv + uTexel * vec2(-0.5,  0.5)).rgb
           + texture(uTex, vUv + uTexel * vec2( 0.5,  0.5)).rgb;
    c *= 0.25;
    float m = max(c.r, max(c.g, c.b));
    o = vec4(uThresh > 0.5 ? c * smoothstep(0.12, 0.8, m) : c, 1.0);
}
)";

const char* kBlurFS = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uTex;
uniform vec2 uDir;  // texel * direction
out vec4 o;
void main() {
    const float w[5] = float[](0.2270270, 0.1945946, 0.1216216, 0.0540541, 0.0162162);
    vec3 c = texture(uTex, vUv).rgb * w[0];
    for (int i = 1; i < 5; ++i) {
        c += texture(uTex, vUv + uDir * float(i)).rgb * w[i];
        c += texture(uTex, vUv - uDir * float(i)).rgb * w[i];
    }
    o = vec4(c, 1.0);
}
)";

// The same vertex shader draws the "tail" (capsule p0->p1) and the "head" (circle at p1).
const char* kParticleVS = R"(#version 330 core
layout(location = 0) in vec2 aP0;
layout(location = 1) in vec2 aP1;
layout(location = 2) in vec4 aColor;  // rgb + energy (speed)
uniform vec2 uWorld;
uniform float uWidth;
uniform float uHead;
out vec2 vLocal;
flat out vec2 vSeg;
flat out float vW;
out vec4 vColor;
void main() {
    vec2 p0 = uHead > 0.5 ? aP1 : aP0;
    vec2 p1 = aP1;
    vec2 seg = p1 - p0;
    float len = length(seg);
    vec2 dir = len > 1e-4 ? seg / len : vec2(1.0, 0.0);
    vec2 nrm = vec2(-dir.y, dir.x);
    float cx = float(gl_VertexID & 1);
    float cy = float((gl_VertexID >> 1) & 1) * 2.0 - 1.0;
    vec2 pos = (cx < 0.5 ? p0 - dir * uWidth : p1 + dir * uWidth) + nrm * cy * uWidth;
    vLocal = pos - p0;
    vSeg = seg;
    vW = uWidth;
    vColor = aColor;
    vec2 ndc = pos / uWorld * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
}
)";

const char* kTrailFS = R"(#version 330 core
in vec2 vLocal;
flat in vec2 vSeg;
flat in float vW;
in vec4 vColor;
uniform float uIntensity;  // already multiplied by frameDt * 60
out vec4 o;
void main() {
    float l2 = dot(vSeg, vSeg);
    float t = l2 > 1e-8 ? clamp(dot(vLocal, vSeg) / l2, 0.0, 1.0) : 0.0;
    float d = length(vLocal - vSeg * t) / vW;
    float a = exp(-d * d * 3.5) * (1.0 - smoothstep(0.75, 1.0, d));
    o = vec4(vColor.rgb * a * uIntensity * (0.04 + 0.9 * vColor.a), 1.0);
}
)";

const char* kHeadFS = R"(#version 330 core
in vec2 vLocal;
flat in vec2 vSeg;
flat in float vW;
in vec4 vColor;
uniform float uCore;   // core radius as a fraction of half the width
uniform float uGlow;
out vec4 o;
void main() {
    float d = length(vLocal) / vW;
    float edge = 1.5 / (vW * 2.0) ;
    float core = 1.0 - smoothstep(uCore - edge * 2.0, uCore, d);
    float halo = exp(-d * d * 7.0) * (1.0 - smoothstep(0.8, 1.0, d));
    vec3 hot = mix(vColor.rgb, vec3(1.0), 0.3);
    vec3 c = hot * core * 1.05 + vColor.rgb * halo * uGlow * (0.05 + 0.24 * vColor.a);
    o = vec4(c, 1.0);
}
)";

const char* kFinalFS = R"(#version 330 core
in vec2 vUv;
uniform sampler2D uScene;
uniform sampler2D uBloom0;
uniform sampler2D uBloom1;
uniform sampler2D uBloom2;
uniform sampler2D uBloom3;
uniform vec2 uWorld;
uniform vec2 uRes;
uniform float uTime;
uniform float uBloomK;
uniform float uExposure;
uniform float uCaustics;
uniform float uVignette;
uniform vec3 uRock;
uniform float uRockOn;
uniform vec4 uMouse;  // x, y, radius, mode (1 attract, -1 repel, 0 neutral); radius<0 - hidden
out vec4 o;

float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec2 uv = vUv;
    vec2 w = vec2(uv.x, 1.0 - uv.y) * uWorld;
    float aspect = uWorld.x / uWorld.y;

    vec3 deep = vec3(0.0275, 0.0627, 0.0941);  // #071018
    vec2 q = (uv - vec2(0.5, 0.55)) * vec2(aspect, 1.0);
    vec3 bg = deep * mix(1.9, 0.35, smoothstep(0.0, 1.1, length(q)));

    // slow caustics like on an aquarium wall
    float t = uTime;
    vec2 cp = w * 0.006;
    float c1 = sin(cp.x * 2.3 + t * 0.21 + sin(cp.y * 3.1 - t * 0.17) * 1.7);
    float c2 = sin(cp.y * 2.9 - t * 0.19 + sin(cp.x * 2.2 + t * 0.13) * 1.9);
    float ridge = pow(1.0 - abs(c1 * c2), 7.0);
    bg += vec3(0.05, 0.16, 0.18) * ridge * 0.22 * uCaustics * smoothstep(1.3, 0.0, length(q));

    vec3 scene = texture(uScene, uv).rgb;
    vec3 bl = texture(uBloom0, uv).rgb * 0.55 + texture(uBloom1, uv).rgb * 0.75
            + texture(uBloom2, uv).rgb * 0.9 + texture(uBloom3, uv).rgb * 1.1;
    vec3 hdr = bg + scene + bl * uBloomK * 0.55;

    vec3 hdrCol = hdr * uExposure;
    vec3 perChannel = 1.0 - exp(-hdrCol);
    float mx = max(max(hdrCol.r, hdrCol.g), max(hdrCol.b, 1e-4));
    vec3 huePreserving = hdrCol * ((1.0 - exp(-mx)) / mx);
    vec3 col = mix(perChannel, huePreserving, 0.55);
    col *= 1.0 - uVignette * smoothstep(0.35, 1.15, length(q) * 1.15);

    if (uRockOn > 0.5) {
        vec2 p = w - uRock.xy;
        float ang = atan(p.y, p.x);
        float bump = 0.5 + 0.5 * sin(ang * 3.0 + 1.0);
        bump = bump * 0.5 + (0.5 + 0.5 * sin(ang * 5.0 + 2.3)) * 0.3 + (0.5 + 0.5 * sin(ang * 11.0)) * 0.2;
        float r = uRock.z * (1.0 + 0.09 * bump);
        float d = length(p) - r;
        float mask = 1.0 - smoothstep(-1.0, 1.0, d);
        vec2 n = normalize(p + 1e-4);
        float lit = clamp(dot(n, normalize(vec2(-0.55, -0.85))), 0.0, 1.0);
        float rim = smoothstep(-r * 0.35, 0.0, d);
        vec3 rockCol = deep * 0.35 + vec3(0.025, 0.045, 0.06) * rim * (0.35 + lit);
        rockCol += (bl * uBloomK * 0.3 + scene * 0.06) * (0.4 + rim);
        rockCol *= 1.0 - 0.55 * smoothstep(0.35, 1.15, length(q) * 1.15) * uVignette;
        col = mix(col, rockCol, mask);
    }

    if (uMouse.z > 0.0) {
        float dist = length(w - uMouse.xy);
        float ring = 1.0 - smoothstep(0.0, 2.2, abs(dist - uMouse.z));
        float fill = (1.0 - smoothstep(0.0, uMouse.z, dist)) * 0.03;
        vec3 tint = uMouse.w > 0.5 ? vec3(0.36, 0.89, 0.82) : (uMouse.w < -0.5 ? vec3(1.0, 0.43, 0.56) : vec3(0.7, 0.8, 0.85));
        float k = uMouse.w == 0.0 ? 0.12 : 0.45;
        col += tint * (ring * k + fill * abs(uMouse.w));
    }

    col += (hash(gl_FragCoord.xy + fract(uTime)) - 0.5) / 255.0;
    o = vec4(col, 1.0);
}
)";

GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        SDL_Log("Shader compile error:\n%s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint link(const char* vs, const char* fs) {
    GLuint v = compile(GL_VERTEX_SHADER, vs);
    GLuint f = compile(GL_FRAGMENT_SHADER, fs);
    if (!v || !f) return 0;
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v);
    glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(p, sizeof log, nullptr, log);
        SDL_Log("Program link error:\n%s", log);
        return 0;
    }
    return p;
}

GLint U(GLuint prog, const char* name) { return glGetUniformLocation(prog, name); }

}  // namespace

bool Renderer::init() {
    progFade_ = link(kFullscreenVS, kFadeFS);
    progCopy_ = link(kFullscreenVS, kCopyFS);
    progExtract_ = link(kFullscreenVS, kExtractFS);
    progBlur_ = link(kFullscreenVS, kBlurFS);
    progFinal_ = link(kFullscreenVS, kFinalFS);
    progParticle_[0] = link(kParticleVS, kTrailFS);
    progParticle_[1] = link(kParticleVS, kHeadFS);
    if (!progFade_ || !progCopy_ || !progExtract_ || !progBlur_ || !progFinal_ || !progParticle_[0] ||
        !progParticle_[1])
        return false;

    glGenVertexArrays(1, &vaoEmpty_);
    glGenVertexArrays(1, &vaoParticles_);
    glGenBuffers(1, &vboParticles_);
    glBindVertexArray(vaoParticles_);
    glBindBuffer(GL_ARRAY_BUFFER, vboParticles_);
    const GLsizei stride = 8 * sizeof(float);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(0));
    glVertexAttribDivisor(0, 1);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(2 * sizeof(float)));
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(4 * sizeof(float)));
    glVertexAttribDivisor(2, 1);
    glBindVertexArray(0);
    return true;
}

void Renderer::shutdown() {
    freeTarget(trail_);
    freeTarget(scene_);
    for (auto& t : bloom_) freeTarget(t);
    for (auto& t : bloomTmp_) freeTarget(t);
    if (vboParticles_) glDeleteBuffers(1, &vboParticles_);
    vboParticles_ = 0;
}

bool Renderer::makeTarget(Target& t, int w, int h) {
    freeTarget(t);
    t.w = std::max(w, 1);
    t.h = std::max(h, 1);
    glGenTextures(1, &t.tex);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, t.w, t.h, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &t.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
    const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return ok;
}

void Renderer::freeTarget(Target& t) {
    if (t.fbo) glDeleteFramebuffers(1, &t.fbo);
    if (t.tex) glDeleteTextures(1, &t.tex);
    t = Target{};
}

void Renderer::clearTarget(const Target& t) {
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
}

void Renderer::bindTarget(const Target& t) {
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glViewport(0, 0, t.w, t.h);
}

void Renderer::bindTex(int unit, GLuint tex) {
    gtActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, tex);
}

void Renderer::drawFullscreen() {
    glBindVertexArray(vaoEmpty_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Renderer::resize(int w, int h) {
    if (w == w_ && h == h_) return;
    w_ = std::max(w, 1);
    h_ = std::max(h, 1);
    makeTarget(trail_, w_, h_);
    makeTarget(scene_, w_, h_);
    for (int i = 0; i < kBloomLevels; ++i) {
        const int bw = std::max(w_ >> (i + 1), 2), bh = std::max(h_ >> (i + 1), 2);
        makeTarget(bloom_[i], bw, bh);
        makeTarget(bloomTmp_[i], bw, bh);
    }
    trailNeedsClear_ = true;
}

void Renderer::render(const ParticleLife& sim, const VisualSettings& vs, const FrameInfo& fi) {
    const auto& parts = sim.particles();
    const size_t n = parts.size();
    const float W = sim.worldW(), H = sim.worldH();
    const bool wrap = sim.params.walls == WallMode::Wrap;
    const float tail = std::clamp(fi.frameDt, 1.f / 240.f, 1.f / 20.f);

    instances_.resize(n * 8);
    float speedSum = 0.f;
    const float energyScale = 1.f / (meanSpeed_ * 1.8f + 1.f);
    float* out = instances_.data();
    for (size_t i = 0; i < n; ++i) {
        const Particle& p = parts[i];
        float dx = p.x - p.px, dy = p.y - p.py;
        if (wrap) {
            if (dx > W * 0.5f) dx -= W; else if (dx < -W * 0.5f) dx += W;
            if (dy > H * 0.5f) dy -= H; else if (dy < -H * 0.5f) dy += H;
        }
        const float rx = p.px + dx * fi.alpha, ry = p.py + dy * fi.alpha;
        const float speed = std::sqrt(p.vx * p.vx + p.vy * p.vy);
        speedSum += speed;
        const Rgb& c = paletteColor(p.type);
        out[0] = rx - p.vx * tail;
        out[1] = ry - p.vy * tail;
        out[2] = rx;
        out[3] = ry;
        out[4] = c.r;
        out[5] = c.g;
        out[6] = c.b;
        out[7] = std::min(speed * energyScale, 1.f);
        out += 8;
    }
    if (n) meanSpeed_ += (speedSum / static_cast<float>(n) - meanSpeed_) * 0.05f;

    glBindBuffer(GL_ARRAY_BUFFER, vboParticles_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(instances_.size() * sizeof(float)), instances_.data(),
                 GL_STREAM_DRAW);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    // 1. trail accumulation buffer: fade + new capsules
    if (trailNeedsClear_) {
        clearTarget(trail_);
        trailNeedsClear_ = false;
    }
    bindTarget(trail_);
    if (!vs.trails) {
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
    } else {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(progFade_);
        glUniform1f(U(progFade_, "uFade"), 1.f - std::exp(-fi.frameDt / std::max(vs.trailSeconds, 0.05f)));
        drawFullscreen();

        glBlendFunc(GL_ONE, GL_ONE);
        glUseProgram(progParticle_[0]);
        glUniform2f(U(progParticle_[0], "uWorld"), W, H);
        glUniform1f(U(progParticle_[0], "uWidth"), vs.particleSize * 0.9f);
        glUniform1f(U(progParticle_[0], "uHead"), 0.f);
        glUniform1f(U(progParticle_[0], "uIntensity"), vs.trailIntensity * fi.frameDt * 60.f);
        glBindVertexArray(vaoParticles_);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(n));
    }

    // 2. scene = trails + particle heads
    bindTarget(scene_);
    glDisable(GL_BLEND);
    glUseProgram(progCopy_);
    bindTex(0, trail_.tex);
    glUniform1i(U(progCopy_, "uTex"), 0);
    drawFullscreen();

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glUseProgram(progParticle_[1]);
    const float halo = 4.6f;
    const float headW = vs.particleSize * halo;
    glUniform2f(U(progParticle_[1], "uWorld"), W, H);
    glUniform1f(U(progParticle_[1], "uWidth"), headW);
    glUniform1f(U(progParticle_[1], "uHead"), 1.f);
    glUniform1f(U(progParticle_[1], "uCore"), vs.particleSize / headW);
    glUniform1f(U(progParticle_[1], "uGlow"), vs.glow);
    glBindVertexArray(vaoParticles_);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(n));
    glDisable(GL_BLEND);

    // 3. bloom: downsample + separable blur per level
    for (int i = 0; i < kBloomLevels; ++i) {
        const Target& src = i == 0 ? scene_ : bloom_[i - 1];
        bindTarget(bloom_[i]);
        glUseProgram(progExtract_);
        bindTex(0, src.tex);
        glUniform1i(U(progExtract_, "uTex"), 0);
        glUniform2f(U(progExtract_, "uTexel"), 1.f / static_cast<float>(src.w), 1.f / static_cast<float>(src.h));
        glUniform1f(U(progExtract_, "uThresh"), i == 0 ? 1.f : 0.f);
        drawFullscreen();

        glUseProgram(progBlur_);
        glUniform1i(U(progBlur_, "uTex"), 0);
        bindTarget(bloomTmp_[i]);
        bindTex(0, bloom_[i].tex);
        glUniform2f(U(progBlur_, "uDir"), 1.f / static_cast<float>(bloom_[i].w), 0.f);
        drawFullscreen();
        bindTarget(bloom_[i]);
        bindTex(0, bloomTmp_[i].tex);
        glUniform2f(U(progBlur_, "uDir"), 0.f, 1.f / static_cast<float>(bloom_[i].h));
        drawFullscreen();
    }

    // 4. final composition to the screen
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
    glUseProgram(progFinal_);
    bindTex(0, scene_.tex);
    glUniform1i(U(progFinal_, "uScene"), 0);
    for (int i = 0; i < kBloomLevels; ++i) {
        bindTex(1 + i, bloom_[i].tex);
        const std::string name = "uBloom" + std::to_string(i);
        glUniform1i(U(progFinal_, name.c_str()), 1 + i);
    }
    glUniform2f(U(progFinal_, "uWorld"), W, H);
    glUniform2f(U(progFinal_, "uRes"), static_cast<float>(w_), static_cast<float>(h_));
    glUniform1f(U(progFinal_, "uTime"), fi.time);
    glUniform1f(U(progFinal_, "uBloomK"), vs.bloom);
    glUniform1f(U(progFinal_, "uExposure"), vs.exposure);
    glUniform1f(U(progFinal_, "uCaustics"), vs.caustics);
    glUniform1f(U(progFinal_, "uVignette"), vs.vignette);
    const Rock rk = sim.rock();
    glUniform3f(U(progFinal_, "uRock"), rk.x, rk.y, rk.r);
    glUniform1f(U(progFinal_, "uRockOn"), sim.params.rock ? 1.f : 0.f);
    const Pointer& ptr = sim.pointer;
    glUniform4f(U(progFinal_, "uMouse"), ptr.x, ptr.y, fi.showCursor ? ptr.radius : -1.f,
                static_cast<float>(fi.cursorMode));
    drawFullscreen();
    gtActiveTexture(GL_TEXTURE0);
}

std::vector<uint8_t> Renderer::readFramebuffer() const {
    std::vector<uint8_t> px(static_cast<size_t>(w_) * static_cast<size_t>(h_) * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w_, h_, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    std::vector<uint8_t> flipped(px.size());
    const size_t row = static_cast<size_t>(w_) * 4;
    for (int y = 0; y < h_; ++y)
        std::copy_n(px.data() + static_cast<size_t>(h_ - 1 - y) * row, row, flipped.data() + static_cast<size_t>(y) * row);
    return flipped;
}

}  // namespace gt

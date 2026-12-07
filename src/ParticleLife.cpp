#include "ParticleLife.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <thread>

namespace gt {
namespace {

// A small thread pool. Unlike OpenMP, threads sleep on a condition_variable between steps
// instead of busy-waiting, so idling is nearly free for the CPU.
class ThreadPool {
public:
    explicit ThreadPool(unsigned workers) {
        for (unsigned i = 0; i < workers; ++i) threads_.emplace_back([this] { workerLoop(); });
    }
    ~ThreadPool() {
        {
            std::lock_guard<std::mutex> lk(m_);
            stop_ = true;
        }
        cvWork_.notify_all();
        for (auto& t : threads_) t.join();
    }

    unsigned workers() const { return static_cast<unsigned>(threads_.size()); }

    void run(int n, int chunk, const std::function<void(int, int)>& fn) {
        {
            std::lock_guard<std::mutex> lk(m_);
            job_ = &fn;
            n_ = n;
            chunk_ = chunk;
            next_.store(0);
            pending_ = workers();
            ++generation_;
        }
        cvWork_.notify_all();
        drain();
        std::unique_lock<std::mutex> lk(m_);
        cvDone_.wait(lk, [this] { return pending_ == 0; });
    }

private:
    void drain() {
        for (;;) {
            const int b = next_.fetch_add(chunk_);
            if (b >= n_) break;
            (*job_)(b, std::min(b + chunk_, n_));
        }
    }
    void workerLoop() {
        unsigned seen = 0;
        for (;;) {
            std::unique_lock<std::mutex> lk(m_);
            cvWork_.wait(lk, [&] { return stop_ || generation_ != seen; });
            if (stop_) return;
            seen = generation_;
            lk.unlock();
            drain();
            lk.lock();
            if (--pending_ == 0) cvDone_.notify_one();
        }
    }

    std::vector<std::thread> threads_;
    std::mutex m_;
    std::condition_variable cvWork_, cvDone_;
    const std::function<void(int, int)>* job_ = nullptr;
    int n_ = 0, chunk_ = 1;
    std::atomic<int> next_{0};
    unsigned generation_ = 0, pending_ = 0;
    bool stop_ = false;
};

ThreadPool& pool() {
    static ThreadPool instance([] {
        if (const char* env = std::getenv("GT_THREADS")) return static_cast<unsigned>(std::max(std::atoi(env) - 1, 0));
        const unsigned hw = std::max(std::thread::hardware_concurrency(), 1u);
        return std::min(3u, hw - 1);  // up to 4 threads in total, including the caller
    }());
    return instance;
}

// Each i is independent, so the result does not depend on the thread count.
void parallelFor(int n, const std::function<void(int, int)>& fn) {
    ThreadPool& p = pool();
    if (p.workers() == 0 || n < 3000) {
        fn(0, n);
        return;
    }
    const int chunk = std::max(128, n / static_cast<int>((p.workers() + 1) * 8));
    p.run(n, chunk, fn);
}

inline uint32_t hash32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

inline float unitFloat(uint32_t h) { return static_cast<float>(h >> 8) * (1.0f / 16777216.0f); }

// Force profile: below beta - repulsion; beyond it - attraction/repulsion per the matrix; zero at rmax.
inline float kernel(float r, float a, float invBeta, float invOneMinusBeta, float beta, float core) {
    if (r < beta) return (r * invBeta - 1.f) * core;
    return a * (1.f - std::fabs(2.f * r - 1.f - beta) * invOneMinusBeta);
}

}  // namespace

ParticleLife::ParticleLife() { configure(4000, 4, 1); }

void ParticleLife::configure(int count, int types, uint32_t seed) {
    types_ = std::clamp(types, 1, kMaxTypes);
    seed_ = seed;
    p_.assign(static_cast<size_t>(std::max(count, 1)), Particle{});
    tmp_.resize(p_.size());
    cellOf_.resize(p_.size());
    reset();
}

void ParticleLife::reset() {
    stepCounter_ = 0;
    uint32_t s = hash32(seed_ ^ 0x9e3779b9U);
    auto next = [&]() {
        s = hash32(s + 0x6d2b79f5U);
        return unitFloat(s);
    };
    for (size_t i = 0; i < p_.size(); ++i) {
        Particle& q = p_[i];
        q.x = q.px = next() * worldW_;
        q.y = q.py = next() * worldH_;
        q.vx = q.vy = 0.f;
        q.type = static_cast<int>(i % static_cast<size_t>(types_));
    }
}

void ParticleLife::resizeWorld(float w, float h) {
    if (w < 64.f || h < 64.f) return;
    const float kx = w / worldW_, ky = h / worldH_;
    worldW_ = w;
    worldH_ = h;
    for (Particle& q : p_) {
        q.x *= kx;
        q.px *= kx;
        q.y *= ky;
        q.py *= ky;
    }
}

Rock ParticleLife::rock() const { return Rock{worldW_ * 0.87f, worldH_ * 0.84f, worldH_ * 0.15f}; }

void ParticleLife::setRulesImmediate(const float (&m)[kMaxTypes][kMaxTypes]) {
    std::copy(&m[0][0], &m[0][0] + kMaxTypes * kMaxTypes, &rules_[0][0]);
    snapTargetToRules();
}

void ParticleLife::setRulesTarget(const float (&m)[kMaxTypes][kMaxTypes], float morphSeconds) {
    if (morphSeconds <= 0.01f) {
        setRulesImmediate(m);
        return;
    }
    std::copy(&m[0][0], &m[0][0] + kMaxTypes * kMaxTypes, &target_[0][0]);
    morphTau_ = morphSeconds / 3.f;
    morphing_ = true;
}

void ParticleLife::snapTargetToRules() {
    std::copy(&rules_[0][0], &rules_[0][0] + kMaxTypes * kMaxTypes, &target_[0][0]);
    morphing_ = false;
}

void ParticleLife::burst(float x, float y, float radius, float impulse) {
    const float halfW = worldW_ * 0.5f, halfH = worldH_ * 0.5f;
    for (Particle& q : p_) {
        float dx = q.x - x, dy = q.y - y;
        if (params.walls == WallMode::Wrap) {
            if (dx > halfW) dx -= worldW_; else if (dx < -halfW) dx += worldW_;
            if (dy > halfH) dy -= worldH_; else if (dy < -halfH) dy += worldH_;
        }
        const float d = std::sqrt(dx * dx + dy * dy);
        if (d >= radius || d < 1e-3f) continue;
        const float t = 1.f - d / radius;
        const float k = impulse * t * t / d;
        q.vx += dx * k;
        q.vy += dy * k;
    }
}

void ParticleLife::sortIntoCells() {
    const float rEff = std::min(params.rmax, std::min(worldW_, worldH_) / 3.f);
    cols_ = std::max(3, static_cast<int>(worldW_ / rEff));
    rows_ = std::max(3, static_cast<int>(worldH_ / rEff));
    cellW_ = worldW_ / static_cast<float>(cols_);
    cellH_ = worldH_ / static_cast<float>(rows_);

    cellStart_.assign(static_cast<size_t>(cols_ * rows_ + 1), 0);
    const float invW = 1.f / cellW_, invH = 1.f / cellH_;
    for (size_t i = 0; i < p_.size(); ++i) {
        const int cx = std::clamp(static_cast<int>(p_[i].x * invW), 0, cols_ - 1);
        const int cy = std::clamp(static_cast<int>(p_[i].y * invH), 0, rows_ - 1);
        const int c = cy * cols_ + cx;
        cellOf_[i] = c;
        ++cellStart_[static_cast<size_t>(c) + 1];
    }
    for (size_t c = 1; c < cellStart_.size(); ++c) cellStart_[c] += cellStart_[c - 1];

    std::vector<int> cursor(cellStart_.begin(), cellStart_.end() - 1);
    for (size_t i = 0; i < p_.size(); ++i) tmp_[static_cast<size_t>(cursor[static_cast<size_t>(cellOf_[i])]++)] = p_[i];
    p_.swap(tmp_);
}

void ParticleLife::computeForces(float dt) {
    const float rEff = std::min(params.rmax, std::min(worldW_, worldH_) / 3.f);
    const float invR = 1.f / rEff;
    const float r2 = rEff * rEff;
    const float beta = std::clamp(params.beta, 0.02f, 0.95f);
    const float invBeta = 1.f / beta, invOMB = 1.f / (1.f - beta);
    const float friction = std::exp2(-dt / std::max(params.frictionHalfLife, 1e-3f));
    const float accel = rEff * params.forceScale * dt;
    const bool wrap = params.walls == WallMode::Wrap;
    const float halfW = worldW_ * 0.5f, halfH = worldH_ * 0.5f;
    const float W = worldW_, H = worldH_;

    float rulesLocal[kMaxTypes][kMaxTypes];
    // The stronger the shape pulls, the weaker the matrix rules (but not close-range repulsion): this sharpens the outline.
    const float ruleScale = shape.enabled ? 1.f / (1.f + 1.5f * std::max(shape.strength, 0.f)) : 1.f;
    for (int a = 0; a < kMaxTypes; ++a)
        for (int b = 0; b < kMaxTypes; ++b) rulesLocal[a][b] = rules_[a][b] * ruleScale;

    const int n = static_cast<int>(p_.size());
    Particle* P = p_.data();
    const int* start = cellStart_.data();
    const int cols = cols_, rows = rows_;
    const float invCW = 1.f / cellW_, invCH = 1.f / cellH_;
    const uint32_t stepSeed = hash32(seed_ + stepCounter_ * 0x9e3779b1U);
    const float jitter = params.jitter;
    const float core = params.coreStrength;
    const float maxV = params.maxSpeed;

    const ShapeField* field = shape.enabled && shapeField_.builtId() == shape.id ? &shapeField_ : nullptr;
    const float shScale = std::max(shape.size, 0.02f) * std::min(W, H) * 0.5f;
    const float shCos = std::cos(shape.angle), shSin = std::sin(shape.angle);
    const float shX = shape.x * W, shY = shape.y * H;
    const float shStrength = shape.strength;
    const float shFill = shape.filled ? 1.f : 0.f;  // 1 - force is damped inside the outline
    constexpr float kShapeRamp = 40.f;  // the force fades smoothly near the outline so particles don't jitter on the line
    auto work = [&](int begin, int end) {
    for (int i = begin; i < end; ++i) {
        const float xi = P[i].x, yi = P[i].y;
        const float* row = rulesLocal[P[i].type];
        const int cx = std::clamp(static_cast<int>(xi * invCW), 0, cols - 1);
        const int cy = std::clamp(static_cast<int>(yi * invCH), 0, rows - 1);
        float fx = 0.f, fy = 0.f;

        for (int oy = -1; oy <= 1; ++oy) {
            int ny = cy + oy;
            if (ny < 0 || ny >= rows) {
                if (!wrap) continue;
                ny = (ny + rows) % rows;
            }
            for (int ox = -1; ox <= 1; ++ox) {
                int nx = cx + ox;
                if (nx < 0 || nx >= cols) {
                    if (!wrap) continue;
                    nx = (nx + cols) % cols;
                }
                const int c = ny * cols + nx;
                for (int j = start[c]; j < start[c + 1]; ++j) {
                    if (j == i) continue;
                    float dx = P[j].x - xi, dy = P[j].y - yi;
                    if (wrap) {
                        if (dx > halfW) dx -= W; else if (dx < -halfW) dx += W;
                        if (dy > halfH) dy -= H; else if (dy < -halfH) dy += H;
                    }
                    const float d2 = dx * dx + dy * dy;
                    if (d2 >= r2 || d2 < 1e-6f) continue;
                    const float d = std::sqrt(d2);
                    const float f = kernel(d * invR, row[P[j].type], invBeta, invOMB, beta, core) / d;
                    fx += f * dx;
                    fy += f * dy;
                }
            }
        }

        if (field) {
            const float dx = xi - shX, dy = yi - shY;
            float vx, vy, inside;
            field->sample((shCos * dx + shSin * dy) / shScale, (-shSin * dx + shCos * dy) / shScale, vx, vy, inside);
            const float wx = (shCos * vx - shSin * vy) * shScale, wy = (shSin * vx + shCos * vy) * shScale;
            const float dist = std::sqrt(wx * wx + wy * wy);
            if (dist > 1e-3f) {
                const float g = std::min(dist / kShapeRamp, 1.f) * shStrength * (1.f - inside * shFill) / dist;
                fx += wx * g;
                fy += wy * g;
            }
        }

        P[i].vx = P[i].vx * friction + fx * accel;
        P[i].vy = P[i].vy * friction + fy * accel;

        const float spd2 = P[i].vx * P[i].vx + P[i].vy * P[i].vy;
        if (spd2 > maxV * maxV) {
            const float k = maxV / std::sqrt(spd2);
            P[i].vx *= k;
            P[i].vy *= k;
        }

        if (jitter > 0.f) {
            const uint32_t h = hash32(stepSeed + static_cast<uint32_t>(i) * 0x85ebca6bU);
            P[i].vx += (unitFloat(h) - 0.5f) * jitter * dt * 60.f;
            P[i].vy += (unitFloat(hash32(h)) - 0.5f) * jitter * dt * 60.f;
        }
    }
    };
    parallelFor(n, work);
}

void ParticleLife::integrate(float dt) {
    const bool wrap = params.walls == WallMode::Wrap;
    const float W = worldW_, H = worldH_;
    const float margin = params.wallMargin;
    const float wallAcc = params.wallStrength * 100.f * dt;
    const Rock rk = rock();
    const bool useRock = params.rock;
    const float rockMargin = 28.f;

    const bool ptr = pointer.active && pointer.strength != 0.f;
    const float halfW = W * 0.5f, halfH = H * 0.5f;
    const float ptrAcc = pointer.strength * 5200.f * dt;

    for (Particle& q : p_) {
        q.px = q.x;
        q.py = q.y;

        if (ptr) {
            float dx = pointer.x - q.x, dy = pointer.y - q.y;
            if (wrap) {
                if (dx > halfW) dx -= W; else if (dx < -halfW) dx += W;
                if (dy > halfH) dy -= H; else if (dy < -halfH) dy += H;
            }
            const float d = std::sqrt(dx * dx + dy * dy);
            if (d < pointer.radius && d > 1e-3f) {
                const float t = d / pointer.radius;
                const float k = ptrAcc * 4.f * t * (1.f - t) / d;
                q.vx += dx * k;
                q.vy += dy * k;
            }
        }

        if (useRock) {
            const float dx = q.x - rk.x, dy = q.y - rk.y;
            const float d = std::sqrt(dx * dx + dy * dy);
            if (d < rk.r + rockMargin && d > 1e-3f) {
                const float nx = dx / d, ny = dy / d;
                const float pen = (rk.r + rockMargin - d) / rockMargin;
                q.vx += nx * pen * wallAcc;
                q.vy += ny * pen * wallAcc;
                if (d < rk.r) {
                    q.x = rk.x + nx * rk.r;
                    q.y = rk.y + ny * rk.r;
                    const float vn = q.vx * nx + q.vy * ny;
                    if (vn < 0.f) {
                        q.vx -= 1.5f * vn * nx;
                        q.vy -= 1.5f * vn * ny;
                    }
                }
            }
        }

        if (wrap) {
            q.x += q.vx * dt;
            q.y += q.vy * dt;
            // px/py stay "before the jump"; rendering takes the shortest difference
            if (q.x < 0.f) q.x += W; else if (q.x >= W) q.x -= W;
            if (q.y < 0.f) q.y += H; else if (q.y >= H) q.y -= H;
        } else {
            if (q.x < margin) q.vx += (margin - q.x) / margin * wallAcc;
            else if (q.x > W - margin) q.vx -= (q.x - (W - margin)) / margin * wallAcc;
            if (q.y < margin) q.vy += (margin - q.y) / margin * wallAcc;
            else if (q.y > H - margin) q.vy -= (q.y - (H - margin)) / margin * wallAcc;

            q.x += q.vx * dt;
            q.y += q.vy * dt;
            // hard boundary as a safety net
            if (q.x < 0.f) { q.x = 0.f; q.vx = std::fabs(q.vx) * 0.4f; }
            else if (q.x > W) { q.x = W; q.vx = -std::fabs(q.vx) * 0.4f; }
            if (q.y < 0.f) { q.y = 0.f; q.vy = std::fabs(q.vy) * 0.4f; }
            else if (q.y > H) { q.y = H; q.vy = -std::fabs(q.vy) * 0.4f; }
        }
    }
}

void ParticleLife::step(float dt) {
    const auto t0 = std::chrono::steady_clock::now();

    if (morphing_) {
        const float k = 1.f - std::exp(-dt / std::max(morphTau_, 1e-3f));
        float maxDiff = 0.f;
        for (int a = 0; a < kMaxTypes; ++a)
            for (int b = 0; b < kMaxTypes; ++b) {
                const float d = target_[a][b] - rules_[a][b];
                rules_[a][b] += d * k;
                maxDiff = std::max(maxDiff, std::fabs(d));
            }
        if (maxDiff < 1e-3f) {
            std::copy(&target_[0][0], &target_[0][0] + kMaxTypes * kMaxTypes, &rules_[0][0]);
            morphing_ = false;
        }
    }

    if (shape.enabled) {
        if (shapeField_.builtId() != shape.id) shapeField_.build(shape.id);
        shape.angle = std::fmod(shape.angle + shape.spin * dt, 6.2831853f);
    }

    sortIntoCells();
    computeForces(dt);
    integrate(dt);
    ++stepCounter_;

    const auto t1 = std::chrono::steady_clock::now();
    stepUs_ = std::chrono::duration<float, std::micro>(t1 - t0).count();
}

}  // namespace gt

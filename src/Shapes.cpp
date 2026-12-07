#include "Shapes.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

namespace gt {
namespace {

constexpr float kPi = 3.14159265358979f;

struct Pt {
    float x, y;
};

struct Polyline {
    std::vector<Pt> pts;
    bool closed;
};

using Shape = std::vector<Polyline>;

Polyline circle(float cx, float cy, float r, int n = 128) {
    Polyline p{{}, true};
    for (int i = 0; i < n; ++i) {
        const float a = 2.f * kPi * static_cast<float>(i) / static_cast<float>(n);
        p.pts.push_back({cx + r * std::cos(a), cy + r * std::sin(a)});
    }
    return p;
}

Polyline polygon(std::initializer_list<Pt> pts) { return Polyline{std::vector<Pt>(pts), true}; }

// A curve given by a function of the parameter t ∈ [0, 1).
Polyline curve(int n, bool closed, const std::function<Pt(float)>& f) {
    Polyline p{{}, closed};
    const float div = static_cast<float>(closed ? n : n - 1);
    for (int i = 0; i < n; ++i) p.pts.push_back(f(static_cast<float>(i) / div));
    return p;
}

Polyline spiralArm(float phase) {
    return curve(200, false, [phase](float t) {
        const float r = 0.05f + 0.95f * t, a = phase + 2.f * kPi * 1.2f * t;
        return Pt{r * std::cos(a), r * std::sin(a)};
    });
}

// The screen y axis points down, so the "top" of shapes is negative y.
Shape makeShape(int id) {
    switch (id) {
        case 0:
            return {circle(0, 0, 1.f)};
        case 1:
            return {circle(0, 0, 1.f), circle(0, 0, 0.62f, 96), circle(0, 0, 0.28f, 64)};
        case 2:
            return {curve(160, true, [](float t) {
                const float a = 2.f * kPi * t;
                const float x = 16.f * std::pow(std::sin(a), 3.f);
                const float y = 13.f * std::cos(a) - 5.f * std::cos(2 * a) - 2.f * std::cos(3 * a) - std::cos(4 * a);
                return Pt{x / 17.f, -(y + 2.5f) / 17.f};
            })};
        case 3: {
            Polyline p{{}, true};
            for (int i = 0; i < 10; ++i) {
                const float r = (i % 2) ? 0.4f : 1.f, a = -kPi / 2 + kPi * static_cast<float>(i) / 5.f;
                p.pts.push_back({r * std::cos(a), r * std::sin(a)});
            }
            return {p};
        }
        case 4:
            return {spiralArm(0.f)};
        case 5:
            return {polygon({{0.f, -1.f}, {0.87f, 0.5f}, {-0.87f, 0.5f}})};
        case 6:
            return {polygon({{-0.75f, -0.75f}, {0.75f, -0.75f}, {0.75f, 0.75f}, {-0.75f, 0.75f}})};
        case 7:
            return {curve(200, true, [](float t) {
                const float a = 2.f * kPi * t, d = 1.f + std::sin(a) * std::sin(a);
                return Pt{std::cos(a) / d, std::sin(a) * std::cos(a) / d};
            })};
        case 8:
            return {curve(300, true, [](float t) {
                const float a = kPi * t, r = std::cos(5.f * a);
                return Pt{r * std::cos(a), r * std::sin(a)};
            })};
        case 9:
            return {curve(200, false, [](float t) {
                const float x = -1.f + 2.f * t;
                return Pt{x, 0.35f * std::sin(x * 3.f * kPi)};
            })};
        case 10: {
            Shape s{circle(0, 0, 1.f), circle(-0.35f, -0.3f, 0.12f, 32), circle(0.35f, -0.3f, 0.12f, 32)};
            s.push_back(curve(60, false, [](float t) {
                const float a = kPi * (0.15f + 0.7f * t);
                return Pt{0.55f * std::cos(a), 0.05f + 0.55f * std::sin(a)};
            }));
            return s;
        }
        case 11:
            return {spiralArm(0.f), spiralArm(kPi)};
        case 12: {
            constexpr float a = 0.28f, l = 0.95f;
            return {polygon({{-a, -l}, {a, -l}, {a, -a}, {l, -a}, {l, a}, {a, a}, {a, l}, {-a, l}, {-a, a}, {-l, a},
                             {-l, -a}, {-a, -a}})};
        }
        default:
            return {};
    }
}

constexpr const char* kNames[] = {"Circle", "Rings",  "Heart",   "Star",   "Spiral", "Triangle", "Square",
                                  "Infinity", "Flower", "Wave", "Smiley", "Galaxy", "Cross"};
constexpr const char* kNamesRu[] = {"Круг",   "Кольца",       "Сердце", "Звезда", "Спираль",
                                    "Треугольник", "Квадрат", "Бесконечность", "Цветок", "Волна",
                                    "Смайлик", "Галактика",   "Крест"};
constexpr int kShapeCount = static_cast<int>(sizeof(kNames) / sizeof(kNames[0]));
static_assert(sizeof(kNamesRu) / sizeof(kNamesRu[0]) == kShapeCount);

void nearestOnSegment(Pt a, Pt b, float px, float py, float& bestD2, float& bx, float& by) {
    const float ex = b.x - a.x, ey = b.y - a.y;
    const float len2 = ex * ex + ey * ey;
    float t = len2 > 1e-12f ? ((px - a.x) * ex + (py - a.y) * ey) / len2 : 0.f;
    t = std::clamp(t, 0.f, 1.f);
    const float qx = a.x + ex * t, qy = a.y + ey * t;
    const float d2 = (qx - px) * (qx - px) + (qy - py) * (qy - py);
    if (d2 < bestD2) {
        bestD2 = d2;
        bx = qx;
        by = qy;
    }
}

}  // namespace

int shapeCount() { return kShapeCount; }

const char* shapeName(int id, bool russian) {
    const int i = std::clamp(id, 0, kShapeCount - 1);
    return russian ? kNamesRu[i] : kNames[i];
}

// Accepts English and Russian names, so presets saved by older versions still load.
int shapeIdByName(const std::string& name) {
    for (int i = 0; i < kShapeCount; ++i)
        if (name == kNames[i] || name == kNamesRu[i]) return i;
    return -1;
}

void ShapeField::build(int shapeId) {
    id_ = std::clamp(shapeId, 0, kShapeCount - 1);
    const Shape shape = makeShape(id_);
    grid_.assign(static_cast<size_t>(kGrid) * kGrid, Node{0.f, 0.f, 0.f});

    for (int gy = 0; gy < kGrid; ++gy) {
        const float py = -kExtent + 2.f * kExtent * static_cast<float>(gy) / (kGrid - 1);
        for (int gx = 0; gx < kGrid; ++gx) {
            const float px = -kExtent + 2.f * kExtent * static_cast<float>(gx) / (kGrid - 1);
            float best = 1e30f, bx = 0.f, by = 0.f;
            bool inside = false;
            for (const Polyline& pl : shape) {
                const size_t n = pl.pts.size();
                const size_t segs = pl.closed ? n : n - 1;
                for (size_t i = 0; i < segs; ++i) {
                    const Pt a = pl.pts[i], b = pl.pts[(i + 1) % n];
                    nearestOnSegment(a, b, px, py, best, bx, by);
                    // even-odd rule: a ray to the right of the point
                    if (pl.closed && ((a.y > py) != (b.y > py)) && px < a.x + (py - a.y) / (b.y - a.y) * (b.x - a.x))
                        inside = !inside;
                }
            }
            grid_[static_cast<size_t>(gy) * kGrid + static_cast<size_t>(gx)] = Node{bx - px, by - py, inside ? 1.f : 0.f};
        }
    }
}

void ShapeField::sample(float x, float y, float& vx, float& vy, float& inside) const {
    if (grid_.empty()) {
        vx = vy = inside = 0.f;
        return;
    }
    // Outside the grid, take the nearest grid node: the target stays a point of the shape and the vector is recomputed.
    const float cx = std::clamp(x, -kExtent, kExtent), cy = std::clamp(y, -kExtent, kExtent);
    const float k = (kGrid - 1) / (2.f * kExtent);
    const float fx = (cx + kExtent) * k, fy = (cy + kExtent) * k;
    const int ix = std::min(static_cast<int>(fx), kGrid - 2), iy = std::min(static_cast<int>(fy), kGrid - 2);
    const float tx = fx - static_cast<float>(ix), ty = fy - static_cast<float>(iy);
    const Node* g = grid_.data() + static_cast<size_t>(iy) * kGrid + static_cast<size_t>(ix);
    const Node &n00 = g[0], &n10 = g[1], &n01 = g[kGrid], &n11 = g[kGrid + 1];
    auto lerp2 = [&](float a, float b, float c, float d) {
        return (a + (b - a) * tx) * (1.f - ty) + (c + (d - c) * tx) * ty;
    };
    const bool outside = cx != x || cy != y;
    vx = lerp2(n00.vx, n10.vx, n01.vx, n11.vx) + (cx - x);
    vy = lerp2(n00.vy, n10.vy, n01.vy, n11.vy) + (cy - y);
    inside = outside ? 0.f : lerp2(n00.inside, n10.inside, n01.inside, n11.inside);
}

}  // namespace gt

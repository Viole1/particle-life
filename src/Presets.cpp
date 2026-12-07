#include "Presets.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>

namespace gt {
namespace {

uint32_t mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(mix(seed ^ 0xa511e9b3U)) {}
    float next() {
        s = mix(s + 0x9e3779b9U);
        return static_cast<float>(s >> 8) * (1.f / 16777216.f);
    }
    float range(float a, float b) { return a + (b - a) * next(); }
};

constexpr Rgb hex(unsigned v) {
    return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f};
}

const Rgb kPalette[kMaxTypes] = {
    hex(0x5DE2D0),  // turquoise
    hex(0xFFBE70),  // amber
    hex(0xA396F8),  // lilac
    hex(0xD8E9EF),  // cool white
    hex(0xFF6F8E),  // coral
    hex(0x8EE35C),  // lime
    hex(0x5C9DFF),  // azure
    hex(0xF7E26B),  // lemon
};

Preset make(const char* name, const char* blurb, int types, int particles, float rmax, float beta, float force,
            float halfLife, WallMode walls, std::initializer_list<float> values) {
    Preset p{name, blurb, types, particles, rmax, beta, force, halfLife, walls, {}};
    auto it = values.begin();
    for (int a = 0; a < types; ++a)
        for (int b = 0; b < types; ++b) p.m[a][b] = *it++;
    return p;
}

// Cyclic chain: each type chases the next one and flees from the previous one.
Preset cycle(const char* name, const char* blurb, int types, int particles, float self, float chase, float flee,
             float rmax, float force, WallMode walls) {
    Preset p{name, blurb, types, particles, rmax, 0.3f, force, 0.04f, walls, {}};
    for (int a = 0; a < types; ++a) {
        p.m[a][a] = self;
        p.m[a][(a + 1) % types] = chase;
        p.m[a][(a + types - 1) % types] = flee;
    }
    return p;
}

Preset& localize(Preset& p, const char* nameRu, const char* blurbRu) {
    p.nameRu = nameRu;
    p.blurbRu = blurbRu;
    return p;
}

}  // namespace

const Rgb& paletteColor(int type) { return kPalette[std::clamp(type, 0, kMaxTypes - 1)]; }

const std::vector<Preset>& presets() {
    static const std::vector<Preset> list = [] {
        std::vector<Preset> v;
        v.push_back(make("Chase", "Turquoise chases amber, amber chases lilac.", 4, 3200, 90.f,
                         0.3f, 12.f, 0.04f, WallMode::Soft,
                         {+0.2f, +0.7f, -0.2f, 0.0f,    //
                          -0.6f, +0.3f, +0.2f, 0.0f,    //
                          +0.2f, 0.0f, +0.5f, -0.3f,    //
                          0.0f, +0.4f, -0.2f, +0.1f}));
        localize(v.back(), "Погоня", "Бирюза гонится за янтарём, янтарь за лиловым.");
        v.back().core = 5.f;
        v.push_back(cycle("Drift", "Slow swirling: the chain of chasers closes into rings.", 4, 3200, 0.25f, 0.45f,
                          -0.25f, 105.f, 9.f, WallMode::Soft));
        localize(v.back(), "Дрейф", "Медленное кружение: цепочка догонялок замыкается в кольца.");
        v.back().core = 4.f;
        v.push_back(make("Cells", "Colonies with a core and a shell that flow into one another.", 3, 2800, 80.f, 0.35f,
                         12.f, 0.04f, WallMode::Soft,
                         {+0.5f, +0.2f, -0.3f,   //
                          +0.1f, +0.35f, +0.3f,  //
                          +0.3f, -0.15f, +0.3f}));
        localize(v.back(), "Клетки", "Колонии с ядром и оболочкой, которые перетекают друг в друга.");
        v.back().beta = 0.42f;
        v.back().core = 3.f;
        v.push_back(make("Snakes", "Different types attract, the same type repels: crawling ribbons and chains.", 6, 3600,
                         85.f, 0.3f, 10.f, 0.04f, WallMode::Wrap,
                         {-0.15f, +0.55f, 0.0f, 0.0f, 0.0f, +0.35f,   //
                          +0.35f, -0.15f, +0.55f, 0.0f, 0.0f, 0.0f,   //
                          0.0f, +0.35f, -0.15f, +0.55f, 0.0f, 0.0f,   //
                          0.0f, 0.0f, +0.35f, -0.15f, +0.55f, 0.0f,   //
                          0.0f, 0.0f, 0.0f, +0.35f, -0.15f, +0.55f,   //
                          +0.55f, 0.0f, 0.0f, 0.0f, +0.35f, -0.15f}));
        localize(v.back(), "Змейки", "Разные виды притягиваются, свои отталкиваются: ползущие ленты и цепочки.");
        v.back().core = 3.f;
        v.push_back(make("Symbiosis", "Five types that stay in groups and swap partners.", 5, 3600, 90.f,
                         0.3f, 10.f, 0.04f, WallMode::Wrap,
                         {+0.3f, +0.4f, -0.3f, 0.0f, +0.15f,    //
                          +0.15f, +0.3f, +0.4f, -0.4f, 0.0f,    //
                          -0.4f, +0.1f, +0.3f, +0.45f, -0.2f,   //
                          0.0f, -0.3f, +0.15f, +0.3f, +0.4f,    //
                          +0.45f, 0.0f, -0.4f, +0.1f, +0.3f}));
        localize(v.back(), "Симбиоз", "Пять видов, которые держатся группами и обмениваются партнёрами.");
        v.back().beta = 0.42f;
        v.back().core = 3.f;
        v.push_back(cycle("Vortices", "Spirals and dashes on a torus without walls.", 8, 4200, 0.35f, 0.5f, -0.2f, 90.f,
                          11.f, WallMode::Wrap));
        localize(v.back(), "Вихри", "Спирали и рывки на торе без стен.");
        v.back().beta = 0.4f;
        v.back().core = 3.f;
        v.push_back(make("Heart", "A living mass holds a heart shape: play with the pull strength in the Shapes tab.", 3,
                         3000, 80.f, 0.35f, 12.f, 0.04f, WallMode::Soft,
                         {+0.5f, +0.2f, -0.3f,   //
                          +0.1f, +0.35f, +0.3f,  //
                          +0.3f, -0.15f, +0.3f}));
        localize(v.back(), "Сердце", "Живая масса держит форму сердца: поиграйте с силой притяжения во вкладке «Фигуры».");
        v.back().beta = 0.42f;
        v.back().core = 3.f;
        v.back().shape.enabled = true;
        v.back().shape.id = 2;
        v.push_back(cycle("Galaxy", "A swirling chain of chases on a rotating two-armed spiral.", 6, 1100, 0.35f,
                          0.5f, -0.2f, 90.f, 11.f, WallMode::Soft));
        localize(v.back(), "Галактика", "Вихревая цепочка погонь на вращающейся двурукавной спирали.");
        v.back().beta = 0.4f;
        v.back().core = 3.f;
        v.back().shape.enabled = true;
        v.back().shape.id = 11;
        v.back().shape.spin = 0.15f;
        v.back().shape.size = 1.f;
        v.back().shape.strength = 3.f;
        return v;
    }();
    return list;
}

void randomMatrix(float (&m)[kMaxTypes][kMaxTypes], int types, uint32_t seed) {
    Rng rng(seed);
    for (auto& row : m)
        for (float& x : row) x = 0.f;
    for (int a = 0; a < types; ++a)
        for (int b = 0; b < types; ++b) {
            float v = rng.range(-0.8f, 0.8f);
            if (a == b) v = rng.range(-0.1f, 0.8f);
            m[a][b] = v;
        }
}

void mutateMatrix(float (&m)[kMaxTypes][kMaxTypes], int types, uint32_t seed, float amount) {
    Rng rng(seed);
    for (int a = 0; a < types; ++a)
        for (int b = 0; b < types; ++b) m[a][b] = std::clamp(m[a][b] + rng.range(-amount, amount), -1.f, 1.f);
}

bool saveUserPresets(const std::string& path, const std::vector<Preset>& list) {
    std::ofstream out(std::filesystem::u8path(path), std::ios::trunc);
    if (!out) return false;
    out.imbue(std::locale::classic());
    out.precision(9);
    out << "# Glass Tide: user presets\n";
    for (const Preset& p : list) {
        const ShapeParams& s = p.shape;
        out << "[preset]\nname=" << p.name << "\ntypes=" << p.types << "\nparticles=" << p.particles
            << "\nrmax=" << p.rmax << "\nbeta=" << p.beta << "\nforce=" << p.force << "\nhalfLife=" << p.halfLife
            << "\ncore=" << p.core << "\nmaxSpeed=" << p.maxSpeed << "\njitter=" << p.jitter
            << "\nwalls=" << static_cast<int>(p.walls) << "\nshape=" << (s.enabled ? 1 : 0) << ' ' << shapeName(s.id)
            << "\nshapeParams=" << s.strength << ' ' << s.size << ' ' << s.x << ' ' << s.y << ' ' << s.angle << ' '
            << s.spin << ' ' << (s.filled ? 1 : 0) << "\nm=";
        for (int a = 0; a < p.types; ++a)
            for (int b = 0; b < p.types; ++b) out << (a || b ? " " : "") << p.m[a][b];
        out << "\n";
    }
    return static_cast<bool>(out);
}

std::vector<Preset> loadUserPresets(const std::string& path) {
    std::vector<Preset> result;
    std::ifstream in(std::filesystem::u8path(path));
    if (!in) return result;

    Preset cur{"", "", 4, 3200, 90.f, 0.3f, 12.f, 0.04f, WallMode::Soft, {}};
    cur.user = true;
    bool open = false;
    auto flush = [&] {
        if (open && !cur.name.empty()) result.push_back(cur);
    };

    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "[preset]") {
            flush();
            cur = Preset{"", "", 4, 3200, 90.f, 0.3f, 12.f, 0.04f, WallMode::Soft, {}};
            cur.user = true;
            open = true;
            continue;
        }
        const size_t eq = line.find('=');
        if (!open || eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq);
        std::istringstream v(line.substr(eq + 1));
        v.imbue(std::locale::classic());

        if (key == "name") cur.name = line.substr(eq + 1);
        else if (key == "types") { v >> cur.types; cur.types = std::clamp(cur.types, 2, kMaxTypes); }
        else if (key == "particles") { v >> cur.particles; cur.particles = std::clamp(cur.particles, 200, 20000); }
        else if (key == "rmax") v >> cur.rmax;
        else if (key == "beta") v >> cur.beta;
        else if (key == "force") v >> cur.force;
        else if (key == "halfLife") v >> cur.halfLife;
        else if (key == "core") v >> cur.core;
        else if (key == "maxSpeed") v >> cur.maxSpeed;
        else if (key == "jitter") v >> cur.jitter;
        else if (key == "walls") { int w = 0; v >> w; cur.walls = w == 1 ? WallMode::Wrap : WallMode::Soft; }
        else if (key == "shape") {
            int on = 0;
            std::string nm;
            v >> on;
            std::getline(v >> std::ws, nm);
            cur.shape.enabled = on != 0;
            cur.shape.id = std::max(shapeIdByName(nm), 0);
        } else if (key == "shapeParams") {
            ShapeParams& s = cur.shape;
            int filled = 0;
            v >> s.strength >> s.size >> s.x >> s.y >> s.angle >> s.spin >> filled;
            s.filled = filled != 0;
        } else if (key == "m") {
            for (int a = 0; a < kMaxTypes; ++a)
                for (int b = 0; b < kMaxTypes; ++b) cur.m[a][b] = 0.f;
            for (int a = 0; a < cur.types; ++a)
                for (int b = 0; b < cur.types; ++b) v >> cur.m[a][b];
        }
    }
    flush();
    return result;
}

}  // namespace gt

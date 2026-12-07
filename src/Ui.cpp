#include "Ui.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl2.h"

namespace gt::ui {
namespace {

constexpr float kMinScale = 0.75f;
constexpr float kMaxScale = 2.0f;
constexpr float kIdlePanelAlpha = 0.28f;

struct State {
    bool russian = false;
    float scale = 1.f;         // scale the fonts and style are currently built for
    float pendingScale = 1.f;  // value shown in the slider, applied once it is released
    float panelAlpha = 1.f;
    bool panelHot = false;     // the mouse is over the panel or the user is interacting with it
    ImGuiStyle baseStyle;      // unscaled style
    std::string settingsPath;
};
State g;

const char* tr(const char* en, const char* ru) { return g.russian ? ru : en; }
float S(float v) { return v * g.scale; }

void loadSettings() {
    if (g.settingsPath.empty()) return;
    std::ifstream in(std::filesystem::u8path(g.settingsPath));
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        if (key == "lang") g.russian = value == "ru";
        else if (key == "scale") g.scale = std::clamp(static_cast<float>(std::atof(value.c_str())), kMinScale, kMaxScale);
    }
    g.pendingScale = g.scale;
}

void saveSettings() {
    if (g.settingsPath.empty()) return;
    std::ofstream out(std::filesystem::u8path(g.settingsPath), std::ios::trunc);
    out << "lang=" << (g.russian ? "ru" : "en") << "\nscale=" << g.scale << "\n";
}

ImVec4 typeColor(int t, float a = 1.f) {
    const Rgb& c = paletteColor(t);
    return ImVec4(c.r, c.g, c.b, a);
}

void loadFont(ImGuiIO& io, float scale) {
    static const ImWchar ranges[] = {0x0020, 0x00FF, 0x0400, 0x052F, 0x2010, 0x2022, 0x2212, 0x2212, 0};
    const char* candidates[] = {"C:\\Windows\\Fonts\\segoeui.ttf", "C:\\Windows\\Fonts\\arial.ttf",
                                "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"};
    for (const char* path : candidates) {
        if (std::FILE* f = std::fopen(path, "rb")) {
            std::fclose(f);
            if (io.Fonts->AddFontFromFileTTF(path, 17.f * scale, nullptr, ranges)) return;
        }
    }
    ImFontConfig cfg;
    cfg.SizePixels = 13.f * scale;
    io.Fonts->AddFontDefault(&cfg);
}

void styleGlass() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 10.f;
    s.FrameRounding = 6.f;
    s.GrabRounding = 6.f;
    s.PopupRounding = 8.f;
    s.WindowPadding = ImVec2(14, 12);
    s.FramePadding = ImVec2(8, 4);
    s.ItemSpacing = ImVec2(8, 7);
    s.WindowBorderSize = 1.f;
    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.027f, 0.063f, 0.094f, 0.86f);
    c[ImGuiCol_Border] = ImVec4(0.36f, 0.89f, 0.82f, 0.22f);
    c[ImGuiCol_TitleBg] = ImVec4(0.03f, 0.08f, 0.11f, 1.f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.04f, 0.11f, 0.15f, 1.f);
    c[ImGuiCol_FrameBg] = ImVec4(0.09f, 0.16f, 0.21f, 0.9f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.13f, 0.24f, 0.30f, 0.95f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.16f, 0.30f, 0.36f, 1.f);
    c[ImGuiCol_SliderGrab] = ImVec4(0.36f, 0.89f, 0.82f, 0.9f);
    c[ImGuiCol_SliderGrabActive] = ImVec4(0.62f, 1.f, 0.94f, 1.f);
    c[ImGuiCol_CheckMark] = ImVec4(0.36f, 0.89f, 0.82f, 1.f);
    c[ImGuiCol_Button] = ImVec4(0.11f, 0.25f, 0.29f, 0.9f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.17f, 0.40f, 0.44f, 1.f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.25f, 0.58f, 0.60f, 1.f);
    c[ImGuiCol_Header] = ImVec4(0.11f, 0.25f, 0.29f, 0.8f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.17f, 0.40f, 0.44f, 0.9f);
    c[ImGuiCol_HeaderActive] = ImVec4(0.25f, 0.58f, 0.60f, 1.f);
    c[ImGuiCol_Text] = ImVec4(0.85f, 0.91f, 0.94f, 1.f);
    c[ImGuiCol_TextDisabled] = ImVec4(0.45f, 0.55f, 0.60f, 1.f);
}

void applyStyleScale() {
    ImGuiStyle& s = ImGui::GetStyle();
    s = g.baseStyle;
    s.ScaleAllSizes(g.scale);
}

// Rebuilds the font atlas and the style for a new scale. Must be called outside of a frame.
void applyScale(float scale) {
    g.scale = std::clamp(scale, kMinScale, kMaxScale);
    g.pendingScale = g.scale;
    ImGui_ImplOpenGL3_DestroyFontsTexture();
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    loadFont(io, g.scale);
    applyStyleScale();
    saveSettings();
}

void matrixEditor(App& app) {
    ParticleLife& sim = app.sim;
    const int n = sim.types();
    ImGui::TextDisabled("%s", tr("A row reacts to a column: + attracts, - repels", "Строка реагирует на столбец: + тянется, − убегает"));
    if (ImGui::BeginTable("matrix", n + 1, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadInnerX)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        for (int b = 0; b < n; ++b) {
            ImGui::TableSetColumnIndex(b + 1);
            ImGui::ColorButton(("##col" + std::to_string(b)).c_str(), typeColor(b),
                               ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop, ImVec2(S(48), S(10)));
        }
        for (int a = 0; a < n; ++a) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::ColorButton(("##row" + std::to_string(a)).c_str(), typeColor(a),
                               ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop, ImVec2(S(10), S(24)));
            for (int b = 0; b < n; ++b) {
                ImGui::TableSetColumnIndex(b + 1);
                float v = sim.ruleTarget(a, b);
                const float k = std::min(std::abs(v), 1.f);
                const ImVec4 bg = v >= 0 ? ImVec4(0.10f + 0.10f * k, 0.18f + 0.45f * k, 0.20f + 0.35f * k, 0.95f)
                                         : ImVec4(0.18f + 0.55f * k, 0.12f + 0.08f * k, 0.15f + 0.12f * k, 0.95f);
                ImGui::PushStyleColor(ImGuiCol_FrameBg, bg);
                ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(bg.x + 0.08f, bg.y + 0.08f, bg.z + 0.08f, 1.f));
                ImGui::SetNextItemWidth(S(48.f));
                if (ImGui::DragFloat(("##r" + std::to_string(a * 8 + b)).c_str(), &v, 0.004f, -1.f, 1.f, "%+.2f"))
                    sim.setRule(a, b, v);
                ImGui::PopStyleColor(2);
            }
        }
        ImGui::EndTable();
    }
}

bool slider(const char* label, float* v, float lo, float hi, const char* fmt = "%.2f") {
    ImGui::SetNextItemWidth(-S(150.f));
    return ImGui::SliderFloat(label, v, lo, hi, fmt);
}

// The panel fades out while it is not in use so it does not cover the scene.
void updatePanelAlpha(bool fadeWhenIdle) {
    const float target = (!fadeWhenIdle || g.panelHot) ? 1.f : kIdlePanelAlpha;
    const float k = std::min(ImGui::GetIO().DeltaTime * 8.f, 1.f);
    g.panelAlpha = fadeWhenIdle ? g.panelAlpha + (target - g.panelAlpha) * k : 1.f;
}

}  // namespace

void init(SDL_Window* window, SDL_GLContext ctx, const std::string& settingsPath) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    g.settingsPath = settingsPath;
    loadSettings();
    loadFont(io, g.scale);
    styleGlass();
    g.baseStyle = ImGui::GetStyle();
    applyStyleScale();
    ImGui_ImplSDL2_InitForOpenGL(window, ctx);
    ImGui_ImplOpenGL3_Init("#version 330 core");
}

void shutdown() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
}

void processEvent(const SDL_Event& e) { ImGui_ImplSDL2_ProcessEvent(&e); }
bool wantsMouse() { return ImGui::GetIO().WantCaptureMouse; }
bool wantsKeyboard() { return ImGui::GetIO().WantCaptureKeyboard; }

void newFrame() {
    if (g.pendingScale != g.scale && !ImGui::GetIO().MouseDown[0]) applyScale(g.pendingScale);
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame();
}

void render() {
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void drawFps(float fps) {
    char text[32];
    std::snprintf(text, sizeof text, "%.0f FPS", fps);
    const ImVec2 size = ImGui::CalcTextSize(text);
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::GetForegroundDrawList()->AddText(ImVec2(display.x - size.x - S(14.f), display.y - size.y - S(10.f)),
                                            IM_COL32(150, 160, 165, 110), text);
}

bool drawPanel(App& app, float fps, bool fadeWhenIdle) {
    bool shot = false;
    ParticleLife& sim = app.sim;
    VisualSettings& vs = app.vs;
    const bool ru = g.russian;

    updatePanelAlpha(fadeWhenIdle);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, g.panelAlpha);
    ImGui::SetNextWindowPos(ImVec2(16, 16), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(400, 0), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(0.86f);
    ImGui::Begin("Glass Tide", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize);

    ImGui::SetNextItemWidth(S(110.f));
    int lang = ru ? 1 : 0;
    if (ImGui::Combo("##lang", &lang, "English\0Русский\0")) {
        g.russian = lang == 1;
        saveSettings();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Interface language", "Язык интерфейса"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(S(110.f));
    ImGui::SliderFloat("##scale", &g.pendingScale, kMinScale, kMaxScale, "%.2fx");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", tr("Interface scale", "Масштаб интерфейса"));

    ImGui::TextDisabled(tr("%.0f FPS  ·  step %.2f ms (p95 %.2f)  ·  %d particles",
                           "%.0f FPS  ·  шаг %.2f мс (p95 %.2f)  ·  %d частиц"),
                        fps, app.stepAvgMs(), app.stepP95Ms(), sim.count());

    if (ImGui::Button(app.paused ? tr("Resume", "Продолжить") : tr("Pause", "Пауза"))) app.paused = !app.paused;
    ImGui::SameLine();
    if (ImGui::Button(tr("Restart", "Перезапуск"))) app.reset();
    ImGui::SameLine();
    if (ImGui::Button(tr("New seed", "Новый seed"))) app.newSeed();
    ImGui::SameLine();
    if (ImGui::Button(tr("Screenshot", "Скриншот"))) shot = true;
    ImGui::TextDisabled("seed %u", sim.seed());
    slider(tr("Time speed", "Скорость времени"), &app.speed, 0.1f, 3.f);

    // "###" keeps the header ID (and so its open state) stable across language changes.
    if (ImGui::CollapsingHeader((std::string(tr("Presets", "Пресеты")) + "###presets").c_str(),
                                ImGuiTreeNodeFlags_DefaultOpen)) {
        const int builtin = static_cast<int>(presets().size());
        for (int i = 0; i < builtin; ++i) {
            if (i % 3) ImGui::SameLine();
            const bool active = i == app.preset;
            if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.58f, 0.60f, 1.f));
            if (ImGui::Button(app.presetAt(i).label(ru).c_str(), ImVec2(S(120), 0))) app.applyPreset(i);
            if (active) ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", app.presetAt(i).description(ru).c_str());
        }
        slider(tr("Transition time, s", "Время перехода, с"), &app.morphSeconds, 0.f, 10.f, "%.1f");
        if (ImGui::Button(tr("Random matrix", "Случайная матрица"))) app.randomizeRules();
        ImGui::SameLine();
        if (ImGui::Button(tr("Shake", "Встряхнуть"))) app.mutateRules(0.35f);
        ImGui::Checkbox(tr("Live mode: rules drift on their own", "Живой режим: правила дрейфуют сами"), &app.evolve);
        if (app.evolve) slider(tr("Period, s", "Период, с"), &app.evolveInterval, 5.f, 120.f, "%.0f");

        ImGui::SeparatorText(tr("My presets", "Мои пресеты"));
        static char nameBuf[64] = "";
        static std::string status;
        ImGui::SetNextItemWidth(-S(110.f));
        ImGui::InputTextWithHint("##presetName", tr("New preset name", "Название нового пресета"), nameBuf,
                                 sizeof nameBuf);
        ImGui::SameLine();
        const bool hasName = nameBuf[0] != '\0';
        ImGui::BeginDisabled(!hasName);
        if (ImGui::Button(tr("Save", "Сохранить"), ImVec2(S(96), 0))) {
            const std::string name = nameBuf;
            status = app.saveUserPreset(name) ? std::string(tr("Saved: ", "Сохранено: ")) + name
                                              : tr("Could not write the presets file", "Не удалось записать файл пресетов");
        }
        ImGui::EndDisabled();
        if (!status.empty()) ImGui::TextDisabled("%s", status.c_str());

        int toDelete = -1;
        for (int i = builtin; i < app.presetCount(); ++i) {
            ImGui::PushID(i);
            const bool active = i == app.preset;
            if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.58f, 0.60f, 1.f));
            if (ImGui::Button(app.presetAt(i).name.c_str(), ImVec2(-S(36.f), 0))) {
                app.applyPreset(i);
                std::snprintf(nameBuf, sizeof nameBuf, "%s", app.presetAt(i).name.c_str());
            }
            if (active) ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) {
                const Preset& p = app.presetAt(i);
                ImGui::SetTooltip(tr("%d types, %d particles%s", "%d типов, %d частиц%s"), p.types, p.particles,
                                  p.shape.enabled ? tr(", with shape", ", с фигурой") : "");
            }
            ImGui::SameLine();
            if (ImGui::Button("×", ImVec2(S(28), 0))) toDelete = i;
            ImGui::PopID();
        }
        if (toDelete >= 0) {
            const std::string name = app.presetAt(toDelete).name;
            status = app.deleteUserPreset(toDelete) ? std::string(tr("Deleted: ", "Удалено: ")) + name
                                                    : tr("Could not write the presets file", "Не удалось записать файл пресетов");
        }
        if (app.presetCount() == builtin)
            ImGui::TextDisabled("%s", tr("Nothing here yet: set up a world and press \"Save\"",
                                         "Пока пусто: настройте мир и нажмите «Сохранить»"));
    }

    if (ImGui::CollapsingHeader((std::string(tr("Shapes", "Фигуры")) + "###shapes").c_str())) {
        ShapeParams& sh = sim.shape;
        ImGui::Checkbox(tr("Gather particles into a shape", "Собирать частицы в фигуру"), &sh.enabled);
        ImGui::SetNextItemWidth(-S(150.f));
        if (ImGui::BeginCombo(tr("Shape", "Фигура"), shapeName(sh.id, ru))) {
            for (int i = 0; i < shapeCount(); ++i)
                if (ImGui::Selectable(shapeName(i, ru), i == sh.id)) sh.id = i;
            ImGui::EndCombo();
        }
        slider(tr("Pull strength", "Сила притяжения"), &sh.strength, 0.f, 3.f);
        slider(tr("Size", "Размер"), &sh.size, 0.1f, 1.f);
        slider(tr("Position X", "Положение X"), &sh.x, 0.f, 1.f);
        slider(tr("Position Y", "Положение Y"), &sh.y, 0.f, 1.f);
        slider(tr("Rotation, rad", "Поворот, рад"), &sh.angle, 0.f, 6.283f);
        slider(tr("Spin, rad/s", "Вращение, рад/с"), &sh.spin, -2.f, 2.f);
        ImGui::Checkbox(tr("Fill (free inside the outline)", "Заливка (внутри контура свободно)"), &sh.filled);
        ImGui::TextDisabled("%s", tr("A weak pull gives a \"living\" shape, a strong one a crisp outline",
                                     "Слабая сила — «живая» фигура, сильная — чёткий контур"));
    }

    if (ImGui::CollapsingHeader((std::string(tr("Interaction matrix", "Матрица взаимодействий")) + "###matrix").c_str(),
                                ImGuiTreeNodeFlags_DefaultOpen))
        matrixEditor(app);

    if (ImGui::CollapsingHeader((std::string(tr("Physics", "Физика")) + "###physics").c_str())) {
        Params& p = sim.params;
        ImGui::SetNextItemWidth(-S(150.f));
        ImGui::SliderInt(tr("Particles", "Частиц"), &app.pendingCount, 200, 20000);
        ImGui::SetNextItemWidth(-S(150.f));
        ImGui::SliderInt(tr("Types", "Типов"), &app.pendingTypes, 2, kMaxTypes);
        if (app.pendingCount != sim.count() || app.pendingTypes != sim.types()) {
            if (ImGui::Button(tr("Apply (restart)", "Применить (перезапуск)"))) app.rebuild(app.pendingCount, app.pendingTypes);
        }
        slider(tr("Interaction radius", "Радиус взаимодействия"), &p.rmax, 30.f, 250.f, "%.0f");
        slider(tr("Repulsion zone", "Зона отталкивания"), &p.beta, 0.05f, 0.8f);
        slider(tr("Force", "Сила"), &p.forceScale, 1.f, 40.f, "%.1f");
        slider(tr("Core stiffness", "Жёсткость ядра"), &p.coreStrength, 1.f, 10.f, "%.1f");
        slider(tr("Speed cap", "Потолок скорости"), &p.maxSpeed, 40.f, 500.f, "%.0f");
        slider(tr("Speed half-life, s", "Полураспад скорости, с"), &p.frictionHalfLife, 0.005f, 0.5f, "%.3f");
        slider(tr("Thermal noise", "Тепловой шум"), &p.jitter, 0.f, 40.f, "%.1f");
        int walls = static_cast<int>(p.walls);
        ImGui::SetNextItemWidth(-S(150.f));
        if (ImGui::Combo(tr("Boundaries", "Границы"), &walls,
                         tr("Soft walls\0Torus (no walls)\0", "Мягкие стенки\0Тор (без стен)\0")))
            p.walls = static_cast<WallMode>(walls);
        ImGui::Checkbox(tr("Rock", "Камень"), &p.rock);
        slider(tr("Cursor: radius", "Курсор: радиус"), &sim.pointer.radius, 60.f, 500.f, "%.0f");
    }

    if (ImGui::CollapsingHeader((std::string(tr("Visuals", "Визуал")) + "###visuals").c_str())) {
        ImGui::Checkbox(tr("Trails", "Следы"), &vs.trails);
        slider(tr("Trail length, s", "Длина следа, с"), &vs.trailSeconds, 0.1f, 4.f);
        slider(tr("Trail brightness", "Яркость следа"), &vs.trailIntensity, 0.005f, 0.25f, "%.3f");
        slider(tr("Particle size", "Размер частиц"), &vs.particleSize, 1.f, 7.f);
        slider(tr("Particle halo", "Ореол частицы"), &vs.glow, 0.f, 3.f);
        slider(tr("Glow (bloom)", "Свечение (bloom)"), &vs.bloom, 0.f, 2.5f);
        slider(tr("Exposure", "Экспозиция"), &vs.exposure, 0.4f, 3.f);
        slider(tr("Caustics", "Каустики"), &vs.caustics, 0.f, 2.f);
        slider(tr("Vignette", "Виньетка"), &vs.vignette, 0.f, 1.2f);
    }

    ImGui::Separator();
    ImGui::TextDisabled("%s", tr("LMB - attract · RMB - repel · wheel - radius · MMB - shockwave",
                                 "ЛКМ — притянуть · ПКМ — оттолкнуть · колесо — радиус · СКМ — взрыв"));
    ImGui::TextDisabled("%s", tr("H - presentation mode · F - fullscreen · Space - pause · R - restart",
                                 "H — режим показа · F — полный экран · Пробел — пауза · R — рестарт"));
    ImGui::TextDisabled("%s", tr("1-9 - presets · N - new seed · M - random matrix · S - screenshot",
                                 "1–9 — пресеты · N — новый seed · M — случайная матрица · S — скриншот"));

    g.panelHot = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows |
                                        ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) ||
                 ImGui::IsAnyItemActive() ||
                 ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    ImGui::End();
    ImGui::PopStyleVar();
    return shot;
}

}  // namespace gt::ui

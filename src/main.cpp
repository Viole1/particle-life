#include <SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "App.hpp"
#include "GLLoader.hpp"
#include "Png.hpp"
#include "Renderer.hpp"
#include "Ui.hpp"


namespace {

struct Options {
    int width = 1600, height = 900;
    int preset = 0;
    int shape = -1;
    float shapeStrength = -1.f;
    int particles = 0;
    int frames = 0;
    long seed = -1;
    bool hideUi = false;
    bool fullscreen = false;
    std::string shot;
};

Options parseArgs(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--preset") o.preset = std::atoi(next());
        else if (a == "--shape") o.shape = std::atoi(next());
        else if (a == "--shape-strength") o.shapeStrength = static_cast<float>(std::atof(next()));
        else if (a == "--particles") o.particles = std::atoi(next());
        else if (a == "--frames") o.frames = std::atoi(next());
        else if (a == "--seed") o.seed = std::atol(next());
        else if (a == "--shot") o.shot = next();
        else if (a == "--hide-ui") o.hideUi = true;
        else if (a == "--fullscreen") o.fullscreen = true;
        else if (a == "--size") std::sscanf(next(), "%dx%d", &o.width, &o.height);
        else std::printf("Unknown option: %s\n", a.c_str());
    }
    return o;
}

std::string timestampName() {
    const std::time_t t = std::time(nullptr);
    char buf[64];
    std::strftime(buf, sizeof buf, "glasstide_%Y%m%d_%H%M%S.png", std::localtime(&t));
    return buf;
}

}  // namespace

int main(int argc, char** argv) {
    const Options opt = parseArgs(argc, argv);
    const bool headlessShot = !opt.shot.empty();


    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN;
    if (opt.fullscreen) flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_Window* window = SDL_CreateWindow("Glass Tide", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, opt.width,
                                          opt.height, flags);
    if (!window) {
        std::fprintf(stderr, "Window creation failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GLContext ctx = SDL_GL_CreateContext(window);
    if (!ctx) {
        std::fprintf(stderr, "OpenGL 3.3 context failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetSwapInterval(headlessShot ? 0 : 1);
    if (!gt::loadGL()) return 1;

    gt::Renderer renderer;
    if (!renderer.init()) return 1;
    gt::App app;
    std::string settingsPath;
    if (char* pref = SDL_GetPrefPath("GlassTide", "GlassTide")) {
        app.loadUserPresets(std::string(pref) + "presets.txt");
        settingsPath = std::string(pref) + "settings.txt";
        SDL_free(pref);
    }
    gt::ui::init(window, ctx, settingsPath);
    app.applyPreset(opt.preset);
    if (opt.shape >= 0) {
        app.sim.shape.enabled = true;
        app.sim.shape.id = std::min(opt.shape, gt::shapeCount() - 1);
        if (opt.shapeStrength >= 0.f) app.sim.shape.strength = opt.shapeStrength;
    }
    if (opt.seed >= 0) app.sim.configure(app.sim.count(), app.sim.types(), static_cast<uint32_t>(opt.seed));
    if (opt.particles > 0) {
        app.rebuild(opt.particles, app.sim.types());
        app.pendingCount = app.sim.count();
    }
    app.sim.snapTargetToRules();

    bool showUi = !opt.hideUi;
    bool running = true;
    bool pendingShot = false;
    bool mouseInside = true;
    int mouseX = 0, mouseY = 0;
    bool lmb = false, rmb = false;
    Uint64 lastMove = SDL_GetPerformanceCounter();
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());
    Uint64 prev = SDL_GetPerformanceCounter();
    float fps = 60.f;
    float time = 0.f;
    int frameCount = 0;
    bool cursorHidden = false;

    auto toggleFullscreen = [&]() {
        const bool fs = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0;
        SDL_SetWindowFullscreen(window, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
    };

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            gt::ui::processEvent(e);
            switch (e.type) {
                case SDL_QUIT: running = false; break;
                case SDL_WINDOWEVENT:
                    if (e.window.event == SDL_WINDOWEVENT_LEAVE) mouseInside = false;
                    if (e.window.event == SDL_WINDOWEVENT_ENTER) mouseInside = true;
                    break;
                case SDL_MOUSEMOTION:
                    mouseX = e.motion.x;
                    mouseY = e.motion.y;
                    lastMove = SDL_GetPerformanceCounter();
                    break;
                case SDL_MOUSEBUTTONDOWN:
                    if (gt::ui::wantsMouse()) break;
                    if (e.button.button == SDL_BUTTON_LEFT) lmb = true;
                    if (e.button.button == SDL_BUTTON_RIGHT) rmb = true;
                    if (e.button.button == SDL_BUTTON_MIDDLE) {
                        int ww, wh;
                        SDL_GetWindowSize(window, &ww, &wh);
                        app.sim.burst(e.button.x * app.sim.worldW() / static_cast<float>(ww),
                                      e.button.y * app.sim.worldH() / static_cast<float>(wh),
                                      app.sim.pointer.radius * 1.4f, 1400.f);
                    }
                    lastMove = SDL_GetPerformanceCounter();
                    break;
                case SDL_MOUSEBUTTONUP:
                    if (e.button.button == SDL_BUTTON_LEFT) lmb = false;
                    if (e.button.button == SDL_BUTTON_RIGHT) rmb = false;
                    break;
                case SDL_MOUSEWHEEL:
                    if (!gt::ui::wantsMouse())
                        app.sim.pointer.radius = std::clamp(app.sim.pointer.radius * (e.wheel.y > 0 ? 1.1f : 1.f / 1.1f),
                                                            60.f, 500.f);
                    break;
                case SDL_KEYDOWN: {
                    if (gt::ui::wantsKeyboard() || e.key.repeat) break;
                    const SDL_Keycode k = e.key.keysym.sym;
                    if (k == SDLK_ESCAPE) running = false;
                    else if (k == SDLK_SPACE) app.paused = !app.paused;
                    else if (k == SDLK_r) app.reset();
                    else if (k == SDLK_n) app.newSeed();
                    else if (k == SDLK_m) app.randomizeRules();
                    else if (k == SDLK_h) showUi = !showUi;
                    else if (k == SDLK_f || k == SDLK_F11) toggleFullscreen();
                    else if (k == SDLK_s) pendingShot = true;
                    else if (k == SDLK_t) app.vs.trails = !app.vs.trails;
                    else if (k >= SDLK_1 && k <= SDLK_9) app.applyPreset(k - SDLK_1);
                    break;
                }
                default: break;
            }
        }

        int dw, dh, ww, wh;
        SDL_GL_GetDrawableSize(window, &dw, &dh);
        SDL_GetWindowSize(window, &ww, &wh);
        if (dw <= 0 || dh <= 0) {
            SDL_Delay(50);
            continue;
        }
        renderer.resize(dw, dh);
        app.sim.resizeWorld(gt::ParticleLife::kWorldHeight * static_cast<float>(dw) / static_cast<float>(dh),
                            gt::ParticleLife::kWorldHeight);

        const Uint64 now = SDL_GetPerformanceCounter();
        float dt = headlessShot ? gt::App::kStep : static_cast<float>(static_cast<double>(now - prev) / freq);
        prev = now;
        if (!headlessShot) fps += (1.f / std::max(dt, 1e-4f) - fps) * 0.05f;
        time += dt;

        const double idle = static_cast<double>(now - lastMove) / freq;
        const bool overUi = showUi && gt::ui::wantsMouse();
        gt::Pointer& ptr = app.sim.pointer;
        ptr.x = static_cast<float>(mouseX) * app.sim.worldW() / static_cast<float>(ww);
        ptr.y = static_cast<float>(mouseY) * app.sim.worldH() / static_cast<float>(wh);
        ptr.active = (lmb || rmb) && !overUi;
        ptr.strength = lmb ? 1.f : (rmb ? -1.3f : 0.f);

        app.update(dt);

        gt::FrameInfo fi;
        fi.alpha = app.alpha;
        fi.frameDt = dt;
        fi.time = time;
        fi.showCursor = mouseInside && !overUi && (idle < 3.0 || ptr.active) && !headlessShot;
        fi.cursorMode = ptr.active ? (lmb ? 1 : -1) : 0;
        renderer.render(app.sim, app.vs, fi);

        const bool hideCursor = !showUi && idle > 2.5 && !ptr.active;
        if (hideCursor != cursorHidden) {
            SDL_ShowCursor(hideCursor ? SDL_DISABLE : SDL_ENABLE);
            cursorHidden = hideCursor;
        }

        const bool wantShotNow = pendingShot;
        pendingShot = false;
        if (wantShotNow && !headlessShot) {
            // screenshot without the UI
            const std::string name = timestampName();
            if (gt::writePng(name, renderer.width(), renderer.height(), renderer.readFramebuffer()))
                std::printf("Saved %s\n", name.c_str());
        }

        if (!headlessShot) {
            gt::ui::newFrame();
            if (showUi && gt::ui::drawPanel(app, fps)) pendingShot = true;
            gt::ui::drawFps(fps);
            gt::ui::render();
        }

        ++frameCount;
        if (headlessShot) {
            if (frameCount >= std::max(opt.frames, 1)) {
                for (int pass = 0; showUi && pass < 2; ++pass) {  // an auto-sized ImGui window is hidden on its first frame
                    gt::ui::newFrame();
                    gt::ui::drawPanel(app, 60.f, false);
                    gt::ui::render();
                }
                const bool ok = gt::writePng(opt.shot, renderer.width(), renderer.height(), renderer.readFramebuffer());
                std::printf("%s %s  step avg %.2f ms, p95 %.2f ms, %d particles\n", ok ? "Saved" : "FAILED", opt.shot.c_str(),
                            app.stepAvgMs(), app.stepP95Ms(), app.sim.count());
                break;
            }
        } else {
            SDL_GL_SwapWindow(window);
        }
    }

    gt::ui::shutdown();
    renderer.shutdown();
    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

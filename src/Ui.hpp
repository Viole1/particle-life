#pragma once
#include <SDL.h>

#include <string>

#include "App.hpp"

namespace gt::ui {

// settingsPath stores the interface language and scale; it may be empty to disable persistence.
void init(SDL_Window* window, SDL_GLContext ctx, const std::string& settingsPath);
void shutdown();
void processEvent(const SDL_Event& e);
bool wantsMouse();
bool wantsKeyboard();
void newFrame();
// Draws the settings panel. Returns true if the screenshot button was pressed.
// With fadeWhenIdle the panel becomes translucent while the mouse is not over it.
bool drawPanel(App& app, float fps, bool fadeWhenIdle = true);
// A subtle FPS counter in the bottom-right corner; drawn independently of the panel.
void drawFps(float fps);
void render();

}  // namespace gt::ui

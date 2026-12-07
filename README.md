# Glass Tide

An interactive Particle Life simulation written in C++17
with SDL2, OpenGL 3.3 and Dear ImGui. Thousands of particles of several types attract and repel each other according
to an editable interaction matrix, forming colonies, chasing each other and dispersing, all rendered with glowing
trails and bloom.

## Features

- Real-time simulation of up to 20,000 particles and 8 particle types.
- Editable `rules[A][B]` interaction matrix with smooth transitions between matrices.
- "Live mode": the rules slowly drift on their own, so the world never settles.
- Built-in presets plus user presets saved to a plain-text file.
- Shapes: particles are gently pulled toward an outline (circle, rings, heart, star, spiral, galaxy, smiley, ...).
- Soft walls or a wrap-around torus, an obstacle "rock", and mouse interaction (attract, repel, shockwave).
- Visuals: interpolation between steps, trails, particle halo, bloom, caustics, vignette.
- Deterministic by seed; PNG screenshots without the UI.

## Build

Requirements: CMake ≥ 3.20, a C++17 compiler and internet access (SDL2 and Dear ImGui are fetched with
`FetchContent`).

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
build\GlassTide.exe            # with a Visual Studio generator: build\Release\GlassTide.exe
```

## Controls

| Input | Action |
| :--- | :--- |
| LMB / RMB | attract / repel particles with the cursor |
| Mouse wheel | cursor radius |
| MMB | shockwave |
| `H` | presentation mode (hides the panel and the cursor) |
| `F` / `F11` | fullscreen |
| `Space` / `R` / `N` | pause / restart with the same seed / new seed |
| `1`–`9` | presets (built-in first, then user presets) |
| `M` | random matrix with a smooth transition |
| `T` | toggle trails |
| `S` | screenshot without the UI (PNG saved next to the executable) |
| `Esc` | quit |

## Settings panel

The panel is available in English and Russian (language selector in its top-left corner) and can be scaled with the
slider next to it (0.75x–2x). While the mouse is not over the panel it becomes translucent so it does not cover the
scene. The language and scale are remembered in `%APPDATA%\GlassTide\GlassTide\settings.txt`.

A small gray FPS counter is always shown in the bottom-right corner, even in presentation mode (`H`).

- **Presets**: pick a preset, randomize or shake the matrix, enable live mode.
- **Shapes**: choose a shape and set its pull strength, size, position, rotation, spin and fill.
  A weak pull gives a "living" shape, a strong one gives a crisp outline.
- **Interaction matrix**: the row type reacts to the column type; positive values attract, negative values repel.
- **Physics**: particle and type counts, interaction radius, repulsion zone, force, core stiffness,
  speed cap, friction, thermal noise, walls or torus, rock, cursor radius.
- **Visuals**: trails, particle size and halo, bloom, exposure, caustics, vignette.

### User presets

In the "My presets" section, enter a name and press "Save". The matrix, physics,
particle and type counts and shape settings are stored. Saving under an existing name overwrites that preset,
and "×" deletes it.

Presets live in `%APPDATA%\GlassTide\GlassTide\presets.txt`, a plain-text file with `[preset]` blocks of `key=value`
lines that can be edited by hand.

## Command-line options

| Option | Description |
| :--- | :--- |
| `--preset N` | start with preset N |
| `--shape N` | enable shape N |
| `--shape-strength X` | shape pull strength |
| `--particles N` | particle count |
| `--seed N` | random seed |
| `--size WxH` | window size |
| `--fullscreen` | start in fullscreen |
| `--hide-ui` | start in presentation mode |
| `--shot out.png --frames N` | run N simulation steps, save a screenshot and exit |

The `GT_THREADS` environment variable sets the number of simulation threads (up to 4).

## Project structure

- `src/ParticleLife.*`: the simulation engine. Fixed 1/60 s step, spatial grid with counting sort, a custom thread
  pool whose threads sleep between steps, soft walls or torus, rock obstacle, determinism by seed. It knows nothing
  about rendering.
- `src/Presets.*`: built-in presets, the color palette, reading and writing user presets.
- `src/Shapes.*`: shape outlines and the "vector to the nearest outline point" field (computed once per shape).
- `src/Renderer.*`: the OpenGL 3.3 renderer with interpolation, trail accumulation buffer, bloom, caustics and vignette.
- `src/App.*`, `src/Ui.*`, `src/main.cpp`: application state, the ImGui panel, the main loop and input.

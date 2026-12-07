# ESP32 Slime

A small Arduino library for smooth, squishy 2D bodies, with an M5StickC Plus demo and an interactive PC simulator.

<p align="center">
  <img src="docs/images/demo.gif" alt="A soft slime falls, squashes, bounces and changes material as the simulated device tilts" width="300">
</p>

![Platform](https://img.shields.io/badge/platform-ESP32-orange)
![Framework](https://img.shields.io/badge/framework-Arduino-00979D)
[![License](https://img.shields.io/badge/license-AGPL--3.0-blue)](LICENSE)

The physics is independent of Arduino and the display. Each body uses a fixed ring of particles, elastic constraints and an area constraint. The demo turns the outline into a glossy blob that responds to gravity, stretches when dragged and rebounds from the walls.

## Features

- **Smooth animation:** fixed 125 Hz physics, interpolated positions and a cubic outline with 96 samples.
- **Predictable cost:** 32 particles, six solver passes and no heap allocation in the physics or renderer.
- **Three materials:** soft slime, firmer jelly and bouncy rubber; switch without resetting the body.
- **Interaction:** impulses, wall contacts, friction and surface grabbing.
- **Portable rendering:** optional canvas template using RGB565 horizontal spans, lines and circles.
- **Shared ESP32/PC code:** the simulator runs the actual library, renderer and Arduino demo.

## Installation: Arduino IDE

1. Install **esp32 by Espressif Systems** in Boards Manager. The local verification target is core **4.0.0**. Its boards URL is `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
2. Generate the local library archive with `powershell -ExecutionPolicy Bypass -File tools/package.ps1`, or use the supplied `dist/ESP32-Slime-0.1.0.zip`.
3. In Arduino IDE, choose **Sketch → Include Library → Add .ZIP Library**, and select that archive.
4. For the display demo, install **M5Unified 0.3.1** and **M5GFX 0.3.1** in Library Manager. These are the versions used for verification. The physics-only example needs neither library.
5. Select **Tools → Board → esp32 → M5StickCPlus**, then choose the device's serial port.
6. Open **File → Examples → ESP32 Slime → SlimeDemo** and upload it.

Alternatively, copy this project's `src/`, `examples/`, `library.properties`, `keywords.txt` and `LICENSE` into `Documents/Arduino/libraries/ESP32-Slime/`. The supplied `ESP32-Clothes/` reference folder is not part of the library package.

## Quick start

This is a complete physics-only sketch; the [Minimal example](examples/Minimal/Minimal.ino) also prints serial diagnostics. Coordinates can be pixels or another consistent unit; velocity is units/second and acceleration is units/second².

```cpp
#include <Slime.h>

slime::Body body;
uint32_t previousTime = 0;

void setup() {
    body.begin({64, 45}, 28, {0, 0, 128, 200});
    body.setMaterial(slime::Material::Slime());
    previousTime = millis();
}

void loop() {
    const uint32_t now = millis();
    body.advance((now - previousTime) * 0.001f, {0, 500});
    previousTime = now;
    // Use body.renderPoint(i) in your own drawing code.
    delay(1);
}
```

Call `begin()` with a circle that fits completely inside the bounds and check its return value. Creating several `Body` instances gives independent bodies; contacts between bodies are not implemented.

For a display, include `SlimeRenderer.h` and call `renderer.draw(canvas, body)` before presenting your canvas. [SlimeApp.cpp](examples/SlimeDemo/SlimeApp.cpp) shows the complete buffered drawing path. The default face can be disabled with the fourth `draw()` argument.

## How it works

Each of the 32 boundary particles stores a position and its previous position. Every 8 ms, damped Verlet integration applies gravity:

```text
displacement = (position - previous) × damping + acceleration × dt²
next = position + displacement
```

Six alternating passes relax adjacent distances and softer two-hop bending distances. A global area constraint pushes particles along the area gradient, resisting collapse when the body hits a wall. Wall projection keeps the contour inside the box; restitution and tangential friction control rebound and sliding. A grabbed surface node follows its clamped target.

Rendering blends the last two solved positions using the remaining fractional physics time. A Catmull–Rom curve samples the ring three times per edge. A scanline fill shades the contour with a small RGB565 palette and a clipped highlight. The M5 demo draws into one persistent full-screen sprite and presents it once per frame.

This is an approximate **2D soft-body model**. It does not simulate fluid particles, merging, splitting, self-collision, body-to-body collisions or physical 3D volume. Area preservation is approximate during contacts. Extreme dragging can fold or intersect the contour. The renderer uses an even-odd fill for such outlines.

| Soft slime | Jelly | Rubber |
|---|---|---|
| ![Soft green slime](docs/images/slime.png) | ![Aqua jelly](docs/images/jelly.png) | ![Amber rubber](docs/images/rubber.png) |

All images are generated by the simulator at real simulation speed. The orange device case is illustrative.

## Demo controls

| Input | Action |
|---|---|
| Tilt | Change gravity in the display plane |
| Button A | Launch opposite the current gravity direction |
| Button B | Cycle Slime → Jelly → Rubber without rebuilding the body |
| Serial monitor, 115200 baud | Read the measured rendered FPS once a second |

Portrait IMU mapping is `screen X = -accelerometer X`, `screen Y = +accelerometer Y`. If the IMU cannot be read, the last reading is retained, initially upright gravity. Axis signs need checking on the real device and on other boards.

## Performance and hardware

| Target | Verification |
|---|---|
| Windows PC, MSVC 19.44, Release | Physics, sketch controls, image export and native viewer build verified |
| M5StickC Plus, ESP32 core 4.0.0 | Both examples compile; SlimeDemo uses M5Unified/M5GFX 0.3.1; no hardware test or FPS measurement yet |
| Other ESP32/M5Stack boards | Not verified or advertised as supported |

Animation smoothness is the main design constraint. Physics work is bounded to eight steps after a stall. Input smoothing depends on elapsed time. The contour and physics arrays stay in fixed storage. Rendering uses horizontal spans rather than evaluating a field for every screen pixel.

The demo limits presentation to one frame per 16 ms, an upper limit of 62.5 fps. **This is not a measured ESP32 frame rate.** SPI transfer time, display resolution, CPU clock and other application work determine the actual result. The serial FPS counter includes the real drawing and display transfers.

Verified SlimeDemo build: **511,199 bytes flash**, **28,644 bytes static RAM**. The screen canvas consumes additional runtime heap memory.

Verified Minimal build: **295,745 bytes flash**, **24,064 bytes static RAM**, without M5Unified or M5GFX.

On the verified x64 build, `sizeof(slime::Body)` is **840 bytes**; the ESP32 ABI can differ. The Plus's 135 × 240 RGB565 canvas uses **64,800 bytes** of runtime heap, allocated once in `begin()`. Canvas failure displays an error. The renderer uses temporary stack arrays, not heap allocations. `setMaterial()`, `advance()` and `draw()` do not grow any containers.

The Release PC benchmark measured about **0.14 ms per frame** over 10,000 frames for shared physics, rasterization and fake display copying. It excludes the OS viewer, GIF encoding and real SPI transfers; it cannot predict ESP32 FPS.

## API

All types below live in namespace `slime`. Indices wrap modulo `Body::NodeCount`.

| Method / type | Purpose |
|---|---|
| `Vec2 {x, y}` | Position, velocity or acceleration |
| `Bounds {left, top, right, bottom}` | Axis-aligned collision box |
| `bool Body::begin(Vec2 center, float radius, Bounds bounds)` | Reset the circle and clock; invalid inputs return false without changing the existing body |
| `void advance(float seconds, Vec2 acceleration)` | Accumulate real elapsed seconds and run bounded fixed physics steps |
| `void impulse(Vec2 velocityChange)` | Apply the same velocity change to all surface nodes |
| `void setMaterial(Material material)` | Change elasticity, damping and contacts while preserving positions |
| `const Material& material() const` | Current sanitized settings |
| `Vec2 position(size_t node) const` | Current physics position |
| `Vec2 renderPoint(size_t node) const` | Interpolated position, intended for drawing |
| `Vec2 center() const`, `Vec2 renderCenter() const` | Mean of physical or interpolated surface positions |
| `float area() const`, `float restArea() const` | Signed current area and initial target area |
| `float interpolation() const` | Fraction between the last two fixed states, in [0, 1) |
| `bool grab(Vec2 target, float reach)` | Grab the nearest surface node within reach; false leaves any existing grab unchanged |
| `void drag(Vec2 target)`, `void release()` | Move the grabbed target / release it |
| `bool isGrabbed() const`, `bool ready() const`, `Bounds bounds() const` | State queries |
| `Material::Slime()`, `Jelly()`, `Rubber()` | Presets |
| `Renderer::draw(canvas, body, color, face)` | Draw the body; defaults to `Color::Lime` and `face = true` |

The optional renderer expects `width()`, `height()`, `drawFastHLine()`, `drawLine()`, `fillCircle()` and `drawPixel()` with M5Canvas-compatible signatures. Other palettes are `Renderer::Color::Aqua` and `Amber`.

## Configuration

`Material` is a small value type with these settings, all clamped to [0, 1]. Non-finite values use the soft material defaults.

| Setting | Slime | Jelly | Rubber | Effect |
|---|---|---|---|---|
| `edge` | 0.20 | 0.52 | 0.88 | Adjacent distance correction per iteration |
| `bend` | 0.035 | 0.11 | 0.28 | Two-hop distance correction |
| `damping` | 0.998 | 0.9985 | 0.999 | Retained velocity per 8 ms step |
| `bounce` | 0.30 | 0.48 | 0.72 | Reflected normal displacement on contact |
| `friction` | 0.035 | 0.025 | 0.018 | Tangential displacement loss on contact |

The demo's [Config.h](examples/SlimeDemo/Config.h) sets the 16 ms render interval, 2.9 screen heights/s² gravity, IMU filter response and initial radius. `Body::NodeCount`, `StepSeconds` and `SolverIterations` are compile-time settings in [Slime.h](src/Slime.h); changing them changes material behavior and CPU cost together.

`advance()` ignores negative or non-finite elapsed time and non-finite acceleration. It caps time at 64 ms and bounds acceleration to 100 times the box's largest dimension per second². `impulse()` caps each velocity component to four times that dimension per second. These limits prevent a stalled application or sensor spike from injecting unbounded work or motion; this model still expects ordinary display-scale coordinates.

## Examples and verification

| Example | Dependencies | Purpose |
|---|---|---|
| [Minimal](examples/Minimal/Minimal.ino) | ESP32 Arduino core | Physics and serial diagnostics without a display |
| [SlimeDemo](examples/SlimeDemo/SlimeDemo.ino) | M5Unified, M5GFX | Buffered rendering, tilt, jumping and material switching |

Build directly from this checkout:

```powershell
arduino-cli compile --fqbn esp32:esp32:m5stack_stickc_plus --library . examples/SlimeDemo
arduino-cli compile --fqbn esp32:esp32:m5stack_stickc_plus --library . examples/Minimal
```

## PC simulator

Double-click [Simulate.cmd](Simulate.cmd) on Windows. The launcher builds the viewer with CMake and Visual Studio 2022 if needed.

- **Left/Right:** rotate gravity; **Up/Down:** upright / upside down.
- **A:** jump; **B:** material; **R:** restart.
- **Left mouse drag:** stretch a surface point.
- **Space:** pause; **Esc:** close.

To regenerate the GIF/PNGs and run the automated checks:

```powershell
.\tools\simulator\run.ps1 -ExportImages -Check
```

The physics suite covers rest stability, time partitioning, bounds, interpolation, invalid inputs, grabbing and 12 simulated minutes of rotating gravity with impacts across the three materials. The observed worst area error was **0.48%** in that specific test; it is not a bound for arbitrary inputs. A second suite checks the real sketch's button edges, material cycle, impulse, catch-up limit and unsigned clock rollover.

See [simulator instructions](tools/simulator/README.md) for manual builds, image exports and benchmarking. Export and physics are portable C++17; the interactive viewer uses Windows APIs. Linux and macOS have not been tested.

## Structure

```text
src/                     Physics library and optional canvas renderer
examples/Minimal/        Physics-only Arduino example
examples/SlimeDemo/      M5Unified demo, configuration and app
tools/simulator/         Native viewer, hardware substitutes and encoders
tools/tests/             Physics regression checks
tools/package.ps1        Build an Arduino-installable ZIP
docs/images/             Generated visual assets
```

The supplied `ESP32-Clothes/` folder remains untouched as a local reference and is excluded from Git and packaged archives. The physics and slime renderer are new; only PC simulator infrastructure was reused. Nothing has been published.

## License

[AGPL-3.0-or-later](LICENSE). See [third-party attribution](THIRD_PARTY.md) for reused simulator infrastructure and the Adafruit bitmap font's BSD license.

Made by [Luis Llamas](https://www.luisllamas.es).

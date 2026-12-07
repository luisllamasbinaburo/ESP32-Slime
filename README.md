# ESP32 Slime

A small Arduino library for smooth, squishy 2D soft bodies, with an M5StickC Plus demo and a PC simulator.

<p align="center">
  <img src="docs/images/demo.gif" alt="A slime with a face falls, splats, slides as the device tilts, jumps and changes into jelly and rubber" width="300">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/platform-ESP32-orange" alt="Platform: ESP32">
  <img src="https://img.shields.io/badge/device-M5StickC_Plus-FF6A13" alt="Device: M5StickC Plus">
  <img src="https://img.shields.io/badge/framework-Arduino-00979D" alt="Framework: Arduino">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-blue" alt="License: AGPL-3.0"></a>
</p>

Tilt the device and a glossy little slime slides, splats against the walls and wobbles back into shape. It breathes, blinks, looks where it is going and pulls a face when it gets squashed. Each body is a ring of 32 particles held together by elastic constraints and an area constraint, so it keeps its volume when it hits something. The physics knows nothing about Arduino or the display: the same code runs on the ESP32 and in the PC simulator that made the GIF above.

## Features

- **Smooth animation:** fixed 125 Hz physics, interpolated rendering and a cubic outline with 96 samples.
- **Glossy look:** every scanline is lit as a slice of a sphere that follows the deformed outline, with a specular glint and a glowing lower rim.
- **Character:** the face blinks, follows the motion, gets surprised at speed and squints when squashed. The body breathes gently and swells when it changes material.
- **Splashes:** hard impacts are reported by the physics; the demo turns them into droplets.
- **Predictable cost:** 32 particles, six solver passes, no heap allocation in the physics or the renderer.
- **Three materials:** soft slime, firmer jelly and bouncy rubber, switchable without resetting the body.
- **Interaction:** impulses, wall contacts with bounce and friction, volume changes and grabbing a surface point.
- **Portable renderer:** optional canvas template that draws with RGB565 horizontal spans, lines and circles.
- **PC simulator:** runs the real library and demo sketch, exports the GIF/PNGs and runs regression tests.

## How it works

Each of the 32 boundary particles stores its position and its previous position. Every 8 ms a damped Verlet step applies gravity:

```text
displacement = (position - previous) × damping + acceleration × dt²
next = position + displacement
```

<p align="center">
  <img src="docs/images/structure.png" alt="The slime resting on the floor with its 32 particles and the edge constraints between them" width="440">
</p>

Then six alternating passes relax the constraints:

- **Edges** keep adjacent particles at their rest distance.
- **Bending** keeps particles two steps apart at a softer rest distance, so the outline stays rounded.
- **Area** pushes every particle along the area gradient. This is what stops the slime collapsing flat when it lands.
- **Walls** project particles back inside the box, with restitution for the bounce and tangential friction for sliding. The hardest hit of each frame is kept, so the demo can splash.

Changing the target area by a few percent, with the rest lengths scaled to match, is enough to make the slime breathe or pop.

To draw, the renderer blends the last two physics states with the leftover frame time, so the motion stays smooth whatever the frame rate. A Catmull–Rom curve turns the 32 points into a 96-point outline. A scanline fill then treats each horizontal span as a slice of a sphere stretched to the current shape: the normal at each pixel gives diffuse light from the upper left, a glow along the lower rim and a sharp specular glint, quantized to a 16-tone palette. Pixels with the same tone are drawn as one line, so the cost stays low. The demo draws into one full-screen sprite and pushes it once per frame.

The same drop, at the flattest moment of each material:

<p align="center">
  <img src="docs/images/materials.png" alt="Soft slime, jelly and rubber at their flattest moment after the same drop; the soft slime spreads the most" width="744">
</p>

It is an approximate 2D soft-body model: no fluid, merging, splitting, self-collision or collisions between bodies. Extreme dragging can fold the outline; the renderer then uses an even-odd fill.

## Hardware

| Device | Status |
|---|---|
| M5StickC Plus | ✅ Tested on hardware |

The `Minimal` example only needs the ESP32 Arduino core. The `SlimeDemo` example uses [M5Unified](https://github.com/m5stack/M5Unified) and sizes itself from the display, so other M5Stack devices should work too, but they are not compiled or tested.

## Demo controls

| Input | Action |
|---|---|
| Tilt | Moves gravity in the screen plane |
| Button A | Jump, opposite to the current gravity |
| Button B | Cycle Soft → Jelly → Rubber |
| Serial monitor (115200 baud) | Prints the rendered FPS once a second |

## Getting started (Arduino IDE)

1. In **File → Preferences → Additional boards manager URLs**, add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`,
   then install **esp32 by Espressif Systems** from the Boards Manager (compiled with **4.0.0**).
2. In the Library Manager, install **M5Unified** (0.3.1 or later). It brings **M5GFX** (0.3.1 or later) with it.
3. Download this repository with **Code → Download ZIP** and add it with **Sketch → Include Library → Add .ZIP Library**.
4. Select **Tools → Board → esp32 → M5StickCPlus** and the device's port.
5. Open **File → Examples → ESP32 Slime → SlimeDemo** and upload it.

With `arduino-cli`, from a clone of this repository:

```powershell
arduino-cli compile -b esp32:esp32:m5stack_stickc_plus --library . examples/SlimeDemo
```

## Using the library

A physics-only sketch. Coordinates can be pixels or any consistent unit; acceleration is in units/s².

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
    // Read body.renderPoint(i) to draw it.
    delay(1);
}
```

`begin()` returns `false` if the circle does not fit inside the bounds. Several `Body` instances are independent; they do not collide with each other.

To draw on a display, include `SlimeRenderer.h` and call `renderer.draw(canvas, body)` before pushing your canvas. It works with `M5Canvas` or any surface with `width()`, `height()`, `drawFastHLine()`, `drawLine()`, `fillCircle()` and `drawPixel()`. [SlimeApp.cpp](examples/SlimeDemo/SlimeApp.cpp) shows the full path.

### API

Everything lives in namespace `slime`. Node indices wrap modulo `Body::NodeCount`.

| Method / type | Purpose |
|---|---|
| `Vec2 {x, y}`, `Bounds {left, top, right, bottom}` | Vector and collision box |
| `bool begin(Vec2 center, float radius, Bounds bounds)` | Reset the body as a circle; invalid input returns `false` and changes nothing |
| `void advance(float seconds, Vec2 acceleration)` | Run the fixed physics steps for the elapsed time (at most eight per call) |
| `void impulse(Vec2 velocityChange)` | Add the same velocity to every node |
| `void setVolume(float scale)`, `volume()` | Scale the target area (0.5–1.5), to breathe or pop |
| `Impact takeImpact()` | Hardest wall hit since the last call: `speed`, `position`, `normal` |
| `Vec2 velocity()` | Mean surface velocity, units/s |
| `void setMaterial(Material m)`, `material()` | Change or read the material, keeping the shape |
| `bool grab(Vec2 target, float reach)`, `drag(Vec2)`, `release()` | Grab the nearest surface node and move it |
| `Vec2 renderPoint(size_t i)`, `renderCenter()` | Interpolated positions, for drawing |
| `Vec2 position(size_t i)`, `center()` | Physics positions |
| `float area()`, `restArea()` | Current and target area |
| `Renderer::draw(canvas, body, color, face)` | Draw the body; colors `Lime`, `Aqua`, `Amber`; `face` defaults to `true` |
| `Renderer::update(seconds, body)` | Optional: animate blinking, gaze and expressions |

## Configuration

`Material` holds five settings in [0, 1]:

| Setting | Slime | Jelly | Rubber | Effect |
|---|---|---|---|---|
| `edge` | 0.20 | 0.52 | 0.88 | Edge correction per pass |
| `bend` | 0.035 | 0.11 | 0.28 | Bending correction per pass |
| `damping` | 0.998 | 0.9985 | 0.999 | Velocity kept every 8 ms |
| `bounce` | 0.30 | 0.48 | 0.72 | Bounce on contact |
| `friction` | 0.035 | 0.025 | 0.018 | Sliding loss on contact |

The demo's [Config.h](examples/SlimeDemo/Config.h) sets the frame interval (16 ms), gravity (2.9 screen heights/s²), the IMU filter response, the initial radius, the breathing and pop amounts and the impact speed that makes droplets. `NodeCount`, `StepSeconds` and `SolverIterations` in [Slime.h](src/Slime.h) trade CPU time for detail and change how the materials feel.

## PC simulator

On Windows with CMake and Visual Studio 2022, double-click [Simulate.cmd](Simulate.cmd). It builds and opens an interactive viewer running the real demo sketch:

- **Left / Right:** rotate gravity · **Up / Down:** upright / upside down
- **A:** jump · **B:** material · **R:** restart
- **Mouse drag:** stretch the slime · **Space:** pause · **Esc:** close

To run the tests and regenerate the GIF and images in `docs/images` (the GIF follows a fixed script, so every run gives the same file):

```powershell
.\tools\simulator\run.ps1 -ExportImages -Check
```

The tests cover rest stability, timing, bounds, invalid input, grabbing and 12 simulated minutes of rotating gravity with impacts, plus the demo's buttons and clock rollover. See the [simulator README](tools/simulator/README.md) for details.

## Project structure

```text
src/                  Physics library (Slime.h/.cpp) and optional renderer (SlimeRenderer.h)
examples/Minimal/     Physics only, prints to the serial monitor
examples/SlimeDemo/   M5Unified demo: tilt, jump, materials
tools/simulator/      PC viewer, fake M5Unified, GIF/PNG export
tools/tests/          Physics regression tests
docs/images/          Images generated by the simulator
```

## License

[AGPL-3.0-or-later](LICENSE). See [THIRD_PARTY.md](THIRD_PARTY.md) for the reused simulator components and the Adafruit font license.

Made by [Luis Llamas](https://www.luisllamas.es).

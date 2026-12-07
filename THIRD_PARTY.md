# Attribution

The soft-body physics, library API, renderer and Slime demo were written for this project.

The PC simulator reuses infrastructure from earlier Luis Llamas M5StickC Plus projects such as [ESP32-VerletRope](https://github.com/luisllamasbinaburo/ESP32-VerletRope) and [ESP32-BrickBreaker](https://github.com/luisllamasbinaburo/ESP32-BrickBreaker): the minimal Arduino/M5Unified fakes, GIF and PNG encoders, device frame and viewer scaffolding. These components are AGPL-3.0-or-later, like the rest of the repository.

The classic bitmap font in `tools/simulator/fake/glcdfont.h` is copyright 2012 Adafruit Industries under its BSD license. Its complete notice remains in that file.

M5Unified and M5GFX are external dependencies of the `SlimeDemo` example only. Their sources are not bundled; the physics library and the template renderer do not depend on them.

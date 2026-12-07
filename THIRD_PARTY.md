# Attribution

The soft-body physics, public library API, renderer and Slime demo were written from scratch for this project.

The PC simulator reuses infrastructure supplied in `ESP32-Clothes`: the minimal Arduino/M5Unified canvas, GIF and PNG encoders, bitmap font, Windows device frame and viewer scaffolding. The driver has been adapted to execute the new Slime sketch. These Luis Llamas simulator components are distributed under AGPL-3.0-or-later; the PNG encoder originally came from ESP32-BrickBreaker.

The classic bitmap font in `tools/simulator/fake/glcdfont.h` is copyright 2012 Adafruit Industries under its BSD license. Its complete notice remains in that file.

M5Unified and M5GFX are external dependencies of the hardware demo only. Their sources are not bundled. The physics library and template renderer do not include or link them on their own.

The local `ESP32-Clothes/` reference folder is preserved and excluded from Git and packaged library archives.

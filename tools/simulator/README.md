# Slime PC simulator

The simulator compiles the **actual** `examples/SlimeDemo/SlimeDemo.ino`, `SlimeApp.cpp`, library physics and template rasterizer. The fake M5Unified implementation replaces only the display, accelerometer, buttons and clock. This is a functional preview, not an ESP32 performance emulator.

## Windows

Install CMake and Visual Studio 2022 with the C++ desktop workload and Windows SDK. Double-click `Simulate.cmd` in the project root, or run:

```powershell
.\tools\simulator\run.ps1
```

| Input | Action |
|---|---|
| Left / Right | Rotate gravity |
| Up / Down | Upright / upside down |
| A | Launch opposite gravity |
| B | Slime → Jelly → Rubber |
| Left mouse drag | Grab a nearby surface node and stretch it |
| R | Restart |
| Space | Pause |
| Esc | Close |

The viewer advances by real elapsed time, capped by the same catch-up limit used on the device. Resizing keeps the device's aspect ratio. Mouse coordinates follow the resized display.

## Build, test and export

From the project root:

```powershell
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
ctest --test-dir tools/simulator/build -C Release --output-on-failure
.\tools\simulator\build\Release\slime_sim.exe docs/images
.\tools\simulator\build\Release\slime_sim.exe --benchmark
```

Or use `.\tools\simulator\run.ps1 -ExportImages -Check`. The shell equivalent is `bash tools/simulator/make_images.sh`.

Export produces a nine-second GIF at 50 fps plus four PNG snapshots. Scripted inputs tilt the device, launch the body and switch materials. All frames advance in real simulation time. The device case is illustrative; images are not photographs of hardware.

Physics tests run 12 simulated minutes of rotating gravity and repeated impacts across three presets. Further checks cover fixed-step independence, area drift, finite coordinates, wall penetration, interpolation bounds, invalid arguments, drag/release, held buttons, material cycling, jump input, catch-up capping and millisecond rollover. Tests throw on failure in Release builds too.

`--benchmark` reports the PC's shared physics and rasterizer cost including the fake display copy. It excludes the OS viewer, recording and real SPI transfers, and cannot predict hardware FPS.

On Linux/macOS, image export, benchmarking and tests use the executable at `tools/simulator/build/slime_sim`. The interactive window is Windows-only. Those host platforms have not been verified here.

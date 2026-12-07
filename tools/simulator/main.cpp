// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
// Executes the actual Arduino sketch with scripted or keyboard IMU/button input.
#include "Arduino.h"
#include "M5Unified.h"
#include "../../examples/SlimeDemo/SlimeDemo.ino"
#include "GifWriter.h"
#include "PngWriter.h"
#include <chrono>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#include <windows.h>
#endif

namespace {
constexpr float Pi = 3.14159265359f;
constexpr uint32_t Transparent = 0xFF00FF;
constexpr int Zoom = 2;
float angle = 0;

struct Frame {
    int w, h;
    std::vector<uint32_t> pixels;
    Frame(int width, int height) : w(width), h(height), pixels(size_t(w) * h, Transparent) {}
    void Pixel(int x, int y, uint32_t c) {
        if (x >= 0 && y >= 0 && x < w && y < h) pixels[size_t(y) * w + x] = c;
    }
    void RoundRect(int x, int y, int width, int height, int r, uint32_t c) {
        for (int j = 0; j < height; ++j) for (int i = 0; i < width; ++i) {
            const int dx = i < r ? r - i : i >= width - r ? i - (width - r - 1) : 0;
            const int dy = j < r ? r - j : j >= height - r ? j - (height - r - 1) : 0;
            if (dx * dx + dy * dy <= r * r) Pixel(x + i, y + j, c);
        }
    }
};

uint32_t Rgb(uint16_t c) {
    return (((c >> 11) * 255 / 31) << 16) | ((((c >> 5) & 63) * 255 / 63) << 8) | ((c & 31) * 255 / 31);
}

Frame Device() {
    const int sw = M5.Display.width() * Zoom, sh = M5.Display.height() * Zoom;
    Frame f(sw + 68, sh + 126);
    f.RoundRect(f.w - 14, 110, 14, 50, 5, M5.BtnB.isPressed() ? 0x596674 : 0x24303D);
    f.RoundRect(0, 0, f.w - 6, f.h, 32, 0xFF6A13);
    f.RoundRect(22, 22, sw + 18, sh + 18, 8, 0x111111);
    f.RoundRect((f.w - 6) / 2 - 33, sh + 65, 66, 34, 11, M5.BtnA.isPressed() ? 0x596674 : 0x24303D);
    for (int y = 0; y < sh; ++y) for (int x = 0; x < sw; ++x)
        f.Pixel(31 + x, 31 + y, Rgb(M5.Display.readPixel(x / Zoom, y / Zoom)));
    return f;
}

void Input() {
    M5.Imu.ax = -std::sin(angle * Pi / 180);
    M5.Imu.ay = std::cos(angle * Pi / 180);
    M5.Imu.az = 0;
}

void Tick(uint32_t ms = 16) {
    SimAdvance(ms);
    Input();
    loop();
    // Buttons are momentary events unless the interactive driver sets them again.
    M5.BtnA.pending = M5.BtnB.pending = false;
}

void Restart() {
    M5.BtnA = {}; M5.BtnB = {};
    angle = 0;
    accelX = 0; accelY = 1;
    g_simMillis = 0;
    Input();
    setup();
    if (!ready) throw std::runtime_error("Canvas allocation failed");
}

// Exact RGB565 colors used by the shared renderer and demo scene.
std::vector<uint32_t> Palette() {
    std::vector<uint32_t> result = {Transparent, 0xFF6A13, 0x111111, 0x24303D, 0x596674};
    for (uint16_t c : {0x0864, 0x10E6, 0x326A, 0x1967, 0xE7FC, 0x7DF3, 0x0925}) result.push_back(Rgb(c));
    for (int mode = 0; mode < 3; ++mode)
        for (auto c : slime::Renderer::colors(static_cast<slime::Renderer::Color>(mode))) result.push_back(Rgb(c));
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    // Keep transparency at index zero for GifWriter.
    result.erase(std::find(result.begin(), result.end(), Transparent));
    result.insert(result.begin(), Transparent);
    return result;
}

class Recorder {
public:
    explicit Recorder(const std::string& path) {
        const auto palette = Palette();
        for (size_t i = 0; i < palette.size(); ++i) _index[palette[i]] = static_cast<uint8_t>(i);
        const Frame f = Device();
        if (!_gif.Open(path.c_str(), f.w, f.h, 1, palette, 0)) throw std::runtime_error("Cannot write " + path);
    }
    void Add() {
        const Frame f = Device();
        std::vector<uint8_t> indices(f.pixels.size());
        for (size_t i = 0; i < indices.size(); ++i) {
            const auto color = _index.find(f.pixels[i]);
            if (color == _index.end()) throw std::runtime_error("Unexpected framebuffer color");
            indices[i] = color->second;
        }
        _gif.AddFrame(indices, 2); // 50 fps; two ten-millisecond ticks per frame.
        ++_frames;
    }
    void Close() { _gif.Close(); std::printf("Recorded %d frames\n", _frames); }
private:
    GifWriter _gif;
    std::map<uint32_t, uint8_t> _index;
    int _frames = 0;
};

void Snapshot(const std::filesystem::path& out, const char* name) {
    const Frame f = Device();
    WritePng((out / name).string(), f.pixels, f.w, f.h);
}

void Export(const std::filesystem::path& out) {
    std::filesystem::create_directories(out);
    Restart();
    Recorder recorder((out / "demo.gif").string());
    for (int frame = 0; frame < 450; ++frame) {
        const float seconds = frame * 0.02f;
        angle = frame < 80 ? 0 : 55 * std::sin((seconds - 1.6f) * 1.6f);
        if (frame == 115 || frame == 275 || frame == 385) M5.BtnA.pending = true;
        if (frame == 190 || frame == 340) M5.BtnB.pending = true;
        Tick(10); Tick(10);
        recorder.Add();
        if (frame == 43) Snapshot(out, "squash.png");
        if (frame == 175) Snapshot(out, "slime.png");
        if (frame == 310) Snapshot(out, "jelly.png");
        if (frame == 420) Snapshot(out, "rubber.png");
    }
    recorder.Close();
}

void Require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void Check() {
    Restart();
    Require(app.materialIndex() == 0, "Initial slime preset");
    M5.BtnB.pending = true; Tick();
    Require(app.materialIndex() == 1, "B switches preset");
    M5.BtnB.pending = true; Tick();
    Require(app.materialIndex() == 1, "Held B must not repeat");
    Tick(); M5.BtnB.pending = true; Tick(); Tick();
    Require(app.materialIndex() == 2, "Rubber preset");
    M5.BtnB.pending = true; Tick(); Tick();
    Require(app.materialIndex() == 0, "Preset wraparound");
    for (int i = 0; i < 100; ++i) Tick();
    const float before = app.body().center().y;
    M5.BtnA.pending = true;
    for (int i = 0; i < 8; ++i) Tick();
    Require(app.body().center().y < before - 10, "A launches the body");
    SlimeApp reference;
    Require(app.begin(millis()) && reference.begin(millis()), "Reinitialization");
    const uint32_t now = millis();
    app.update(now + 10000, 0, 1, false, false);
    reference.update(now + 64, 0, 1, false, false);
    for (size_t i = 0; i < slime::Body::NodeCount; ++i) {
        Require(app.body().position(i).x == reference.body().position(i).x &&
                app.body().position(i).y == reference.body().position(i).y, "Bounded catch-up");
    }
    g_simMillis = UINT32_MAX - 10;
    Require(app.begin(millis()), "Rollover initialization");
    app.update(10, 0, 1, false, false);
    g_simMillis = 0;
    Require(reference.begin(millis()), "Rollover reference");
    reference.update(21, 0, 1, false, false);
    for (size_t i = 0; i < slime::Body::NodeCount; ++i)
        Require(app.body().position(i).y == reference.body().position(i).y, "Unsigned clock rollover");
    std::puts("Sketch controls, held buttons, material cycle, impulse, catch-up and rollover passed.");
}

void Benchmark() {
    Restart();
    const auto start = std::chrono::steady_clock::now();
    constexpr int frames = 10000;
    for (int i = 0; i < frames; ++i) {
        angle = 60 * std::sin(i * 0.005f);
        Tick();
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("PC only: %.3f ms/frame, %.1f fps (%d frames, shared physics + rasterizer + fake display copy).\n",
                ms / frames, frames * 1000 / ms, frames);
    std::printf("Body storage: %zu bytes; physics 125 Hz; contour %d samples.\n", sizeof(slime::Body), slime::Renderer::SampleCount);
}

#ifdef _WIN32
Frame liveFrame(1, 1);
bool paused = false;
slime::Vec2 MousePoint(HWND hwnd, LPARAM lParam) {
    RECT rect; GetClientRect(hwnd, &rect);
    const double scale = std::min(double(rect.right) / liveFrame.w, double(rect.bottom) / liveFrame.h);
    const int x = static_cast<short>(LOWORD(lParam)), y = static_cast<short>(HIWORD(lParam));
    return {static_cast<float>((x - (rect.right - liveFrame.w * scale) / 2) / scale - 31) / Zoom,
            static_cast<float>((y - (rect.bottom - liveFrame.h * scale) / 2) / scale - 31) / Zoom};
}
LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_LBUTTONDOWN:
        if (app.body().grab(MousePoint(hwnd, lParam), 50)) SetCapture(hwnd);
        return 0;
    case WM_MOUSEMOVE:
        if (GetCapture() == hwnd) app.body().drag(MousePoint(hwnd, lParam));
        return 0;
    case WM_LBUTTONUP:
        app.body().release(); ReleaseCapture(); return 0;
    case WM_CAPTURECHANGED:
        app.body().release(); return 0;
    case WM_KEYDOWN:
        if (!(lParam & (1LL << 30))) {
            if (wParam == 'A') M5.BtnA.pending = true;
            if (wParam == 'B') M5.BtnB.pending = true;
            if (wParam == 'R') Restart();
            if (wParam == VK_SPACE) paused = !paused;
            if (wParam == VK_ESCAPE) DestroyWindow(hwnd);
        }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rect; GetClientRect(hwnd, &rect);
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = liveFrame.w;
        info.bmiHeader.biHeight = -liveFrame.h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        auto pixels = liveFrame.pixels;
        for (auto& c : pixels) if (c == Transparent) c = 0x0D1117;
        SetStretchBltMode(dc, COLORONCOLOR);
        const double scale = std::min(double(rect.right) / liveFrame.w, double(rect.bottom) / liveFrame.h);
        const int w = static_cast<int>(liveFrame.w * scale), h = static_cast<int>(liveFrame.h * scale);
        FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        StretchDIBits(dc, (rect.right - w) / 2, (rect.bottom - h) / 2, w, h,
                      0, 0, liveFrame.w, liveFrame.h, pixels.data(), &info, DIB_RGB_COLORS, SRCCOPY);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

void Interactive(int autoCloseMs) {
    Restart();
    liveFrame = Device();
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW cls{};
    cls.lpfnWndProc = WindowProc;
    cls.hInstance = instance;
    cls.lpszClassName = L"SlimeSimulator";
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    if (!RegisterClassW(&cls)) throw std::runtime_error("Cannot register simulator window");
    HWND hwnd = CreateWindowExW(0, cls.lpszClassName,
        L"ESP32 Slime | Left/Right: tilt | Up: upright | Down: invert | A: jump | B: material | Mouse: drag | Space: pause",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, liveFrame.w + 40, liveFrame.h + 70,
        nullptr, nullptr, instance, nullptr);
    if (!hwnd) throw std::runtime_error("Cannot create simulator window");
    ShowWindow(hwnd, SW_SHOW);
    auto last = std::chrono::steady_clock::now();
    const auto start = last;
    MSG message{};
    bool running = true;
    while (running) {
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) running = false;
            TranslateMessage(&message); DispatchMessageW(&message);
        }
        if (!running) break;
        const auto now = std::chrono::steady_clock::now();
        if (autoCloseMs && std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count() >= autoCloseMs) {
            DestroyWindow(hwnd); continue;
        }
        if (std::chrono::duration_cast<std::chrono::milliseconds>(now - last).count() >= 16) {
            const auto elapsed = static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now - last).count());
            last += std::chrono::milliseconds(elapsed);
            if (!paused) {
                if (GetForegroundWindow() == hwnd) {
                    if (GetAsyncKeyState(VK_LEFT) & 0x8000) angle -= 1.8f;
                    if (GetAsyncKeyState(VK_RIGHT) & 0x8000) angle += 1.8f;
                    if (GetAsyncKeyState(VK_UP) & 0x8000) angle = 0;
                    if (GetAsyncKeyState(VK_DOWN) & 0x8000) angle = 180;
                }
                Tick(elapsed);
                liveFrame = Device();
                InvalidateRect(hwnd, nullptr, FALSE);
                UpdateWindow(hwnd);
            }
        }
        Sleep(1);
    }
}
#endif
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc > 1 && std::string(argv[1]) == "--benchmark") { Benchmark(); return 0; }
        if (argc > 1 && std::string(argv[1]) == "--check") { Check(); return 0; }
        if (argc > 1 && std::string(argv[1]) == "--interactive") {
#ifdef _WIN32
            Interactive(argc > 2 ? std::stoi(argv[2]) : 0);
            return 0;
#else
            throw std::runtime_error("The interactive viewer requires Windows. Image export is portable.");
#endif
        }
        if (argc > 1 && std::string(argv[1]) == "--help") {
            std::puts("slime_sim [output-directory] | --interactive [auto-close-ms] | --check | --benchmark\n"
                      "Interactive: Left/Right tilt, Up upright, Down invert, A jump, B material, Mouse drag, R restart, Space pause, Esc quit.");
            return 0;
        }
        Export(argc > 1 ? argv[1] : "docs/images");
        return 0;
    } catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
}

// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "Slime.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace slime {
// Optional canvas adapter: works with M5Canvas or any equivalent RGB565 surface.
// Geometry, shading and scan conversion are identical on the PC and the ESP32.
class Renderer {
public:
    static constexpr int SamplesPerEdge = 3;
    static constexpr int SampleCount = static_cast<int>(Body::NodeCount) * SamplesPerEdge;
    static constexpr int Shades = 16;
    // Palette layout: Shades body tones (dark to light), then outline, glint and white.
    static constexpr int Outline = Shades, Glint = Shades + 1, White = Shades + 2;
    static constexpr int PaletteSize = Shades + 3;
    static constexpr uint16_t EyeColor = 0x0925, CheekColor = 0xFB2F, MouthColor = 0x6841;
    enum class Color { Lime, Aqua, Amber };

    // Optional: advances blinking, gaze and expression. Without it the face is static.
    void update(float seconds, const Body& body) {
        if (!body.ready() || !(seconds > 0)) return;
        seconds = std::min(seconds, 0.1f);
        const Vec2 v = body.velocity();
        const float size = std::sqrt(body.restArea());
        const float speed = std::sqrt(v.x * v.x + v.y * v.y) / std::max(1.0f, size);
        _speed += (speed - _speed) * std::min(1.0f, seconds * 10);
        // Pupils lean towards the direction of motion, at most 1.5 px.
        const float k = speed > 0.01f ? std::min(1.5f, speed * 0.6f) / speed : 0;
        const Vec2 gaze = v * (k / std::max(1.0f, size));
        _gaze = _gaze + (gaze - _gaze) * std::min(1.0f, seconds * 8);
        _blink -= seconds;
        if (_blink < -BlinkSeconds) {
            _seed = _seed * 1664525u + 1013904223u;
            _blink = 1.6f + static_cast<float>(_seed >> 8) / 16777216.0f * 2.8f;
        }
    }

    template<class Canvas>
    void draw(Canvas& canvas, const Body& body, Color color = Color::Lime, bool face = true) const {
        if (!body.ready()) return;
        std::array<Vec2, SampleCount> contour{};
        const Bounds bounds = body.bounds();
        float minX = bounds.right, maxX = bounds.left, minY = bounds.bottom, maxY = bounds.top;
        for (std::size_t i = 0; i < Body::NodeCount; ++i) {
            const Vec2 p0 = body.renderPoint(i + Body::NodeCount - 1);
            const Vec2 p1 = body.renderPoint(i);
            const Vec2 p2 = body.renderPoint(i + 1);
            const Vec2 p3 = body.renderPoint(i + 2);
            for (int j = 0; j < SamplesPerEdge; ++j) {
                // Catmull-Rom: a smooth curve through the 32 physics points.
                const float t = static_cast<float>(j) / SamplesPerEdge;
                const float t2 = t * t, t3 = t2 * t;
                Vec2 p = (p1 * 2 + (p2 - p0) * t +
                    (p0 * 2 - p1 * 5 + p2 * 4 - p3) * t2 +
                    (p1 * 3 - p2 * 3 + p3 - p0) * t3) * 0.5f;
                p.x = std::max(bounds.left, std::min(p.x, bounds.right));
                p.y = std::max(bounds.top, std::min(p.y, bounds.bottom));
                contour[i * SamplesPerEdge + j] = p;
                minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
                minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
            }
        }
        const auto palette = colors(color);
        const int first = std::max(0, static_cast<int>(std::ceil(minY)));
        const int last = std::min(static_cast<int>(canvas.height()) - 1, static_cast<int>(std::floor(maxY)));
        const float midY = (minY + maxY) * 0.5f, halfH = std::max(1.0f, (maxY - minY) * 0.5f);
        for (int y = first; y <= last; ++y) {
            std::array<float, SampleCount> hits{};
            int count = 0;
            const float scan = y + 0.5f;
            for (int i = 0; i < SampleCount; ++i) {
                const Vec2 a = contour[i], b = contour[(i + 1) % SampleCount];
                if ((a.y <= scan && b.y > scan) || (b.y <= scan && a.y > scan))
                    hits[count++] = a.x + (b.x - a.x) * (scan - a.y) / (b.y - a.y);
            }
            std::sort(hits.begin(), hits.begin() + count);
            const float ny = std::max(-1.0f, std::min((scan - midY) / halfH, 1.0f));
            const float ring = std::sqrt(1 - ny * ny);
            for (int h = 0; h + 1 < count; h += 2) {
                const int left = std::max(0, static_cast<int>(std::ceil(hits[h])));
                const int right = std::min(static_cast<int>(canvas.width()) - 1, static_cast<int>(std::floor(hits[h + 1])));
                if (right < left) continue;
                const float mid = (hits[h] + hits[h + 1]) * 0.5f;
                const float half = std::max(0.5f, (hits[h + 1] - hits[h]) * 0.5f);
                // Treat every span as a slice of a sphere that follows the deformed outline,
                // then light it. Consecutive pixels with the same tone become one line.
                int runStart = left, runColor = -1;
                for (int x = left; x <= right + 1; ++x) {
                    int tone = -1;
                    if (x <= right) {
                        const float nx = std::max(-1.0f, std::min((x + 0.5f - mid) / half, 1.0f));
                        tone = shade(nx * ring, ny, ring * std::sqrt(1 - nx * nx));
                    }
                    if (tone != runColor) {
                        if (runColor >= 0) canvas.drawFastHLine(runStart, y, x - runStart, palette[runColor]);
                        runStart = x; runColor = tone;
                    }
                }
            }
        }
        for (int i = 0; i < SampleCount; ++i) {
            const Vec2 a = contour[i], b = contour[(i + 1) % SampleCount];
            canvas.drawLine(std::lround(a.x), std::lround(a.y), std::lround(b.x), std::lround(b.y), palette[Outline]);
        }
        if (face) drawFace(canvas, body, (maxX - minX) * 0.5f, halfH);
    }

    static std::array<uint16_t, PaletteSize> colors(Color color) {
        // Dark, mid and light anchors per material; tones are interpolated between them.
        static constexpr uint8_t anchors[3][3][3] = {
            {{18, 70, 30}, {96, 196, 40}, {226, 255, 150}},   // Lime
            {{10, 48, 96}, {40, 170, 214}, {190, 246, 255}},  // Aqua
            {{92, 34, 14}, {236, 140, 30}, {255, 232, 150}},  // Amber
        };
        const auto& a = anchors[static_cast<int>(color)];
        std::array<uint16_t, PaletteSize> result{};
        for (int i = 0; i < Shades; ++i) {
            const float t = static_cast<float>(i) / (Shades - 1) * 2;
            const int k = t < 1 ? 0 : 1;
            const float f = t - k;
            const int r = static_cast<int>(a[k][0] + (a[k + 1][0] - a[k][0]) * f);
            const int g = static_cast<int>(a[k][1] + (a[k + 1][1] - a[k][1]) * f);
            const int b = static_cast<int>(a[k][2] + (a[k + 1][2] - a[k][2]) * f);
            result[i] = rgb565(r, g, b);
        }
        result[Outline] = rgb565(a[0][0] / 2, a[0][1] / 2, a[0][2] / 2);
        result[Glint] = rgb565((a[2][0] + 255) / 2, (a[2][1] + 255) / 2, (a[2][2] + 255) / 2);
        result[White] = 0xFFFF;
        return result;
    }

private:
    static constexpr float BlinkSeconds = 0.13f;
    float _speed = 0, _blink = 1.2f;
    Vec2 _gaze{};
    uint32_t _seed = 12345;

    static uint16_t rgb565(int r, int g, int b) {
        return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }

    // Diffuse light from the upper left, a subsurface glow along the lower rim and a
    // sharp specular glint. Returns a palette index.
    static int shade(float nx, float ny, float nz) {
        constexpr float lx = -0.48f, ly = -0.62f, lz = 0.62f;      // Light direction.
        constexpr float hx = -0.27f, hy = -0.35f, hz = 0.90f;      // Half vector with the viewer.
        const float diffuse = std::max(0.0f, nx * lx + ny * ly + nz * lz);
        const float rim = (1 - nz) * (1 - nz) * std::max(0.0f, ny + 0.2f);
        const float specular = nx * hx + ny * hy + nz * hz;
        if (specular > 0.985f) return White;
        if (specular > 0.955f) return Glint;
        const float light = 0.12f + 0.80f * diffuse + 0.55f * rim;
        return std::max(0, std::min(Shades - 1, static_cast<int>(light * Shades)));
    }

    template<class Canvas>
    void drawFace(Canvas& canvas, const Body& body, float halfW, float halfH) const {
        const Vec2 c = body.renderCenter();
        const float radius = std::sqrt(body.restArea() / 3.14159265f);
        // The face stretches and squashes with the body.
        const float sx = std::max(0.7f, std::min(halfW / radius, 1.5f));
        const float sy = std::max(0.6f, std::min(halfH / radius, 1.4f));
        const int spacing = std::max(4, static_cast<int>(radius * 0.30f * sx));
        const int eyeY = static_cast<int>(std::lround(c.y - radius * 0.06f * sy));
        const int cx = static_cast<int>(std::lround(c.x));
        const bool squashed = sy < 0.80f;
        const bool surprised = !squashed && _speed > 2.2f;
        const bool closed = _blink < 0;
        for (int side : {-1, 1}) {
            const int x = cx + side * spacing;
            if (squashed) {
                // > <  (both point towards the middle of the face)
                canvas.drawLine(x + side * 3, eyeY - 2, x - side, eyeY, EyeColor);
                canvas.drawLine(x - side, eyeY, x + side * 3, eyeY + 2, EyeColor);
            } else if (closed) {
                canvas.drawFastHLine(x - 3, eyeY, 7, EyeColor);
            } else {
                const int r = surprised ? 4 : 3;
                const int px = x + static_cast<int>(std::lround(_gaze.x));
                const int py = eyeY + static_cast<int>(std::lround(_gaze.y));
                canvas.fillCircle(px, py, r, EyeColor);
                canvas.drawPixel(px - 1, py - 1, 0xFFFF);
                canvas.drawPixel(px + 1, py + 1, 0x8C71);
            }
            canvas.drawFastHLine(x + side * 2 - 2, eyeY + 5, 4, CheekColor);
        }
        const int mouthY = eyeY + std::max(5, static_cast<int>(radius * 0.22f * sy));
        if (surprised) {
            canvas.fillCircle(cx, mouthY + 3, 2, MouthColor);
        } else if (squashed) {
            canvas.drawFastHLine(cx - 3, mouthY, 7, EyeColor);
        } else {
            canvas.drawLine(cx - 3, mouthY, cx - 1, mouthY + 1, EyeColor);
            canvas.drawFastHLine(cx - 1, mouthY + 1, 3, EyeColor);
            canvas.drawLine(cx + 1, mouthY + 1, cx + 3, mouthY, EyeColor);
        }
    }
};
} // namespace slime

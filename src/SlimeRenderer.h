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
    enum class Color { Lime, Aqua, Amber };

    template<class Canvas>
    void draw(Canvas& canvas, const Body& body, Color color = Color::Lime, bool face = true) const {
        if (!body.ready()) return;
        std::array<Vec2, SampleCount> contour{};
        const Bounds bounds = body.bounds();
        float minY = bounds.bottom, maxY = bounds.top;
        for (std::size_t i = 0; i < Body::NodeCount; ++i) {
            const Vec2 p0 = body.renderPoint(i + Body::NodeCount - 1);
            const Vec2 p1 = body.renderPoint(i);
            const Vec2 p2 = body.renderPoint(i + 1);
            const Vec2 p3 = body.renderPoint(i + 2);
            for (int j = 0; j < SamplesPerEdge; ++j) {
                const float t = static_cast<float>(j) / SamplesPerEdge;
                const float t2 = t * t, t3 = t2 * t;
                Vec2 p = (p1 * 2 + (p2 - p0) * t +
                    (p0 * 2 - p1 * 5 + p2 * 4 - p3) * t2 +
                    (p1 * 3 - p2 * 3 + p3 - p0) * t3) * 0.5f;
                p.x = std::max(bounds.left, std::min(p.x, bounds.right));
                p.y = std::max(bounds.top, std::min(p.y, bounds.bottom));
                contour[i * SamplesPerEdge + j] = p;
                minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
            }
        }
        // Twelve precomputed colors: no per-pixel lighting or expensive field evaluation.
        const auto palette = colors(color);
        const int first = std::max(0, static_cast<int>(std::ceil(minY)));
        const int last = std::min(static_cast<int>(canvas.height()) - 1, static_cast<int>(std::floor(maxY)));
        const float bodyHeight = std::max(1.0f, maxY - minY);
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
            for (int h = 0; h + 1 < count; h += 2) {
                const int left = std::max(0, static_cast<int>(std::ceil(hits[h])));
                const int right = std::min(static_cast<int>(canvas.width()) - 1, static_cast<int>(std::floor(hits[h + 1])));
                const int width = right - left + 1;
                if (width <= 0) continue;
                const float v = (scan - minY) / bodyHeight;
                for (int band = 0; band < 12; ++band) {
                    const int x0 = left + width * band / 12;
                    const int x1 = left + width * (band + 1) / 12;
                    const float u = (band + 0.5f) / 12;
                    const float light = std::max(0.0f, 1 - (u - 0.38f) * (u - 0.38f) * 2.4f - v * v * 0.5f);
                    const int shade = std::min(11, static_cast<int>(light * 11));
                    if (x1 > x0) canvas.drawFastHLine(x0, y, x1 - x0, palette[shade]);
                }
                // A clipped elliptical glint follows each deformed scanline.
                const float highlightY = (v - 0.23f) / 0.11f;
                if (std::fabs(highlightY) < 1 && width > 24) {
                    const float half = width * 0.105f * std::sqrt(1 - highlightY * highlightY);
                    const int x0 = static_cast<int>(left + width * 0.30f - half);
                    const int x1 = static_cast<int>(left + width * 0.30f + half);
                    canvas.drawFastHLine(x0, y, x1 - x0 + 1, 0xE7FC);
                }
            }
        }
        for (int i = 0; i < SampleCount; ++i) {
            const Vec2 a = contour[i], b = contour[(i + 1) % SampleCount];
            canvas.drawLine(std::lround(a.x), std::lround(a.y), std::lround(b.x), std::lround(b.y), palette[3]);
        }
        if (face) {
            const Vec2 c = body.renderCenter();
            const int eyeY = static_cast<int>(c.y - bodyHeight * 0.025f);
            const int eyeSpacing = std::max(4, static_cast<int>(std::sqrt(body.restArea()) * 0.16f));
            for (int side : {-1, 1}) {
                const int x = static_cast<int>(c.x) + side * eyeSpacing;
                canvas.fillCircle(x, eyeY, 3, 0x0925);
                canvas.drawPixel(x - 1, eyeY - 1, 0xE7FC);
            }
            const int mouthY = eyeY + 9;
            canvas.drawLine(static_cast<int>(c.x) - 3, mouthY, static_cast<int>(c.x), mouthY + 2, 0x0925);
            canvas.drawLine(static_cast<int>(c.x), mouthY + 2, static_cast<int>(c.x) + 3, mouthY, 0x0925);
        }
    }

    static std::array<uint16_t, 12> colors(Color color) {
        std::array<uint16_t, 12> result{};
        for (int i = 0; i < 12; ++i) {
            const int r = color == Color::Lime ? 32 + i * 14 : color == Color::Aqua ? 12 + i * 5 : 90 + i * 14;
            const int g = color == Color::Lime ? 91 + i * 14 : color == Color::Aqua ? 75 + i * 14 : 41 + i * 14;
            const int b = color == Color::Lime ? 24 + i * 4 : color == Color::Aqua ? 100 + i * 13 : 18 + i * 3;
            result[i] = static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
        }
        return result;
    }
};
} // namespace slime

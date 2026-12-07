// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "Slime.h"
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
using namespace slime;
namespace {
void require(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
Body fresh() {
    Body b;
    require(b.begin({67, 68}, 38, {5, 25, 129, 211}), "Valid initialization");
    return b;
}
void checkBounds(const Body& body) {
    const auto box = body.bounds();
    for (std::size_t n = 0; n < Body::NodeCount; ++n) {
        const auto p = body.position(n);
        const auto r = body.renderPoint(n);
        require(std::isfinite(p.x) && std::isfinite(p.y), "Non-finite physics");
        require(p.x >= box.left && p.x <= box.right && p.y >= box.top && p.y <= box.bottom, "Wall penetration");
        require(r.x >= box.left && r.x <= box.right && r.y >= box.top && r.y <= box.bottom, "Interpolation overshoot");
    }
    require(body.interpolation() >= 0 && body.interpolation() < 1, "Interpolation range");
}
}
int main() {
    try {
        Body empty;
        require(!empty.begin({0, 0}, -1, {0, 0, 1, 1}), "Reject negative radius");
        require(!empty.begin({67, 68}, 380, {5, 25, 129, 211}), "Reject body outside bounds");
        const float nan = std::numeric_limits<float>::quiet_NaN();
        require(!empty.begin({nan, 0}, 1, {0, 0, 10, 10}), "Reject NaN");
        auto b = fresh();
        const float initialArea = b.area();
        for (int i = 0; i < 300; ++i) b.advance(0.008f, {0, 0});
        require(std::fabs(b.center().x - 67) < 0.02f && std::fabs(b.center().y - 68) < 0.02f, "Rest drift");
        require(std::fabs(b.area() / initialArea - 1) < 0.001f, "Rest area drift");
        auto regular = fresh(), irregular = fresh();
        // Same total time and acceleration, different frame partitions.
        for (int i = 0; i < 200; ++i) regular.advance(0.016f, {40, 650});
        for (int i = 0; i < 200; ++i) { irregular.advance(0.005f, {40, 650}); irregular.advance(0.011f, {40, 650}); }
        for (std::size_t i = 0; i < Body::NodeCount; ++i)
            require(std::fabs(regular.position(i).y - irregular.position(i).y) < 0.02f, "Physics depends on frame partition");
        float worstArea = 0;
        for (auto material : {Material::Slime(), Material::Jelly(), Material::Rubber()}) {
            b = fresh(); b.setMaterial(material);
            for (int i = 0; i < 30000; ++i) {
                const float t = i * Body::StepSeconds;
                if (i % 800 == 0) b.impulse({110 * std::sin(t), -300});
                b.advance(Body::StepSeconds, {680 * std::sin(t * 0.7f), 680 * std::cos(t * 0.7f)});
                checkBounds(b);
                const float error = std::fabs(b.area() / b.restArea() - 1);
                worstArea = std::max(worstArea, error);
                require(error < 0.12f, "Area changed by more than 12% during impact");
            }
        }
        b = fresh();
        auto capped = fresh();
        b.advance(10, {0, 650}); capped.advance(Body::MaxElapsed, {0, 650});
        require(b.position(0).y == capped.position(0).y, "Unbounded stall catch-up");
        auto saved = b.position(0);
        b.advance(nan, {0, 650}); b.advance(1, {nan, 0}); b.advance(-1, {0, 0});
        require(saved.y == b.position(0).y, "Invalid update changed state");
        b.setMaterial({nan, -10, 100, nan, 2});
        require(b.material().damping == 1 && b.material().bend == 0, "Material sanitization");
        b = fresh();
        require(!b.grab({-100, -100}, 2), "Distant grab");
        require(b.grab(b.position(0), 2), "Grab surface");
        for (int i = 0; i < 125; ++i) {
            b.drag({110, 50 + 10 * std::sin(i * 0.01f)});
            b.advance(Body::StepSeconds, {0, 650});
            checkBounds(b);
        }
        require(b.isGrabbed(), "Grab state");
        b.release(); require(!b.isGrabbed(), "Release state");
        for (int i = 0; i < 1000; ++i) { b.advance(Body::StepSeconds, {0, 650}); checkBounds(b); }
        std::printf("Passed: rest, frame partition, 12 minutes of impacts across three presets, bounds, invalid inputs, stall cap and dragging.\nWorst area error: %.2f%%. Body: %zu bytes.\n", worstArea * 100, sizeof(Body));
        return 0;
    } catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
}

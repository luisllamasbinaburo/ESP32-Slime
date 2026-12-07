// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "Slime.h"
#include <algorithm>
#include <cmath>

namespace slime {
namespace {
constexpr float Pi = 3.14159265358979323846f;
float dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
bool finite(Vec2 v) { return std::isfinite(v.x) && std::isfinite(v.y); }
float clamp(float v, float low, float high) { return std::max(low, std::min(v, high)); }
float setting(float v, float fallback) { return std::isfinite(v) ? clamp(v, 0, 1) : fallback; }
}
Material Material::Slime() { return {}; }
Material Material::Jelly() { return {0.52f, 0.11f, 0.9985f, 0.48f, 0.025f}; }
Material Material::Rubber() { return {0.88f, 0.28f, 0.999f, 0.72f, 0.018f}; }

bool Body::begin(Vec2 c, float r, Bounds b) {
    if (!finite(c) || !std::isfinite(r) || r <= 0 ||
        !std::isfinite(b.left) || !std::isfinite(b.top) ||
        !std::isfinite(b.right) || !std::isfinite(b.bottom) ||
        b.right <= b.left || b.bottom <= b.top ||
        c.x - r < b.left || c.x + r > b.right ||
        c.y - r < b.top || c.y + r > b.bottom) return false;
    _bounds = b;
    for (std::size_t i = 0; i < NodeCount; ++i) {
        const float angle = 2 * Pi * static_cast<float>(i) / NodeCount;
        const Vec2 p{c.x + r * std::cos(angle), c.y + r * std::sin(angle)};
        _nodes[i] = {p, p, p};
    }
    _restArea = area();
    _edgeLength = 2 * r * std::sin(Pi / NodeCount);
    _bendLength = 2 * r * std::sin(2 * Pi / NodeCount);
    _accumulator = 0;
    _grabbed = -1;
    _volume = 1;
    _impact = {};
    _ready = true;
    return true;
}

void Body::setMaterial(Material m) {
    const Material fallback{};
    _material = {setting(m.edge, fallback.edge), setting(m.bend, fallback.bend),
        setting(m.damping, fallback.damping), setting(m.bounce, fallback.bounce),
        setting(m.friction, fallback.friction)};
}

void Body::advance(float seconds, Vec2 acceleration) {
    if (!_ready || !std::isfinite(seconds) || seconds <= 0 || !finite(acceleration)) return;
    // Limit both work and acceleration so accidental sensor spikes cannot destroy the contour.
    const float limit = std::max(_bounds.right - _bounds.left, _bounds.bottom - _bounds.top) * 100;
    acceleration.x = clamp(acceleration.x, -limit, limit);
    acceleration.y = clamp(acceleration.y, -limit, limit);
    _accumulator = std::min(_accumulator + std::min(seconds, MaxElapsed), static_cast<double>(MaxElapsed));
    // Float frame durations may differ by a few nanoseconds when partitioned.
    // A sub-microsecond tolerance prevents losing a whole fixed step at a boundary.
    while (_accumulator + 0.0000001 >= StepSeconds) {
        step(acceleration);
        _accumulator = std::max(0.0, _accumulator - StepSeconds);
    }
}

void Body::impulse(Vec2 velocity) {
    if (!_ready || !finite(velocity)) return;
    const float limit = std::max(_bounds.right - _bounds.left, _bounds.bottom - _bounds.top) * 4;
    velocity.x = clamp(velocity.x, -limit, limit);
    velocity.y = clamp(velocity.y, -limit, limit);
    for (auto& n : _nodes) n.previous = n.previous - velocity * StepSeconds;
}

void Body::setVolume(float scale) {
    if (std::isfinite(scale)) _volume = clamp(scale, 0.5f, 1.5f);
}

Impact Body::takeImpact() {
    const Impact result = _impact;
    _impact = {};
    return result;
}

bool Body::grab(Vec2 target, float reach) {
    if (!_ready || !finite(target) || !std::isfinite(reach) || reach < 0) return false;
    float best = reach * reach;
    int chosen = -1;
    for (std::size_t i = 0; i < NodeCount; ++i) {
        const Vec2 delta = _nodes[i].position - target;
        const float d = dot(delta, delta);
        if (d <= best) { best = d; chosen = static_cast<int>(i); }
    }
    if (chosen < 0) return false;
    _grabbed = chosen;
    drag(target);
    return true;
}
void Body::drag(Vec2 target) {
    if (!finite(target)) return;
    _target = {clamp(target.x, _bounds.left, _bounds.right), clamp(target.y, _bounds.top, _bounds.bottom)};
}

Vec2 Body::center() const {
    Vec2 sum{};
    for (const auto& n : _nodes) sum = sum + n.position;
    return sum * (1.0f / NodeCount);
}
Vec2 Body::velocity() const {
    Vec2 sum{};
    for (const auto& n : _nodes) sum = sum + (n.position - n.previous);
    return sum * (1.0f / (NodeCount * StepSeconds));
}
Vec2 Body::renderPoint(std::size_t i) const {
    const auto& n = _nodes[i % NodeCount];
    return n.framePrevious + (n.position - n.framePrevious) * interpolation();
}
Vec2 Body::renderCenter() const {
    Vec2 sum{};
    for (std::size_t i = 0; i < NodeCount; ++i) sum = sum + renderPoint(i);
    return sum * (1.0f / NodeCount);
}
float Body::area() const {
    // Translate before the shoelace sum to avoid cancellation far from the origin.
    const Vec2 origin = _nodes[0].position;
    float sum = 0;
    for (std::size_t i = 0; i < NodeCount; ++i) {
        const Vec2 a = _nodes[i].position - origin;
        const Vec2 b = _nodes[(i + 1) % NodeCount].position - origin;
        sum += a.x * b.y - a.y * b.x;
    }
    return sum * 0.5f;
}
void Body::distance(std::size_t a, std::size_t b, float rest, float stiffness) {
    auto& p = _nodes[a].position;
    auto& q = _nodes[b].position;
    const Vec2 d = q - p;
    const float length = std::sqrt(dot(d, d));
    if (length < 0.00001f) return;
    const Vec2 correction = d * ((length - rest) * stiffness * 0.5f / length);
    p = p + correction;
    q = q - correction;
}
void Body::preserveArea() {
    std::array<Vec2, NodeCount> gradient{};
    float sum = 0;
    for (std::size_t i = 0; i < NodeCount; ++i) {
        const Vec2 d = _nodes[(i + 1) % NodeCount].position - _nodes[(i + NodeCount - 1) % NodeCount].position;
        gradient[i] = {d.y * 0.5f, -d.x * 0.5f};
        sum += dot(gradient[i], gradient[i]);
    }
    if (sum < 0.00001f) return;
    const float lambda = clamp((targetArea() - area()) / sum, -0.5f, 0.5f);
    for (std::size_t i = 0; i < NodeCount; ++i)
        _nodes[i].position = _nodes[i].position + gradient[i] * lambda;
}
void Body::projectBounds() {
    for (auto& n : _nodes) {
        n.position.x = clamp(n.position.x, _bounds.left, _bounds.right);
        n.position.y = clamp(n.position.y, _bounds.top, _bounds.bottom);
    }
}
void Body::step(Vec2 acceleration) {
    std::array<Vec2, NodeCount> velocity{};
    for (std::size_t i = 0; i < NodeCount; ++i) {
        auto& n = _nodes[i];
        n.framePrevious = n.position;
        velocity[i] = (n.position - n.previous) * _material.damping + acceleration * (StepSeconds * StepSeconds);
        n.previous = n.position;
        n.position = n.position + velocity[i];
    }
    // Lengths scale with the square root of the volume, so the outline can grow with the area.
    const float scale = std::sqrt(_volume);
    const float edge = _edgeLength * scale, bend = _bendLength * scale;
    for (int pass = 0; pass < SolverIterations; ++pass) {
        for (std::size_t k = 0; k < NodeCount; ++k) {
            const std::size_t i = (pass & 1) ? NodeCount - 1 - k : k;
            distance(i, (i + 1) % NodeCount, edge, _material.edge);
            distance(i, (i + 2) % NodeCount, bend, _material.bend);
        }
        preserveArea();
        if (_grabbed >= 0) _nodes[static_cast<std::size_t>(_grabbed)].position = _target;
        projectBounds();
    }
    for (std::size_t i = 0; i < NodeCount; ++i) {
        auto& n = _nodes[i];
        Vec2 v = n.position - n.previous;
        const bool hitX = n.position.x <= _bounds.left || n.position.x >= _bounds.right;
        const bool hitY = n.position.y <= _bounds.top || n.position.y >= _bounds.bottom;
        // Reflect the incoming velocity, rather than the displacement after projection.
        if (hitX) { v.x = -velocity[i].x * _material.bounce; v.y *= 1 - _material.friction; }
        if (hitY) { v.y = -velocity[i].y * _material.bounce; v.x *= 1 - _material.friction; }
        // Remember the hardest hit so the application can splash, shake or play a sound.
        const float speedX = hitX ? std::fabs(velocity[i].x) / StepSeconds : 0;
        const float speedY = hitY ? std::fabs(velocity[i].y) / StepSeconds : 0;
        if (speedX > _impact.speed)
            _impact = {speedX, n.position, {n.position.x <= _bounds.left ? 1.0f : -1.0f, 0}};
        if (speedY > _impact.speed)
            _impact = {speedY, n.position, {0, n.position.y <= _bounds.top ? 1.0f : -1.0f}};
        if (static_cast<int>(i) == _grabbed) v = {};
        n.previous = n.position - v;
    }
}
} // namespace slime

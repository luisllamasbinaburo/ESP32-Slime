// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>

namespace slime {
struct Vec2 {
    float x = 0, y = 0;
    Vec2 operator+(Vec2 b) const { return {x + b.x, y + b.y}; }
    Vec2 operator-(Vec2 b) const { return {x - b.x, y - b.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
};
struct Bounds { float left, top, right, bottom; };

// Strongest wall contact since the last Body::takeImpact() call.
struct Impact {
    float speed = 0;   // Incoming speed along the wall normal, units/second.
    Vec2 position{};   // Where the fastest node touched the wall.
    Vec2 normal{};     // Wall normal, pointing back into the box.
};

struct Material {
    float edge = 0.20f;       // Constraint correction per solver iteration.
    float bend = 0.035f;
    float damping = 0.998f;   // Velocity retained every 8 ms.
    float bounce = 0.30f;
    float friction = 0.035f;
    static Material Slime();
    static Material Jelly();
    static Material Rubber();
};

// One closed 2D soft body. No heap allocation, Arduino or display dependency.
// Coordinates are arbitrary units; acceleration is units/second squared.
class Body {
public:
    static constexpr std::size_t NodeCount = 32;
    static constexpr float StepSeconds = 0.008f;
    static constexpr float MaxElapsed = 0.064f;
    static constexpr int SolverIterations = 6;

    bool begin(Vec2 center, float radius, Bounds bounds);
    void setMaterial(Material material);
    const Material& material() const { return _material; }
    // At most eight fixed steps per call, even after a long application stall.
    void advance(float elapsedSeconds, Vec2 acceleration);
    void impulse(Vec2 velocityChange);
    // Scales the target area (0.5..1.5). Small, smooth changes make the body breathe or pop.
    void setVolume(float scale);
    float volume() const { return _volume; }
    Impact takeImpact();
    bool grab(Vec2 target, float reach);
    void drag(Vec2 target);
    void release() { _grabbed = -1; }
    bool isGrabbed() const { return _grabbed >= 0; }
    Vec2 position(std::size_t node) const { return _nodes[node % NodeCount].position; }
    Vec2 renderPoint(std::size_t node) const;
    Vec2 center() const;
    Vec2 renderCenter() const;
    Vec2 velocity() const;   // Mean surface velocity, units/second.
    float area() const;
    float restArea() const { return _restArea; }
    float targetArea() const { return _restArea * _volume; }
    float interpolation() const { return static_cast<float>(_accumulator / StepSeconds); }
    Bounds bounds() const { return _bounds; }
    bool ready() const { return _ready; }

private:
    struct Node { Vec2 position, previous, framePrevious; };
    void step(Vec2 acceleration);
    void distance(std::size_t a, std::size_t b, float rest, float stiffness);
    void preserveArea();
    void projectBounds();
    std::array<Node, NodeCount> _nodes{};
    Bounds _bounds{0, 0, 1, 1};
    Material _material{};
    float _restArea = 0, _edgeLength = 0, _bendLength = 0, _volume = 1;
    Impact _impact{};
    double _accumulator = 0;
    int _grabbed = -1;
    Vec2 _target{};
    bool _ready = false;
};
} // namespace slime

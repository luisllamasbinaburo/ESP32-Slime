// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "SlimeApp.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr int Top = 25, Margin = 5, Bottom = 29;   // Play area insets, in pixels.
const char* const Names[] = {"SOFT", "JELLY", "RUBBER"};

slime::Material preset(int mode) {
    return mode == 0 ? slime::Material::Slime() : mode == 1 ? slime::Material::Jelly() : slime::Material::Rubber();
}
uint16_t blend(uint16_t a, uint16_t b, float t) {
    const int r = static_cast<int>((a >> 11) + ((b >> 11) - (a >> 11)) * t);
    const int g = static_cast<int>(((a >> 5) & 63) + (((b >> 5) & 63) - ((a >> 5) & 63)) * t);
    const int bl = static_cast<int>((a & 31) + ((b & 31) - (a & 31)) * t);
    return static_cast<uint16_t>((r << 11) | (g << 5) | bl);
}
}

bool SlimeApp::begin(uint32_t now) {
    _canvas.setColorDepth(16);
    if (!_canvas.createSprite(M5.Display.width(), M5.Display.height())) return false;
    _canvas.setTextSize(1);
    _last = _fpsStart = now;
    _frames = _fps = 0;
    _mode = 0; _gx = 0; _gy = 1;
    _time = _pop = _label = 0;
    _seed = 1;
    _renderer = slime::Renderer{};
    reset();
    return _body.ready();
}

void SlimeApp::reset() {
    const float w = static_cast<float>(_canvas.width()), h = static_cast<float>(_canvas.height());
    const float r = std::min(w * Config::Radius, (h - 52) * 0.30f);
    _body.begin({w * 0.50f, Top + r + 4}, r, {Margin, Top, w - Margin - 1, h - Bottom});
    _body.setMaterial(preset(_mode));
    for (auto& d : _drops) d.life = 0;
}

float SlimeApp::random() {
    _seed = _seed * 1664525u + 1013904223u;
    return static_cast<float>(_seed >> 8) / 16777216.0f;
}

void SlimeApp::update(uint32_t now, float ax, float ay, bool jump, bool nextMaterial) {
    const uint32_t elapsed = now - _last;
    _last = now;
    const float seconds = std::min(elapsed * 0.001f, slime::Body::MaxElapsed);
    const float filter = 1 - std::exp(-Config::ImuResponse * seconds);
    if (std::isfinite(ax) && std::isfinite(ay)) {
        _gx += (std::max(-1.5f, std::min(-ax, 1.5f)) - _gx) * filter;
        _gy += (std::max(-1.5f, std::min(ay, 1.5f)) - _gy) * filter;
    }
    if (nextMaterial) {
        _mode = (_mode + 1) % 3;
        _body.setMaterial(preset(_mode));
        _pop = 1;      // The body swells for a moment, as if it took a breath.
        _label = 1;    // and the material name flashes.
    }
    const float h = static_cast<float>(_canvas.height());
    if (jump) {
        const float length = std::sqrt(_gx * _gx + _gy * _gy);
        const float force = h * 1.65f;
        _body.impulse(length > 0.05f ? slime::Vec2{-_gx / length * force, -_gy / length * force} : slime::Vec2{0, -force});
    }
    _time += seconds;
    _pop *= std::exp(-5.0f * seconds);
    _label = std::max(0.0f, _label - seconds * 1.5f);
    const float breath = Config::Breathing * std::sin(_time * 6.2831853f * Config::BreathingHz);
    _body.setVolume(1 + breath + Config::Pop * _pop * std::cos(_pop * 9));
    const slime::Vec2 gravity{_gx * h * Config::Gravity, _gy * h * Config::Gravity};
    _body.advance(seconds, gravity);
    _renderer.update(seconds, _body);

    const slime::Impact impact = _body.takeImpact();
    if (impact.speed > Config::SplashSpeed * h) splash(impact);
    const auto box = _body.bounds();
    for (auto& d : _drops) {
        if (d.life <= 0) continue;
        d.velocity = d.velocity + gravity * seconds;
        d.position = d.position + d.velocity * seconds;
        d.life -= seconds;
        // Droplets vanish when they touch a wall.
        if (d.position.x < box.left || d.position.x > box.right ||
            d.position.y < box.top || d.position.y > box.bottom) d.life = 0;
    }
    if (now - _fpsStart >= 1000) {
        _fps = static_cast<unsigned>(_frames * 1000.0f / (now - _fpsStart));
        _frames = 0; _fpsStart = now;
    }
}

void SlimeApp::splash(const slime::Impact& impact) {
    const float h = static_cast<float>(_canvas.height());
    const int count = std::min(7, static_cast<int>(impact.speed / (Config::SplashSpeed * h) * 3));
    const slime::Vec2 tangent{-impact.normal.y, impact.normal.x};
    for (int n = 0; n < count; ++n) {
        Drop* free = nullptr;
        for (auto& d : _drops) if (d.life <= 0) { free = &d; break; }
        if (!free) return;
        // Droplets squirt out sideways from under the body, alternating left and right.
        const float side = (n & 1) ? 1.0f : -1.0f;
        const float along = side * (0.35f + random() * 0.55f);
        const float up = 0.30f + random() * 0.45f;
        free->position = impact.position + impact.normal * 1.0f;
        free->velocity = (impact.normal * up + tangent * along) * (impact.speed * 0.6f);
        free->life = 0.45f + random() * 0.4f;
    }
}

void SlimeApp::drawBackground() {
    const int w = _canvas.width(), h = _canvas.height();
    const int floor = h - Bottom + 2;
    // Vertical gradient in eight bands: cheap and smooth enough at this size.
    for (int band = 0; band < 8; ++band) {
        const int y0 = floor * band / 8, y1 = floor * (band + 1) / 8;
        _canvas.fillRect(0, y0, w, y1 - y0, blend(SkyTop, SkyBottom, band / 7.0f));
    }
    for (int x = 11; x < w; x += 16)
        for (int y = Top + 8; y < floor - 4; y += 16) _canvas.drawPixel(x, y, Grid);
    _canvas.fillRect(0, floor, w, h - floor, Floor);
    _canvas.drawFastHLine(0, floor, w, FloorEdge);
    // Soft shadow: wider and darker as the slime gets closer to the floor.
    const slime::Vec2 c = _body.renderCenter();
    const float radius = std::sqrt(_body.restArea() / 3.14159265f);
    const float height = std::max(0.0f, floor - c.y - radius);
    const float near = std::max(0.25f, 1 - height / (h * 0.6f));
    const int half = static_cast<int>(radius * 0.95f * near);
    if (_gy > 0.3f && half > 2) {
        const int x = static_cast<int>(std::lround(c.x));
        _canvas.drawFastHLine(x - half, floor + 1, 2 * half + 1, Shadow);
        _canvas.drawFastHLine(x - half * 3 / 4, floor + 2, half * 3 / 2 + 1, Shadow);
    }
}

void SlimeApp::draw() {
    drawBackground();
    const auto palette = slime::Renderer::colors(static_cast<slime::Renderer::Color>(_mode));
    // Droplets first: the ones still under the slime stay hidden behind it.
    for (const auto& d : _drops) {
        if (d.life <= 0) continue;
        const int x = static_cast<int>(std::lround(d.position.x)), y = static_cast<int>(std::lround(d.position.y));
        if (d.life > 0.25f) {
            _canvas.fillCircle(x, y, 1, palette[slime::Renderer::Shades - 5]);
            _canvas.drawPixel(x - 1, y - 1, palette[slime::Renderer::Glint]);
        } else {
            _canvas.drawPixel(x, y, palette[slime::Renderer::Shades - 5]);
        }
    }
    _renderer.draw(_canvas, _body, static_cast<slime::Renderer::Color>(_mode));
    // HUD: title and material, with the name in the material's own color.
    const int w = _canvas.width(), h = _canvas.height();
    _canvas.setTextColor(Text);
    _canvas.drawString("SLIME", 6, 8);
    const int nameWidth = 6 * static_cast<int>(std::strlen(Names[_mode])) - 1;
    const int nameX = w - 6 - nameWidth;
    _canvas.fillCircle(nameX - 7, 11, 2, palette[10]);
    _canvas.setTextColor(_label > 0.5f ? palette[slime::Renderer::White] : palette[12]);
    _canvas.drawString(Names[_mode], nameX, 8);
    _canvas.setTextColor(Dim);
    _canvas.drawString("A JUMP", 6, h - 17);
    _canvas.drawString("B MODE", w - 42, h - 17);
    _canvas.pushSprite(0, 0);
    ++_frames;
}

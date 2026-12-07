// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "SlimeApp.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

bool SlimeApp::begin(uint32_t now) {
    _canvas.setColorDepth(16);
    if (!_canvas.createSprite(M5.Display.width(), M5.Display.height())) return false;
    _canvas.setTextSize(1);
    _last = _fpsStart = now;
    _frames = _fps = 0;
    _mode = 0; _gx = 0; _gy = 1;
    reset();
    return _body.ready();
}
void SlimeApp::reset() {
    const float w = static_cast<float>(_canvas.width()), h = static_cast<float>(_canvas.height());
    const float r = std::min(w * Config::Radius, (h - 52) * 0.30f);
    _body.begin({w * 0.50f, 28 + r + 4}, r, {5, 25, w - 6, h - 29});
    _body.setMaterial(_mode == 0 ? slime::Material::Slime() : _mode == 1 ? slime::Material::Jelly() : slime::Material::Rubber());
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
        _body.setMaterial(_mode == 0 ? slime::Material::Slime() : _mode == 1 ? slime::Material::Jelly() : slime::Material::Rubber());
    }
    if (jump) {
        const float length = std::sqrt(_gx * _gx + _gy * _gy);
        const float force = static_cast<float>(_canvas.height()) * 1.65f;
        _body.impulse(length > 0.05f ? slime::Vec2{-_gx / length * force, -_gy / length * force} : slime::Vec2{0, -force});
    }
    const float g = _canvas.height() * Config::Gravity;
    _body.advance(seconds, {_gx * g, _gy * g});
    if (now - _fpsStart >= 1000) {
        _fps = static_cast<unsigned>(_frames * 1000.0f / (now - _fpsStart));
        _frames = 0; _fpsStart = now;
    }
}
void SlimeApp::draw() {
    _canvas.fillScreen(0x0864);
    for (int x = 12; x < _canvas.width(); x += 16)
        for (int y = 33; y < _canvas.height() - 29; y += 16) _canvas.drawPixel(x, y, 0x10E6);
    const int floor = _canvas.height() - 27;
    _canvas.drawFastHLine(5, floor, _canvas.width() - 10, 0x326A);
    const slime::Vec2 c = _body.renderCenter();
    const int shadow = std::max(6, static_cast<int>(std::sqrt(_body.restArea()) * 0.45f));
    _canvas.drawFastHLine(std::lround(c.x) - shadow, floor - 1, 2 * shadow, 0x1967);
    _renderer.draw(_canvas, _body, static_cast<slime::Renderer::Color>(_mode));
    _canvas.setTextColor(0xE7FC);
    _canvas.drawString("SLIME", 6, 8);
    const char* names[] = {"SOFT", "JELLY", "RUBBER"};
    _canvas.setTextColor(0x7DF3);
    _canvas.drawString(names[_mode], _canvas.width() - (_mode == 0 ? 30 : _mode == 1 ? 36 : 42), 8);
    _canvas.setTextColor(0xE7FC);
    _canvas.drawString("A JUMP", 6, _canvas.height() - 17);
    _canvas.drawString("B GEL", _canvas.width() - 36, _canvas.height() - 17);
    _canvas.pushSprite(0, 0);
    ++_frames;
}

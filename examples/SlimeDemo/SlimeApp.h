// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <M5Unified.h>
#include <Slime.h>
#include <SlimeRenderer.h>
#include "Config.h"

class SlimeApp {
public:
    bool begin(uint32_t now);
    void update(uint32_t now, float ax, float ay, bool jump, bool nextMaterial);
    void draw();
    void reset();
    slime::Body& body() { return _body; }
    const slime::Body& body() const { return _body; }
    int materialIndex() const { return _mode; }
    unsigned fps() const { return _fps; }
private:
    slime::Body _body;
    slime::Renderer _renderer;
    M5Canvas _canvas{&M5.Display};
    uint32_t _last = 0, _fpsStart = 0;
    unsigned _frames = 0, _fps = 0;
    int _mode = 0;
    float _gx = 0, _gy = 1;
};

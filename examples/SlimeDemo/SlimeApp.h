// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <M5Unified.h>
#include <Slime.h>
#include <SlimeRenderer.h>
#include "Config.h"

class SlimeApp {
public:
    static constexpr int MaxDrops = 24;
    // Scene colors, besides the ones the renderer uses.
    static constexpr uint16_t SkyTop = 0x0884, SkyBottom = 0x10E8, Grid = 0x1929,
        Floor = 0x1A0B, FloorEdge = 0x4C13, Shadow = 0x08A5, Text = 0xE7FC, Dim = 0x6B4F;

    bool begin(uint32_t now);
    void update(uint32_t now, float ax, float ay, bool jump, bool nextMaterial);
    void draw();
    void reset();
    slime::Body& body() { return _body; }
    const slime::Body& body() const { return _body; }
    int materialIndex() const { return _mode; }
    unsigned fps() const { return _fps; }

private:
    struct Drop { slime::Vec2 position, velocity; float life = 0; };
    void splash(const slime::Impact& impact);
    void drawBackground();
    float random();

    slime::Body _body;
    slime::Renderer _renderer;
    M5Canvas _canvas{&M5.Display};
    Drop _drops[MaxDrops];
    uint32_t _last = 0, _fpsStart = 0, _seed = 1;
    unsigned _frames = 0, _fps = 0;
    int _mode = 0;
    float _gx = 0, _gy = 1, _time = 0, _pop = 0, _label = 0;
};

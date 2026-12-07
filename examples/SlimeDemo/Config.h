// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstdint>
namespace Config {
constexpr uint32_t FrameMs = 16;  // Upper limit of 62.5 fps, not a hardware performance claim.
constexpr float Gravity = 2.9f;   // Screen heights/second squared.
constexpr float ImuResponse = 12.0f;
constexpr float Radius = 0.29f;   // Fraction of display width.
}

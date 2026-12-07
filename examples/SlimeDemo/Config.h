// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <cstdint>
namespace Config {
constexpr uint32_t FrameMs = 16;        // Upper limit of 62.5 fps, not a hardware performance claim.
constexpr float Gravity = 2.9f;         // Screen heights/second squared.
constexpr float ImuResponse = 12.0f;    // Tilt filter, 1/seconds.
constexpr float Radius = 0.29f;         // Fraction of display width.
constexpr float Breathing = 0.025f;     // Idle volume change, fraction of the area.
constexpr float BreathingHz = 0.6f;
constexpr float Pop = 0.16f;            // Extra volume when the material changes.
constexpr float SplashSpeed = 0.9f;     // Impact speed for droplets, screen heights/second.
}

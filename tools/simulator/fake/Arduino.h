// Minimal Arduino API for the PC simulator.
// Time only moves when main.cpp calls SimAdvance(), so every run produces the same images.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>

inline uint32_t g_simMillis = 0;

inline uint32_t millis() { return g_simMillis; }
inline void SimAdvance(uint32_t ms) { g_simMillis += ms; }
inline void delay(uint32_t) {} // The driver, rather than the sketch, advances simulated time.

struct SimSerial { template<class... Args> void printf(const char*, Args...) {} void begin(unsigned) {} };
inline SimSerial Serial;

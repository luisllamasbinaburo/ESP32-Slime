// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
// The physics needs no screen, M5Unified or dynamic allocation.
#include <Slime.h>
slime::Body body;
uint32_t previousTime = 0;
void setup() {
    Serial.begin(115200);
    body.begin({64, 45}, 28, {0, 0, 128, 200});
    body.setMaterial(slime::Material::Slime());
    previousTime = millis();
}
void loop() {
    const uint32_t now = millis();
    body.advance((now - previousTime) * 0.001f, {0, 500});
    previousTime = now;
    // renderPoint(i) interpolates fixed physics states for your own renderer.
    static uint32_t lastPrint = 0;
    if (now - lastPrint >= 1000) {
        lastPrint = now;
        const auto center = body.center();
        Serial.printf("Center: %.2f, %.2f | area: %.2f\n", center.x, center.y, body.area());
    }
    delay(1);
}

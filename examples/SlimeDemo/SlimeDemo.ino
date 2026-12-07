// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "SlimeApp.h"
SlimeApp app;
bool ready = false;
uint32_t lastFrame = 0, lastStats = 0;
float accelX = 0, accelY = 1;

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);
    Serial.begin(115200);
    M5.Display.setRotation(0);
    ready = app.begin(millis());
    lastFrame = lastStats = millis();
    if (ready) app.draw();
    else {
        M5.Display.fillScreen(0);
        M5.Display.setTextColor(0xFFFF);
        M5.Display.drawString("Canvas allocation failed", 0, 0);
    }
}
void loop() {
    if (!ready) { delay(100); return; }
    M5.update();
    float ax, ay, az;
    if (M5.Imu.getAccel(&ax, &ay, &az)) { accelX = ax; accelY = ay; }
    const uint32_t now = millis();
    app.update(now, accelX, accelY, M5.BtnA.wasPressed(), M5.BtnB.wasPressed());
    if (now - lastFrame >= Config::FrameMs) {
        lastFrame = now;
        app.draw();
    }
    // Report measured display rate once a second; keep serial I/O out of the hot path.
    if (now - lastStats >= 1000) {
        lastStats = now;
        Serial.printf("Slime: %u fps\n", app.fps());
    }
    delay(1);
}

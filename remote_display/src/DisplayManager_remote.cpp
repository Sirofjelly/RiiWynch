#include "DisplayManager_remote.h"
#include "UI.h"
#include <stdio.h>

DisplayManager_remote::DisplayManager_remote() 
    : u8g2(U8G2_R0, U8X8_PIN_NONE, 20, 19) {}

void DisplayManager_remote::begin() {
    u8g2.begin();
}

void DisplayManager_remote::drawStartScreen(int percentage, float rssi, uint16_t battery_mv, const char* title, const char* mode, bool showDelay, unsigned long delayMs, bool showDelayOff) {
    int safePct = constrain(percentage, 0, 100);

    u8g2.clearBuffer();
    using namespace RiiWynch::UI;
    drawFrame(u8g2);
    drawCentered(u8g2, title, 32, {u8g2_font_logisoso30_tf, u8g2_font_logisoso28_tf, u8g2_font_logisoso24_tf});

    // Top line: signal, mode, battery of the Remote
    static constexpr int WIDTH = 128 - 2 * TEXT_MARGIN;
    drawSignal(u8g2, TEXT_MARGIN, 14, rssi, rssi > -900.0f);
    drawSmallText(u8g2, mode, Align::CENTER, 14, WIDTH - 2 * (BATTERY_WIDTH + 2));
    // Averaged, because the voltage drops for a moment while the radio sends
    _shownBatteryMv = _shownBatteryMv == 0.0f ? battery_mv : _shownBatteryMv + (battery_mv - _shownBatteryMv) * 0.1f;
    drawBattery(u8g2, 128 - TEXT_MARGIN - BATTERY_WIDTH, 14, static_cast<uint16_t>(_shownBatteryMv));

    // Bottom line: set speed and hands-free delay, which is inverted so that it is easy to spot
    char text[20];
    snprintf(text, sizeof(text), "%d%%", safePct);
    drawSmallText(u8g2, text, Align::LEFT, 60, WIDTH);
    const int delayWidth = WIDTH - u8g2.getStrWidth(text) - 6;
    if (showDelay) {
        snprintf(text, sizeof(text), "DELAY %.3gs", delayMs / 1000.0f); // 0.5s, 2s, 30s
        drawSmallText(u8g2, text, Align::RIGHT, 60, delayWidth, true);
    } else if (showDelayOff) {
        drawSmallText(u8g2, "DELAY OFF", Align::RIGHT, 60, delayWidth);
    }

    u8g2.sendBuffer();
}

void DisplayManager_remote::drawMenuScreen(int percentage) {
    int safePct = constrain(percentage, 0, 100);

    u8g2.clearBuffer(); 
    RiiWynch::UI::drawFrame(u8g2);
    
    char txt[8];
    snprintf(txt, sizeof(txt), "%d%%", safePct);
    
    RiiWynch::UI::drawCentered(u8g2, txt, 32, {u8g2_font_logisoso42_tf, u8g2_font_logisoso38_tf});
    u8g2.sendBuffer();
}
#include "UI.h"
#include <Arduino.h> // For constrain

namespace RiiWynch {
namespace UI {

void drawFrame(U8G2& u8g2) {
    u8g2.drawRFrame(0, 0, 128, 64, 6);
}

void drawSmallText(U8G2& u8g2, const char* text, Align align, int baseline, int maxWidth, bool inverted) {
    if (text[0] == '\0') {
        return;
    }
    int width = 0;
    for (const uint8_t* font : {ORBITRON_10, ORBITRON_8, ORBITRON_7}) {
        u8g2.setFont(font);
        width = u8g2.getStrWidth(text);
        if (width <= maxWidth) {
            break;
        }
    }

    int x = TEXT_MARGIN;
    if (align == Align::CENTER) {
        x = (128 - width) / 2;
    } else if (align == Align::RIGHT) {
        x = 128 - TEXT_MARGIN - width;
    }
    if (inverted) {
        const int height = u8g2.getAscent();
        u8g2.drawBox(x - 2, baseline - height - 2, width + 4, height + 4);
        u8g2.setDrawColor(0);
    }
    u8g2.drawStr(x, baseline, text);
    u8g2.setDrawColor(1);
}

void drawSignal(U8G2& u8g2, int x, int baseline, float rssi, bool connected) {
    static constexpr float LEVELS[] = {-113.0f, -105.0f, -95.0f, -80.0f}; // dBm, reception ends near -120
    for (int i = 0; i < 4; ++i) {
        const int height = 3 + 8 * i / 3; // 3 to 11 pixels
        if (connected && rssi >= LEVELS[i]) {
            u8g2.drawBox(x + 4 * i, baseline - height, 3, height);
        } else {
            u8g2.drawBox(x + 4 * i, baseline - 1, 3, 1);
        }
    }
    if (!connected) {
        u8g2.drawLine(x + 3, baseline - 10, x + 10, baseline - 3);
        u8g2.drawLine(x + 4, baseline - 10, x + 11, baseline - 3);
        u8g2.drawLine(x + 10, baseline - 10, x + 3, baseline - 3);
        u8g2.drawLine(x + 11, baseline - 10, x + 4, baseline - 3);
    }
}

void drawBattery(U8G2& u8g2, int x, int baseline, uint16_t millivolts) {
    static constexpr uint16_t LEVELS[] = {3500, 3700, 3850, 4000}; // mV
    u8g2.drawFrame(x, baseline - 10, 18, 10);
    u8g2.drawBox(x + 18, baseline - 7, 2, 4);
    for (int i = 0; i < 4; ++i) {
        if (millivolts >= LEVELS[i]) {
            u8g2.drawBox(x + 2 + 4 * i, baseline - 8, 3, 6);
        }
    }
}

void drawCentered(U8G2& u8g2, const char* text, int centerY, std::initializer_list<const uint8_t*> fonts) {
    int width = 0;
    for (const uint8_t* font : fonts) {
        u8g2.setFont(font);
        width = u8g2.getStrWidth(text);
        if (width <= 128 - 2 * TEXT_MARGIN) {
            break;
        }
    }
    u8g2.drawStr((128 - width) / 2, centerY + u8g2.getAscent() / 2, text);
}

} // namespace UI
} // namespace RiiWynch 
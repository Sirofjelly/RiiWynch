#pragma once
#include <initializer_list>
#include <U8g2lib.h>
#include "OrbitronFonts.h"

namespace RiiWynch {
namespace UI {

    /**
     * @brief Draws a standardized rounded frame.
     * @param u8g2 A reference to the U8G2 display object.
     */
    void drawFrame(U8G2& u8g2);

    // Distance of text from the left and right edge of the display
    static constexpr int TEXT_MARGIN = 5;

    static constexpr int SIGNAL_WIDTH = 15;
    static constexpr int BATTERY_WIDTH = 20;

    enum class Align { LEFT, CENTER, RIGHT };

    /**
     * @brief Draws one line of small text, in the largest font that fits into maxWidth.
     * @param inverted Dark text on a light box, to attract attention.
     */
    void drawSmallText(U8G2& u8g2, const char* text, Align align, int baseline, int maxWidth, bool inverted = false);

    /// Four bars that end at the baseline, crossed out without a link
    void drawSignal(U8G2& u8g2, int x, int baseline, float rssi, bool connected);

    /// Battery symbol with up to four segments for a single Li-ion cell, empty below 3.5 V
    void drawBattery(U8G2& u8g2, int x, int baseline, uint16_t millivolts);

    /**
     * @brief Draws text centered, in the first of the given fonts that fits into the frame.
     * @param centerY Vertical center of the capital letters.
     */
    void drawCentered(U8G2& u8g2, const char* text, int centerY, std::initializer_list<const uint8_t*> fonts);

} // namespace UI
} // namespace RiiWynch 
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
    RiiWynch::UI::drawFrame(u8g2);
    
    // Title
    u8g2.setFont(u8g2_font_logisoso28_tf);
    int w = u8g2.getStrWidth(title);
    if (w > 116) { // Keep long titles inside the frame
        u8g2.setFont(u8g2_font_logisoso20_tf);
        w = u8g2.getStrWidth(title);
    }
    u8g2.drawStr((128 - w) / 2, 46, title);

    // Top status bar
    u8g2.setFont(u8g2_font_6x10_tf);

    // Percentage (top left)
    char pctBuf[8];
    snprintf(pctBuf, sizeof(pctBuf), "%d%%", safePct);
    u8g2.drawStr(6, 13, pctBuf);

    // RSSI from last valid Main Unit packet (top center)
    char rssiBuf[12];
    if (rssi <= -900.0f) {
        snprintf(rssiBuf, sizeof(rssiBuf), "NO RSSI");
    } else {
        snprintf(rssiBuf, sizeof(rssiBuf), "%.0fdBm", rssi);
    }
    int rssiWidth = u8g2.getStrWidth(rssiBuf);
    int rssiX = (128 - rssiWidth) / 2;
    u8g2.drawStr(rssiX, 13, rssiBuf);

    // Battery — show the measured voltage directly (top right)
    char batBuf[10];
    snprintf(batBuf, sizeof(batBuf), "%.1fV", battery_mv / 1000.0f);
    u8g2.drawStr(128 - u8g2.getStrWidth(batBuf) - 6, 13, batBuf);
    
    // Current mode (bottom left)
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(6, 58, mode);

    // Delay indicator (bottom right, clear of bottom-left mode label)
    if (showDelay) {
        char delayText[20];
        if (delayMs >= 10000) { // Shorter text, so it does not touch a long mode name
            snprintf(delayText, sizeof(delayText), "%lus Delay", delayMs / 1000);
        } else if (delayMs >= 1000) {
            snprintf(delayText, sizeof(delayText), "%.1fs Delay", delayMs / 1000.0f);
        } else {
            snprintf(delayText, sizeof(delayText), "%lums Delay", delayMs);
        }
        // Inverted so an armed delay is easy to spot before starting
        int delayWidth = u8g2.getStrWidth(delayText);
        u8g2.drawBox(128 - delayWidth - 9, 49, delayWidth + 5, 11);
        u8g2.setDrawColor(0);
        u8g2.drawStr(128 - delayWidth - 6, 58, delayText);
        u8g2.setDrawColor(1);
    } else if (showDelayOff) {
        const char* offText = "DELAY OFF";
        u8g2.drawStr(128 - u8g2.getStrWidth(offText) - 6, 58, offText);
    }
    
    u8g2.sendBuffer();
}

void DisplayManager_remote::drawMenuScreen(int percentage) {
    int safePct = constrain(percentage, 0, 100);

    u8g2.clearBuffer(); 
    RiiWynch::UI::drawFrame(u8g2);
    
    char txt[8];
    snprintf(txt, sizeof(txt), "%d%%", safePct);
    
    u8g2.setFont(u8g2_font_logisoso38_tf);
    int w = u8g2.getStrWidth(txt);
    u8g2.drawStr((128 - w) / 2, 51, txt);
    u8g2.sendBuffer();
}
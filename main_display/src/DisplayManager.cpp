#include "DisplayManager.h"
#include "UI.h"
#include <string.h>

DisplayManager::DisplayManager()
  : u8g2(U8G2_R0, U8X8_PIN_NONE, 20, 19), 
    _modeDisplayActive(false), 
    _modeDisplayStartTime(0), 
    _modeDisplayDuration(0) {
  _modeDisplayText[0] = '\0'; // Initialize empty string
}

void DisplayManager::begin() {
  u8g2.begin();
}

// Top line: mode on the left, signal of the Remote on the right
void DisplayManager::drawStatusLine(float rssi, const char* mode, bool isConnected) {
  using namespace RiiWynch::UI;
  static constexpr int WIDTH = 128 - 2 * TEXT_MARGIN;
  if (_pairingOpen) {
    drawSmallText(u8g2, "PAIRING", Align::RIGHT, 14, WIDTH);
    drawSmallText(u8g2, mode, Align::LEFT, 14, WIDTH - 66);
  } else {
    drawSignal(u8g2, 128 - TEXT_MARGIN - SIGNAL_WIDTH, 14, rssi, isConnected);
    drawSmallText(u8g2, mode, Align::LEFT, 14, WIDTH - SIGNAL_WIDTH - 4);
  }
}

void DisplayManager::update(int percentage, float rssi, const char* mode, bool isConnected) {
  // Don't update if mode display is active
  if (_modeDisplayActive) {
    return;
  }
  
  u8g2.clearBuffer();
  RiiWynch::UI::drawFrame(u8g2);

  drawStatusLine(rssi, mode, isConnected);

  char mainText[6];
  snprintf(mainText, sizeof(mainText), "%d%%", percentage);
  RiiWynch::UI::drawCentered(u8g2, mainText, 38, {u8g2_font_logisoso42_tf, u8g2_font_logisoso38_tf});

  u8g2.sendBuffer();
}

// ✅ NEW: Flashing STOP
void DisplayManager::updateText(const char* text) {
  // Don't update if mode display is active (unless it's being called by mode display itself)
  if (_modeDisplayActive) {
    return;
  }
  
  u8g2.clearBuffer();
  RiiWynch::UI::drawFrame(u8g2);
  // Use medium font and center for all mode labels (SURF, SKIM, SMOOTh, MANUAL)
  if (strcmp(text, "SURF") == 0 || strcmp(text, "SKIM") == 0 || strcmp(text, "SMOOTH") == 0 || strcmp(text, "MANUAL") == 0) {
    u8g2.setFont(u8g2_font_helvB18_tf); // Medium font
    int16_t width = u8g2.getStrWidth(text);
    u8g2.drawStr((128 - width) / 2, 44, text);
  } else {
    u8g2.setFont(u8g2_font_logisoso42_tf);
    int16_t width = u8g2.getStrWidth(text);
    u8g2.drawStr((128 - width) / 2, 47, text);
  }
  u8g2.sendBuffer();
}

// ✅ NEW: Clear screen
void DisplayManager::clear() {
  u8g2.clearDisplay();
}

// Mode display protection methods
void DisplayManager::startModeDisplay(const char* modeText, unsigned long displayDuration) {
  _modeDisplayActive = true;
  _modeDisplayStartTime = millis();
  _modeDisplayDuration = displayDuration;
  
  // Copy the mode text safely
  strncpy(_modeDisplayText, modeText, sizeof(_modeDisplayText) - 1);
  _modeDisplayText[sizeof(_modeDisplayText) - 1] = '\0';
  
  // Display the mode text immediately
  u8g2.clearBuffer();
  RiiWynch::UI::drawFrame(u8g2);
  RiiWynch::UI::drawCentered(u8g2, _modeDisplayText, 32,
                             {u8g2_font_helvB24_tf, u8g2_font_helvB18_tf, u8g2_font_helvB14_tf, u8g2_font_helvB10_tf});
  u8g2.sendBuffer();
}

void DisplayManager::updateModeDisplay() {
  if (!_modeDisplayActive) {
    return;
  }
  
  // Check if display time has elapsed
  if (millis() - _modeDisplayStartTime >= _modeDisplayDuration) {
    _modeDisplayActive = false;
  }
}

bool DisplayManager::isModeDisplayActive() {
  return _modeDisplayActive;
}

// ─────────────────────────────────────────
//             STOP SCREEN
// ─────────────────────────────────────────
void DisplayManager::drawStopScreen(const char* title, float rssi, const char* mode, bool isConnected) {
  // If a mode label is currently shown, do not override it
  if (_modeDisplayActive) {
    return;
  }

  u8g2.clearBuffer();
  RiiWynch::UI::drawFrame(u8g2);

  drawStatusLine(rssi, mode, isConnected);
  RiiWynch::UI::drawCentered(u8g2, title, 38, {u8g2_font_logisoso38_tf, u8g2_font_logisoso32_tf});

  u8g2.sendBuffer();
}

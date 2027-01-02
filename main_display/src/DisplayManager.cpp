#include "DisplayManager.h"
#include "UI.h"
#include <string.h>

using namespace RiiWynch::UI;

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
  static constexpr int WIDTH = 128 - 2 * TEXT_MARGIN;
  static constexpr int PAIRING_WIDTH = 46;
  if (_pairingOpen) {
    drawSmallText(u8g2, "PAIRING", Align::RIGHT, 14, PAIRING_WIDTH);
    drawSmallText(u8g2, mode, Align::LEFT, 14, WIDTH - PAIRING_WIDTH - 4);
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
  drawFrame(u8g2);

  drawStatusLine(rssi, mode, isConnected);

  char mainText[6];
  snprintf(mainText, sizeof(mainText), "%d%%", percentage);
  drawCentered(u8g2, mainText, 38, {ORBITRON_34, ORBITRON_28});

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
  drawFrame(u8g2);
  drawCentered(u8g2, _modeDisplayText, 32, {ORBITRON_28, ORBITRON_24, ORBITRON_20, ORBITRON_15, ORBITRON_10, ORBITRON_8});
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
  drawFrame(u8g2);

  drawStatusLine(rssi, mode, isConnected);
  drawCentered(u8g2, title, 38, {ORBITRON_34, ORBITRON_28});

  u8g2.sendBuffer();
}

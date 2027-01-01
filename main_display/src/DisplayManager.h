#pragma once
#include <U8g2lib.h>

class DisplayManager {
public:
  DisplayManager();
  void begin();
  void update(int percentage, float rssi, const char* mode, bool isConnected);
  void updateText(const char* text);  // ✅ Public flashing display
  void clear();                       // ✅ Public clear screen
  
  // Mode display protection methods
  void startModeDisplay(const char* modeText, unsigned long displayDuration = 1000);
  void updateModeDisplay(); // Call this in main loop to handle timeout
  bool isModeDisplayActive(); // Check if mode display is currently active

  // Draw a large status title (STOP / WAIT) with mode and link state
  void drawStopScreen(const char* title, float rssi, const char* mode, bool isConnected);

  // Show PAIRING instead of the link state while a new Remote can be paired
  void setPairingOpen(bool open) { _pairingOpen = open; }

private:
  void drawStatusLine(float rssi, const char* mode, bool isConnected);

  bool _pairingOpen = false;
  U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2;
  
  // Mode display protection state
  bool _modeDisplayActive;
  unsigned long _modeDisplayStartTime;
  unsigned long _modeDisplayDuration;
  char _modeDisplayText[16]; // Store the mode text
};

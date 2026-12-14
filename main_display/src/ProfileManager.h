#pragma once
#include <Arduino.h>
#include "StateManager.h"
#include "DisplayManager.h"
#include "Button.h"

class ProfileManager {
public:
    ProfileManager(StateManager& stateMgr, DisplayManager& displayMgr, Button& up, Button& down);
    
    void begin();
    void update();
    void switchToNextMode();
    int getCurrentProfile() const;
    const char* getCurrentModeName() const;
    bool isManualMode() const;
    void checkModeSwitch();
    
    // New method to check if we're in potential mode switch state
    bool isInModeSwitchState() const;
    
    // New API methods for WebUI integration
    void setProfile(int profileIndex);  // Set specific profile directly
    void setManualMode(bool manual);    // Toggle manual mode
    void cycleProfile();                // Cycle to next profile (for WebUI)
    
private:
    // References to other managers
    StateManager& state;
    DisplayManager& display;
    Button& upButton;
    Button& downButton;
    
    // Mode/Profile state
    int modeState = 0; // 0: SURF, 1: SKIM, 2: SMOOTH, 3: MANUAL
    static const char* modeNames[4];

    int currentProfile = 0;  // Used for profile tracking
    bool manualMode = false; // Used for manual mode tracking
    bool upButtonWasPressed = false;
    bool downButtonWasPressed = false;
    unsigned long lastButtonCheckTime = 0;
    static const unsigned long MODE_SWITCH_HOLD_TIME = 1000; // ms
    
    // Flag to track when we're in potential mode switch state
    bool inModeSwitchState = false;

    void loadProfile(int profileIndex);
}; 
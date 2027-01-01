#pragma once
#include <Arduino.h>
#include "StateManager.h"
#include "DisplayManager.h"
#include "Button.h"
#include "Protocol.h"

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

    // Profiles added by the rider
    bool exists(int profileIndex) const;
    bool isBuiltIn(int profileIndex) const { return profileIndex < RiiWynch::Protocol::BUILT_IN_PROFILES; }
    const char* getName(int profileIndex) const;
    // Adds a profile with a copy of the current settings and selects it. Returns nullptr or what went wrong.
    const char* addProfile(String name);
    bool deleteProfile(int profileIndex);
    
private:
    // References to other managers
    StateManager& state;
    DisplayManager& display;
    Button& upButton;
    Button& downButton;
    
    // Mode/Profile state
    static constexpr int MANUAL_PROFILE = 3;
    char names[RiiWynch::Protocol::MAX_PROFILES][RiiWynch::Protocol::PROFILE_NAME_LENGTH + 1] =
        {"SURF", "SKIM", "SMOOTH", "MANUAL"}; // Empty = no profile

    int currentProfile = 0;  // Used for profile tracking
    bool manualMode = false; // Used for manual mode tracking
    bool upButtonWasPressed = false;
    bool downButtonWasPressed = false;
    unsigned long lastButtonCheckTime = 0;
    static const unsigned long MODE_SWITCH_HOLD_TIME = 1000; // ms
    
    // Flag to track when we're in potential mode switch state
    bool inModeSwitchState = false;

    void selectProfile(int profileIndex, unsigned long displayMs);
}; 
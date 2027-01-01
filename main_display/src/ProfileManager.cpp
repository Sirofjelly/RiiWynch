#include "ProfileManager.h"
#include "Settings.h"  // For loadSettingsForProfile() and global variables
#include <Arduino.h>

using namespace RiiWynch::Protocol;

ProfileManager::ProfileManager(StateManager& stateMgr, DisplayManager& displayMgr, Button& up, Button& down)
    : state(stateMgr),
      display(displayMgr),
      upButton(up),
      downButton(down),
      currentProfile(0),
      manualMode(false) {
}

void ProfileManager::begin() {
    // Initialize with Auto 1 profile
    for (int i = BUILT_IN_PROFILES; i < MAX_PROFILES; ++i) {
        strlcpy(names[i], loadProfileName(i).c_str(), sizeof(names[i]));
    }
    currentProfile = 0; // Always start in Auto 1
    manualMode = false;
    inModeSwitchState = false; // Initialize the flag
    
    // Sync global variables to match ProfileManager state
    ::currentProfile = this->currentProfile;
    ::manualMode = this->manualMode;
    
    loadSettingsForProfile(currentProfile); // Load profile 1 settings
}

void ProfileManager::update() {
    // Update mode display (non-blocking timeout handling)
    display.updateModeDisplay();
}

void ProfileManager::checkModeSwitch() {
    // Check if both buttons are held down to switch modes
    if (upButton.isPressed() && downButton.isPressed()) {
        if (!upButtonWasPressed || !downButtonWasPressed) {
            // Both buttons have just been pressed, start the timer
            lastButtonCheckTime = millis();
            upButtonWasPressed = true;
            downButtonWasPressed = true;
            inModeSwitchState = true; // Set the flag when both buttons are pressed
        } else {
            // Both buttons are still being held, check if hold time has passed
            if (millis() - lastButtonCheckTime >= MODE_SWITCH_HOLD_TIME) {
                switchToNextMode();
                // Reset time to allow for continuous cycling if held
                lastButtonCheckTime = millis();
            }
        }
    } else {
        // If either button is released, reset the state
        upButtonWasPressed = false;
        downButtonWasPressed = false;
        inModeSwitchState = false; // Clear the flag when buttons are released
    }
}

bool ProfileManager::isInModeSwitchState() const {
    return inModeSwitchState;
}

void ProfileManager::selectProfile(int profileIndex, unsigned long displayMs) {
    currentProfile = profileIndex;
    manualMode = (profileIndex == MANUAL_PROFILE);

    // Sync global variables
    ::currentProfile = this->currentProfile;
    ::manualMode = this->manualMode;

    loadSettingsForProfile(currentProfile);

    // Display mode change confirmation using protected display method
    display.startModeDisplay(names[currentProfile], displayMs);

    if (manualMode) {
        state.setTargetPercentage(5);
    }

    Serial.printf("Mode switched to: %s (Profile %d)\n", names[currentProfile], currentProfile + 1);
}

void ProfileManager::switchToNextMode() {
    int next = currentProfile;
    do {
        next = (next + 1) % MAX_PROFILES;
    } while (!exists(next));
    selectProfile(next, 2000);
}

void ProfileManager::setProfile(int profileIndex) {
    if (!exists(profileIndex)) {
        Serial.printf("Invalid profile index: %d\n", profileIndex);
        return;
    }
    selectProfile(profileIndex, 1500);
}

bool ProfileManager::exists(int profileIndex) const {
    return profileIndex >= 0 && profileIndex < MAX_PROFILES && names[profileIndex][0] != '\0';
}

const char* ProfileManager::getName(int profileIndex) const {
    return exists(profileIndex) ? names[profileIndex] : "";
}

const char* ProfileManager::addProfile(String name) {
    name.trim();
    name.toUpperCase();
    if (name.length() == 0 || name.length() > PROFILE_NAME_LENGTH) {
        return "The name needs 1 to 8 characters";
    }
    for (size_t i = 0; i < name.length(); ++i) {
        const char c = name[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-')) {
            return "Use only letters, numbers, spaces and -";
        }
    }
    int slot = -1;
    for (int i = 0; i < MAX_PROFILES; ++i) {
        if (name == names[i]) {
            return "This name already exists";
        }
        if (slot < 0 && !exists(i)) {
            slot = i;
        }
    }
    if (slot < 0) {
        return "No free profile, delete one first";
    }

    // Current settings as the starting point
    if (!saveSettingsForProfile(slot) || !saveProfileName(slot, name)) {
        return "The profile could not be saved";
    }
    strlcpy(names[slot], name.c_str(), sizeof(names[slot]));
    setProfile(slot);
    return nullptr;
}

bool ProfileManager::deleteProfile(int profileIndex) {
    if (!exists(profileIndex) || isBuiltIn(profileIndex)) {
        return false;
    }
    if (currentProfile == profileIndex) {
        setProfile(0);
    }
    names[profileIndex][0] = '\0';
    deleteProfileSettings(profileIndex);
    Serial.printf("Profile %d deleted\n", profileIndex + 1);
    return true;
}

int ProfileManager::getCurrentProfile() const {
    return currentProfile;
}

const char* ProfileManager::getCurrentModeName() const {
    return names[currentProfile];
}

bool ProfileManager::isManualMode() const {
    return manualMode;
}

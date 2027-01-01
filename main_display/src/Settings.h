#pragma once
#include <Preferences.h>  // Replace EEPROM with Preferences
#include "StateManager.h"

void loadSettings();
void saveSettings();

// Declare global variables for profile management
// 0: SURF, 1: SKIM, 2: SMOOTH, 3: MANUAL, 4 and up: added by the rider
extern int currentProfile;

// Declare the function to load settings for a specific profile
void loadSettingsForProfile(int profile);

// Declare the function to save settings for a specific profile
bool saveSettingsForProfile(int profile);

// Names of the profiles added by the rider, empty if the slot is free
String loadProfileName(int profile);
bool saveProfileName(int profile, const String& name);
void deleteProfileSettings(int profile);

// Global settings, the same for all profiles: starter time, stop cooldown, servo angles, remote stop delay
void loadGlobalSettings();
bool saveGlobalSettings();

// Pair ID shared with the paired Remote, 0 if this Main Unit was never paired
uint16_t loadPairId();
bool savePairId(uint16_t pairId);

// Wi-Fi access point password. WPA2 needs 8 to 63 printable ASCII characters.
extern const char* const DEFAULT_WIFI_PASSWORD;
String loadWifiPassword();
bool isValidWifiPassword(const String& password);
bool saveWifiPassword(const String& password);
bool usesDefaultWifiPassword();

// Declare statistics functions
void loadStats();
void saveStats();
void flushStats();
void incrementStarts();
void addRuntime(unsigned long seconds);
void resetStats();

extern unsigned long starterRelayTime;
extern int stage1SpeedPercentage;  // Target speed for stage 1 (5-100)
extern unsigned long stage1Duration; // ms – ramp to stage1SpeedPercentage
extern int stage2SpeedPercentage;  // Target speed for stage 2 (5-100)
extern unsigned long stage2Duration; // ms – ramp from stage1SpeedPercentage to stage2SpeedPercentage
extern unsigned long stage3Duration; // ms – ramp from stage2SpeedPercentage down to target percentage
extern int gasIdleAngle;
extern int gasMaxAngle;
extern int chokeAngle;
extern int brakeAngle;
extern unsigned long stopCooldownDuration;
extern bool manualMode;
extern StateManager state;

// Remote-specific settings (synced automatically in every MainStatusPacket reply)
extern unsigned long remoteStopDelayMs; // Configurable delay before stopping motor (ms)

// Persistent statistics
extern unsigned long totalStarts;
extern unsigned long totalRuntimeSeconds;

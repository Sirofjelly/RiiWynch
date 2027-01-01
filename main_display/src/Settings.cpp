#include <Preferences.h>
#include "Servos.h"
#include "StartupManager.h"
#include "Relays.h"
#include "StateManager.h"
#include "Settings.h"
#include "ProfileManager.h"

// Forward declarations of functions
void loadSettings();
void saveSettings();
void loadSettingsForProfile(int profileIndex);
void saveSettingsForProfile(int profileIndex);

// Forward declaration for global ProfileManager accessor
extern ProfileManager& getGlobalProfileManager();

// Create a preferences instance
Preferences preferences;

unsigned long starterRelayTime = 1500;
int stage1SpeedPercentage = 30;           // % of max speed (5-100)
unsigned long stage1Duration = 1000;      // ms
int stage2SpeedPercentage = 100;           // % of max speed (5-100) - stage 2 target speed
unsigned long stage2Duration = 2000;      // ms
unsigned long stage3Duration = 1500;      // ms
int gasIdleAngle = 15;
int gasMaxAngle = 65;
int chokeAngle = 55;
int brakeAngle = 55;
unsigned long stopCooldownDuration = 3000;
bool manualMode = false;

// Define global variables for profile management
const int totalProfiles = 4; // Updated to 4 profiles

// Ensure `currentProfile` is defined only here
int currentProfile = 0;

// Remote-specific settings - default values
unsigned long remoteStopDelayMs = 1000; // 1 second default delay

// Define persistent statistics
unsigned long totalStarts = 0;
unsigned long totalRuntimeSeconds = 0;
static unsigned long unsavedRuntimeSeconds = 0;
static const unsigned long STATS_SAVE_INTERVAL_SECONDS = 60;

void loadSettings() {
  // loadSettingsForProfile() owns the Preferences session; avoid nested begin()/end().
  loadSettingsForProfile(currentProfile);
}

void saveSettings() {
  // Use the profile-specific save function with the current profile
  saveSettingsForProfile(currentProfile);
  
  Serial.println("💾 Settings saved to the current profile.");
}

// Implement the function to load settings for a specific profile
void loadSettingsForProfile(int profileIndex) {
    Serial.printf("📂 Loading profile %d from preferences...\n", profileIndex + 1);
    
    // Begin preferences with "riiwynch" namespace, read-write mode
    if (!preferences.begin("riiwynch", false)) {
        Serial.println("⚠️ Failed to initialize Preferences");
        return;
    }
    
    // Check if this profile exists (using a flag)
    String profileKey = "prof_init_" + String(profileIndex);
    bool profileExists = preferences.getBool(profileKey.c_str(), false);

    if (!profileExists) {
        Serial.println("⚠️ Profile not initialized — initializing with defaults.");
        
        // Set default values for this profile
        starterRelayTime     = 1500;
        stage1SpeedPercentage = 30;
        stage1Duration        = 1000;
        stage2SpeedPercentage = 100;
        stage2Duration        = 2000;
        stage3Duration        = 1500;
        gasIdleAngle         = 15;
        gasMaxAngle          = 65;
        chokeAngle           = 55;
        brakeAngle           = 55;
        stopCooldownDuration = 3000;
        manualMode           = (profileIndex == 3);
        
        // Close this session before saveSettingsForProfile() opens its own session
        preferences.end();
        saveSettingsForProfile(profileIndex);
        return;
    }

    // Cache the old values for comparison
    unsigned long oldStarterTime = starterRelayTime;
    int oldGasIdle = gasIdleAngle;
    
    // Create keys for this profile
    String baseKey = "p" + String(profileIndex) + "_";
    
    // Load settings from this profile's section
    starterRelayTime     = preferences.getULong(String(baseKey + "starter").c_str(), 1500);
    stage1SpeedPercentage = preferences.getInt(String(baseKey + "s1spd").c_str(), 30);
    stage1Duration        = preferences.getULong(String(baseKey + "s1dur").c_str(), 1000);
    stage2SpeedPercentage = preferences.getInt(String(baseKey + "s2spd").c_str(), 100);
    stage2Duration        = preferences.getULong(String(baseKey + "s2dur").c_str(), 2000);
    stage3Duration        = preferences.getULong(String(baseKey + "s3dur").c_str(), 1500);
    gasIdleAngle         = preferences.getInt(String(baseKey + "gasidle").c_str(), 15);
    gasMaxAngle          = preferences.getInt(String(baseKey + "gasmax").c_str(), 65);
    chokeAngle           = preferences.getInt(String(baseKey + "choke").c_str(), 55);
    brakeAngle           = preferences.getInt(String(baseKey + "brake").c_str(), 55);
    stopCooldownDuration = preferences.getULong(String(baseKey + "cooldown").c_str(), 3000);
    // Manual mode is selected by profile index, not by persisted profile payload.
    manualMode           = (profileIndex == 3);
    
    Serial.printf("✅ Loaded profile %d from preferences\n", profileIndex + 1);
    Serial.printf("  Starter Relay Time: %lu ms (was %lu)\n", starterRelayTime, oldStarterTime);
    Serial.printf("  Gas Idle Angle: %d° (was %d)\n", gasIdleAngle, oldGasIdle);
    
    // Close preferences
    preferences.end();
}

void saveSettingsForProfile(int profileIndex) {
    Serial.printf("💾 Saving profile %d with values:\n", profileIndex + 1);
    Serial.printf("  Starter Relay Time: %lu ms\n", starterRelayTime);
    Serial.printf("  Gas Idle Angle: %d°\n", gasIdleAngle);
    
    // Begin preferences with "riiwynch" namespace, read-write mode
    if (!preferences.begin("riiwynch", false)) {
        Serial.println("⚠️ Failed to initialize Preferences");
        return;
    }
    
    // Create keys for this profile
    String baseKey = "p" + String(profileIndex) + "_";
    
    // Mark this profile as initialized
    String profileKey = "prof_init_" + String(profileIndex);
    bool ok = preferences.putBool(profileKey.c_str(), true) > 0;

    // Save all settings and check each byte-count return value as a boolean
    ok = ok && (preferences.putULong(String(baseKey + "starter").c_str(), starterRelayTime) > 0);
    ok = ok && (preferences.putInt(String(baseKey + "s1spd").c_str(), stage1SpeedPercentage) > 0);
    ok = ok && (preferences.putULong(String(baseKey + "s1dur").c_str(), stage1Duration) > 0);
    ok = ok && (preferences.putInt(String(baseKey + "s2spd").c_str(), stage2SpeedPercentage) > 0);
    ok = ok && (preferences.putULong(String(baseKey + "s2dur").c_str(), stage2Duration) > 0);
    ok = ok && (preferences.putULong(String(baseKey + "s3dur").c_str(), stage3Duration) > 0);
    ok = ok && (preferences.putInt(String(baseKey + "gasidle").c_str(), gasIdleAngle) > 0);
    ok = ok && (preferences.putInt(String(baseKey + "gasmax").c_str(), gasMaxAngle) > 0);
    ok = ok && (preferences.putInt(String(baseKey + "choke").c_str(), chokeAngle) > 0);
    ok = ok && (preferences.putInt(String(baseKey + "brake").c_str(), brakeAngle) > 0);
    ok = ok && (preferences.putULong(String(baseKey + "cooldown").c_str(), stopCooldownDuration) > 0);
    // Persist a deterministic value for backward compatibility with existing keys.
    ok = ok && (preferences.putBool(String(baseKey + "manual").c_str(), profileIndex == 3) > 0);

    preferences.end();

    if (ok) {
        Serial.println("✅ Settings successfully saved to preferences");
    } else {
        Serial.println("⚠️ Failed to save one or more settings to preferences. Possible NVS corruption or out of space.");
    }
}

// Global Settings Functions (non-profile settings)
void loadGlobalSettings() {
    Serial.println("📡 Loading global settings from preferences...");
    
    if (!preferences.begin("riiwynch", false)) {
        Serial.println("⚠️ Failed to initialize Preferences for global settings");
        return;
    }
    
    bool globalExists = preferences.getBool("global_init", false);

    if (!globalExists) {
        Serial.println("⚠️ Global settings not initialized — initializing with defaults.");
        preferences.end();
        saveGlobalSettings();
        return;
    }

    remoteStopDelayMs = constrain(preferences.getULong("stop_delay_ms", 1000), 0UL, 30000UL);
    Serial.printf("✅ Loaded global settings: Remote Stop Delay = %lu ms\n", remoteStopDelayMs);
    preferences.end();
}

void saveGlobalSettings() {
    Serial.printf("💾 Saving global settings (Remote Stop Delay = %lu ms)...\n", remoteStopDelayMs);
    
    if (!preferences.begin("riiwynch", false)) {
        Serial.println("⚠️ Failed to initialize Preferences for global settings");
        return;
    }
    
    bool ok = preferences.putBool("global_init", true) > 0;
    ok = ok && (preferences.putULong("stop_delay_ms", remoteStopDelayMs) > 0);
    preferences.end();

    if (ok) {
        Serial.println("✅ Global settings successfully saved to preferences");
    } else {
        Serial.println("⚠️ Failed to save global settings to preferences.");
    }
}

uint16_t loadPairId() {
    if (!preferences.begin("riiwynch", false)) {
        Serial.println("⚠️ Failed to initialize Preferences for pairing");
        return 0;
    }
    uint16_t pairId = preferences.getUShort("pair_id", 0);
    preferences.end();
    return pairId;
}

bool savePairId(uint16_t pairId) {
    if (!preferences.begin("riiwynch", false)) {
        Serial.println("⚠️ Failed to initialize Preferences for pairing");
        return false;
    }
    bool ok = preferences.putUShort("pair_id", pairId) > 0;
    preferences.end();
    return ok;
}

const char* const DEFAULT_WIFI_PASSWORD = "123456789";

bool isValidWifiPassword(const String& password) {
    if (password.length() < 8 || password.length() > 63) {
        return false;
    }
    for (size_t i = 0; i < password.length(); ++i) {
        if (password[i] < 32 || password[i] > 126) {
            return false;
        }
    }
    return true;
}

String loadWifiPassword() {
    String password;
    if (preferences.begin("riiwynch", false)) {
        if (preferences.isKey("wifi_pass")) {
            password = preferences.getString("wifi_pass", "");
        }
        preferences.end();
    }
    return isValidWifiPassword(password) ? password : String(DEFAULT_WIFI_PASSWORD);
}

bool saveWifiPassword(const String& password) {
    if (!isValidWifiPassword(password) || !preferences.begin("riiwynch", false)) {
        return false;
    }
    bool ok = preferences.putString("wifi_pass", password) > 0;
    preferences.end();
    return ok;
}

void loadStats() {
    if (!preferences.begin("riiwynch", false)) {
        Serial.println("⚠️ Failed to initialize Preferences for stats");
        return;
    }
    totalStarts = preferences.getULong("stats_starts", 0);
    totalRuntimeSeconds = preferences.getULong("stats_runtime", 0);
    unsavedRuntimeSeconds = 0;
    preferences.end();
    Serial.printf("📊 Loaded Stats - Starts: %lu, Runtime: %lu sec\n", totalStarts, totalRuntimeSeconds);
}

void saveStats() {
    if (!preferences.begin("riiwynch", false)) { // false = read-write
        Serial.println("⚠️ Failed to initialize Preferences for stats");
        return;
    }
    bool ok = preferences.putULong("stats_starts", totalStarts) > 0;
    ok = ok && (preferences.putULong("stats_runtime", totalRuntimeSeconds) > 0);
    preferences.end();
    if (ok) {
        unsavedRuntimeSeconds = 0;
        Serial.println("📊 Stats saved.");
    } else {
        Serial.println("⚠️ Failed to save stats to preferences.");
    }
}

void flushStats() {
    if (unsavedRuntimeSeconds > 0) {
        saveStats();
    }
}

void incrementStarts() {
    totalStarts++;
    saveStats();
}

void addRuntime(unsigned long seconds) {
    totalRuntimeSeconds += seconds;
    unsavedRuntimeSeconds += seconds;
    if (unsavedRuntimeSeconds >= STATS_SAVE_INTERVAL_SECONDS) {
        saveStats();
    }
}

void resetStats() {
    totalStarts = 0;
    totalRuntimeSeconds = 0;
    unsavedRuntimeSeconds = 0;
    saveStats();
    Serial.println("📊 Stats have been reset.");
}

// Wrapper functions to interface with ProfileManager
int getCurrentProfile() {
    return getGlobalProfileManager().getCurrentProfile();
}

bool isManualMode() {
    return getGlobalProfileManager().isManualMode();
}

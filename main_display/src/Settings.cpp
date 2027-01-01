#include <Preferences.h>
#include "Servos.h"
#include "StartupManager.h"
#include "Relays.h"
#include "StateManager.h"
#include "Settings.h"
#include "ProfileManager.h"
#include "RideLog.h"

// Forward declarations of functions
void loadSettings();
void saveSettings();
void loadSettingsForProfile(int profileIndex);
bool saveSettingsForProfile(int profileIndex);

// Forward declaration for global ProfileManager accessor
extern ProfileManager& getGlobalProfileManager();

// Create a preferences instance
Preferences preferences;

// Start ramp of a profile that has not been saved yet
static const int DEFAULT_STAGE1_SPEED = 15;               // % of max speed (5-100)
static const unsigned long DEFAULT_STAGE1_DURATION = 4000; // ms
static const int DEFAULT_STAGE2_SPEED = 70;
static const unsigned long DEFAULT_STAGE2_DURATION = 3000;
static const unsigned long DEFAULT_STAGE3_DURATION = 2000;

int stage1SpeedPercentage = DEFAULT_STAGE1_SPEED;
unsigned long stage1Duration = DEFAULT_STAGE1_DURATION;
int stage2SpeedPercentage = DEFAULT_STAGE2_SPEED;
unsigned long stage2Duration = DEFAULT_STAGE2_DURATION;
unsigned long stage3Duration = DEFAULT_STAGE3_DURATION;

// The same for all profiles; these values apply until others are saved
unsigned long starterRelayTime = 1000;     // ms
unsigned long stopCooldownDuration = 3000; // ms
int gasIdleAngle = 10;
int gasMaxAngle = 60;
int chokeAngle = 73;
int brakeAngle = 55;
bool manualMode = false;

// Define global variables for profile management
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
        stage1SpeedPercentage = DEFAULT_STAGE1_SPEED;
        stage1Duration        = DEFAULT_STAGE1_DURATION;
        stage2SpeedPercentage = DEFAULT_STAGE2_SPEED;
        stage2Duration        = DEFAULT_STAGE2_DURATION;
        stage3Duration        = DEFAULT_STAGE3_DURATION;
        manualMode           = (profileIndex == 3);
        
        // Close this session before saveSettingsForProfile() opens its own session
        preferences.end();
        saveSettingsForProfile(profileIndex);
        return;
    }

    // Create keys for this profile
    String baseKey = "p" + String(profileIndex) + "_";
    
    // Load settings from this profile's section
    stage1SpeedPercentage = preferences.getInt(String(baseKey + "s1spd").c_str(), DEFAULT_STAGE1_SPEED);
    stage1Duration        = preferences.getULong(String(baseKey + "s1dur").c_str(), DEFAULT_STAGE1_DURATION);
    stage2SpeedPercentage = preferences.getInt(String(baseKey + "s2spd").c_str(), DEFAULT_STAGE2_SPEED);
    stage2Duration        = preferences.getULong(String(baseKey + "s2dur").c_str(), DEFAULT_STAGE2_DURATION);
    stage3Duration        = preferences.getULong(String(baseKey + "s3dur").c_str(), DEFAULT_STAGE3_DURATION);
    // Manual mode is selected by profile index, not by persisted profile payload.
    manualMode           = (profileIndex == 3);
    
    Serial.printf("✅ Loaded profile %d from preferences\n", profileIndex + 1);
    
    // Close preferences
    preferences.end();
}

bool saveSettingsForProfile(int profileIndex) {
    Serial.printf("💾 Saving profile %d\n", profileIndex + 1);
    
    // Begin preferences with "riiwynch" namespace, read-write mode
    if (!preferences.begin("riiwynch", false)) {
        Serial.println("⚠️ Failed to initialize Preferences");
        return false;
    }
    
    // Create keys for this profile
    String baseKey = "p" + String(profileIndex) + "_";
    
    // Mark this profile as initialized
    String profileKey = "prof_init_" + String(profileIndex);
    bool ok = preferences.putBool(profileKey.c_str(), true) > 0;

    // Save all settings and check each byte-count return value as a boolean
    ok = ok && (preferences.putInt(String(baseKey + "s1spd").c_str(), stage1SpeedPercentage) > 0);
    ok = ok && (preferences.putULong(String(baseKey + "s1dur").c_str(), stage1Duration) > 0);
    ok = ok && (preferences.putInt(String(baseKey + "s2spd").c_str(), stage2SpeedPercentage) > 0);
    ok = ok && (preferences.putULong(String(baseKey + "s2dur").c_str(), stage2Duration) > 0);
    ok = ok && (preferences.putULong(String(baseKey + "s3dur").c_str(), stage3Duration) > 0);
    // Persist a deterministic value for backward compatibility with existing keys.
    ok = ok && (preferences.putBool(String(baseKey + "manual").c_str(), profileIndex == 3) > 0);

    preferences.end();

    if (ok) {
        Serial.println("✅ Settings successfully saved to preferences");
    } else {
        Serial.println("⚠️ Failed to save one or more settings to preferences. Possible NVS corruption or out of space.");
    }
    return ok;
}

static String profileNameKey(int profileIndex) {
    return "p" + String(profileIndex) + "_name";
}

String loadProfileName(int profileIndex) {
    String name;
    if (preferences.begin("riiwynch", false)) {
        const String key = profileNameKey(profileIndex);
        if (preferences.isKey(key.c_str())) {
            name = preferences.getString(key.c_str(), "");
        }
        preferences.end();
    }
    return name;
}

bool saveProfileName(int profileIndex, const String& name) {
    if (!preferences.begin("riiwynch", false)) {
        return false;
    }
    const bool ok = preferences.putString(profileNameKey(profileIndex).c_str(), name) > 0;
    preferences.end();
    return ok;
}

void deleteProfileSettings(int profileIndex) {
    if (!preferences.begin("riiwynch", false)) {
        return;
    }
    // The name goes first: without it the slot counts as free, even if the rest fails
    preferences.remove(profileNameKey(profileIndex).c_str());
    preferences.remove(("prof_init_" + String(profileIndex)).c_str());
    static const char* const KEYS[] = {"starter", "s1spd", "s1dur", "s2spd", "s2dur", "s3dur",
                                       "gasidle", "gasmax", "choke", "brake", "cooldown", "manual"};
    for (const char* key : KEYS) {
        // Starter time, cooldown and servo angles only exist in profiles saved by older firmware
        const String fullKey = "p" + String(profileIndex) + "_" + key;
        if (preferences.isKey(fullKey.c_str())) {
            preferences.remove(fullKey.c_str());
        }
    }
    preferences.end();
}

// Global settings: the same for all profiles
void loadGlobalSettings() {
    if (!preferences.begin("riiwynch", false)) {
        Serial.println("⚠️ Failed to initialize Preferences for global settings");
        return;
    }

    const bool engineSaved = preferences.isKey("eng_brake"); // Saved last
    if (engineSaved) {
        gasIdleAngle = preferences.getInt("eng_gasidle", gasIdleAngle);
        gasMaxAngle = preferences.getInt("eng_gasmax", gasMaxAngle);
        chokeAngle = preferences.getInt("eng_choke", chokeAngle);
        brakeAngle = preferences.getInt("eng_brake", brakeAngle);
        starterRelayTime = preferences.getULong("eng_starter", starterRelayTime);
        stopCooldownDuration = preferences.getULong("eng_cooldown", stopCooldownDuration);
    } else {
        // Older firmware kept these values in every profile. Take the longest cooldown, so that
        // no profile ends up with a shorter one, and the rest from the first profile (SURF).
        unsigned long longest = 0;
        for (int i = 0; i < RiiWynch::Protocol::MAX_PROFILES; ++i) {
            if (preferences.getBool(("prof_init_" + String(i)).c_str(), false)) {
                // A profile without a stored cooldown used the default of 3 seconds
                const unsigned long cooldown = preferences.getULong(("p" + String(i) + "_cooldown").c_str(), 3000);
                Serial.printf("  Cooldown of profile %d was %lu ms\n", i + 1, cooldown);
                longest = max(longest, cooldown);
            }
        }
        if (longest > 0) {
            stopCooldownDuration = longest;
        }
        if (preferences.isKey("p0_starter")) {
            starterRelayTime = preferences.getULong("p0_starter", starterRelayTime);
        }
        if (preferences.isKey("p0_brake")) {
            gasIdleAngle = preferences.getInt("p0_gasidle", gasIdleAngle);
            gasMaxAngle = preferences.getInt("p0_gasmax", gasMaxAngle);
            chokeAngle = preferences.getInt("p0_choke", chokeAngle);
            brakeAngle = preferences.getInt("p0_brake", brakeAngle);
        }
    }
    starterRelayTime = constrain(starterRelayTime, 100UL, 10000UL);
    stopCooldownDuration = constrain(stopCooldownDuration, 500UL, 30000UL);
    gasIdleAngle = constrain(gasIdleAngle, 0, 180);
    gasMaxAngle = constrain(gasMaxAngle, gasIdleAngle, 180);
    chokeAngle = constrain(chokeAngle, 0, 180);
    brakeAngle = constrain(brakeAngle, 0, 180);
    if (preferences.isKey("stop_delay_ms")) {
        remoteStopDelayMs = constrain(preferences.getULong("stop_delay_ms", remoteStopDelayMs), 0UL, 30000UL);
    }
    preferences.end();

    Serial.printf("✅ Global settings: Starter = %lu ms, Stop Cooldown = %lu ms, Remote Stop Delay = %lu ms\n",
                  starterRelayTime, stopCooldownDuration, remoteStopDelayMs);
    Serial.printf("  Servo angles: Gas %d to %d, Choke %d, Brake %d\n", gasIdleAngle, gasMaxAngle, chokeAngle, brakeAngle);
    if (!engineSaved) {
        saveGlobalSettings();
    }
}

bool saveGlobalSettings() {
    if (!preferences.begin("riiwynch", false)) {
        Serial.println("⚠️ Failed to initialize Preferences for global settings");
        return false;
    }
    bool ok = preferences.putULong("stop_delay_ms", remoteStopDelayMs) > 0;
    ok = ok && (preferences.putULong("eng_starter", starterRelayTime) > 0);
    ok = ok && (preferences.putULong("eng_cooldown", stopCooldownDuration) > 0);
    ok = ok && (preferences.putInt("eng_gasidle", gasIdleAngle) > 0);
    ok = ok && (preferences.putInt("eng_gasmax", gasMaxAngle) > 0);
    ok = ok && (preferences.putInt("eng_choke", chokeAngle) > 0);
    ok = ok && (preferences.putInt("eng_brake", brakeAngle) > 0);
    preferences.end();

    Serial.println(ok ? "✅ Global settings saved" : "⚠️ Failed to save global settings to preferences.");
    return ok;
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

// Kept in memory, because the web page asks for it every second
static bool defaultWifiPassword = true;

bool usesDefaultWifiPassword() {
    return defaultWifiPassword;
}

String loadWifiPassword() {
    String password;
    if (preferences.begin("riiwynch", false)) {
        if (preferences.isKey("wifi_pass")) {
            password = preferences.getString("wifi_pass", "");
        }
        preferences.end();
    }
    if (!isValidWifiPassword(password)) {
        password = DEFAULT_WIFI_PASSWORD;
    }
    defaultWifiPassword = (password == DEFAULT_WIFI_PASSWORD);
    return password;
}

bool saveWifiPassword(const String& password) {
    if (!isValidWifiPassword(password) || !preferences.begin("riiwynch", false)) {
        return false;
    }
    bool ok = preferences.putString("wifi_pass", password) > 0;
    preferences.end();
    if (ok) {
        defaultWifiPassword = (password == DEFAULT_WIFI_PASSWORD);
    }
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
    clearRideLog();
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

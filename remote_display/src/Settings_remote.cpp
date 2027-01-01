#include <Preferences.h>
#include "Settings_remote.h"

Preferences preferences;

// Remote-specific settings - default value (automatically synced from MainStatusPacket)
unsigned long remoteStopDelayMs = 1000;

void loadRemoteSettings() {
    Serial.println("📡 [Remote] Loading remote settings from preferences...");

    if (!preferences.begin("riiwynch_remote", false)) {
        Serial.println("⚠️ [Remote] Failed to initialize Preferences");
        return;
    }

    bool initialized = preferences.getBool("global_init", false);
    if (!initialized) {
        Serial.println("⚠️ [Remote] Settings not initialized — saving defaults.");
        preferences.end();
        saveRemoteSettings();
        return;
    }

    remoteStopDelayMs = constrain(preferences.getULong("stop_delay_ms", 1000), 0UL, 30000UL);
    Serial.printf("✅ [Remote] Loaded Stop Delay: %lu ms\n", remoteStopDelayMs);
    preferences.end();
}

void saveRemoteSettings() {
    if (!preferences.begin("riiwynch_remote", false)) {
        Serial.println("⚠️ [Remote] Failed to initialize Preferences for save");
        return;
    }

    bool ok = preferences.putBool("global_init", true) > 0;
    ok = ok && (preferences.putULong("stop_delay_ms", remoteStopDelayMs) > 0);
    preferences.end();

    if (ok) {
        Serial.printf("💾 [Remote] Saved Stop Delay: %lu ms\n", remoteStopDelayMs);
    } else {
        Serial.println("⚠️ [Remote] Failed to save remote settings to preferences.");
    }
}

uint16_t loadPairId() {
    if (!preferences.begin("riiwynch_remote", false)) {
        Serial.println("⚠️ [Remote] Failed to initialize Preferences for pairing");
        return 0;
    }
    uint16_t pairId = preferences.getUShort("pair_id", 0);
    preferences.end();
    return pairId;
}

bool savePairId(uint16_t pairId) {
    if (!preferences.begin("riiwynch_remote", false)) {
        Serial.println("⚠️ [Remote] Failed to initialize Preferences for pairing");
        return false;
    }
    bool ok = preferences.putUShort("pair_id", pairId) > 0;
    preferences.end();
    return ok;
}

void applyReceivedRemoteSettings(unsigned long stopDelayMs) {
    unsigned long clampedDelayMs = constrain(stopDelayMs, 0UL, 30000UL);
    if (remoteStopDelayMs == clampedDelayMs) {
        return;
    }

    Serial.printf("📡 [Remote] Stop Delay updated from Main: %lu ms -> %lu ms\n",
                  remoteStopDelayMs, clampedDelayMs);
    remoteStopDelayMs = clampedDelayMs;
    saveRemoteSettings();
}
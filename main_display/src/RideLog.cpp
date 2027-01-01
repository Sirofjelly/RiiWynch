#include "RideLog.h"
#include "Settings.h"
#include <Preferences.h>

static RideRecord rides[RIDE_LOG_SIZE] = {};
static RideRecord* activeRide = nullptr;
static RideRecord* changedRide = nullptr;
static unsigned long rideStartMs = 0;

static String slotKey(int slot) {
    return "ride_" + String(slot);
}

void loadRideLog() {
    Preferences prefs;
    if (!prefs.begin("riiwynch", false)) {
        return;
    }
    for (int i = 0; i < RIDE_LOG_SIZE; ++i) {
        const String key = slotKey(i);
        if (!prefs.isKey(key.c_str()) ||
            prefs.getBytes(key.c_str(), &rides[i], sizeof(RideRecord)) != sizeof(RideRecord)) {
            rides[i] = {};
        }
        rides[i].mode[sizeof(rides[i].mode) - 1] = '\0';
    }
    prefs.end();
}

void clearRideLog() {
    activeRide = nullptr;
    changedRide = nullptr;
    Preferences prefs;
    const bool open = prefs.begin("riiwynch", false);
    for (int i = 0; i < RIDE_LOG_SIZE; ++i) {
        const String key = slotKey(i);
        if (open && prefs.isKey(key.c_str())) {
            prefs.remove(key.c_str());
        }
        rides[i] = {};
    }
    prefs.end();
}

// Called right after the start was counted in totalStarts
void beginRide(bool remote, const char* mode) {
    activeRide = &rides[totalStarts % RIDE_LOG_SIZE];
    *activeRide = {};
    activeRide->number = totalStarts;
    activeRide->remote = remote ? 1 : 0;
    activeRide->end = static_cast<uint8_t>(RideEnd::MAIN_RESTARTED);
    strlcpy(activeRide->mode, mode, sizeof(activeRide->mode));
    rideStartMs = millis();
    changedRide = activeRide;
}

void updateRideSignal(float rssi, uint16_t remoteBatteryMv) {
    if (activeRide == nullptr) {
        return;
    }
    if (rssi > -200.0f && rssi < 0.0f) {
        const int16_t value = static_cast<int16_t>(lroundf(rssi));
        if (activeRide->weakestRssi == 0 || value < activeRide->weakestRssi) {
            activeRide->weakestRssi = value;
        }
    }
    activeRide->remoteBatteryMv = remoteBatteryMv;
}

void endRide(RideEnd end) {
    if (activeRide == nullptr) {
        return;
    }
    const unsigned long seconds = (millis() - rideStartMs + 500) / 1000;
    activeRide->durationSeconds = static_cast<uint16_t>(min(seconds, 65535UL));
    activeRide->end = static_cast<uint8_t>(end);
    Serial.printf("[Main] Ride %lu: %s, %u s, %s, %d dBm, %u mV\n",
                  static_cast<unsigned long>(activeRide->number), activeRide->mode,
                  activeRide->durationSeconds, getRideEndText(*activeRide),
                  activeRide->weakestRssi, activeRide->remoteBatteryMv);
    changedRide = activeRide;
    activeRide = nullptr;
}

void saveRideLogIfNeeded() {
    if (changedRide == nullptr) {
        return;
    }
    const RideRecord* ride = changedRide;
    changedRide = nullptr;

    Preferences prefs;
    bool ok = prefs.begin("riiwynch", false);
    ok = ok && prefs.putBytes(slotKey(ride - rides).c_str(), ride, sizeof(RideRecord)) == sizeof(RideRecord);
    prefs.end();
    if (!ok) {
        Serial.println("[Main] Failed to save the ride log");
    }
}

const RideRecord* getRide(int index) {
    if (index < 0 || index >= RIDE_LOG_SIZE || totalStarts <= static_cast<unsigned long>(index)) {
        return nullptr;
    }
    const unsigned long number = totalStarts - index;
    const RideRecord& ride = rides[number % RIDE_LOG_SIZE];
    return ride.number == number ? &ride : nullptr;
}

bool isRideActive(const RideRecord& ride) {
    return &ride == activeRide;
}

const char* getRideEndText(const RideRecord& ride) {
    switch (static_cast<RideEnd>(ride.end)) {
        case RideEnd::RELEASED:         return "Released";
        case RideEnd::SIGNAL_LOST:      return "Signal lost";
        case RideEnd::STOP_BUTTON:      return "Stop button";
        case RideEnd::REMOTE_RESTARTED: return "Remote restarted";
        case RideEnd::MAIN_RESTARTED:
        default:                        return "Main unit restarted";
    }
}

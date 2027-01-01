#pragma once
#include <Arduino.h>

// Log of the last rides, kept in flash and shown on the Stats page.

enum class RideEnd : uint8_t {
    MAIN_RESTARTED = 0, // Also the value while riding, so it remains if the Main Unit restarts
    RELEASED       = 1,
    SIGNAL_LOST    = 2,
    STOP_BUTTON    = 3,
    REMOTE_RESTARTED = 4
};

struct RideRecord {
    uint32_t number;          // Start count when the ride began, 0 = empty slot
    uint16_t durationSeconds;
    int16_t  weakestRssi;     // dBm, 0 = no Remote signal during the ride
    uint16_t remoteBatteryMv; // Last value during the ride, 0 = unknown
    uint8_t  remote;          // 1 = started by the Remote, 0 = at the Main Unit
    uint8_t  end;             // RideEnd
    char     mode[9];
};

static constexpr int RIDE_LOG_SIZE = 20;

void loadRideLog();
void clearRideLog();

void beginRide(bool remote, const char* mode);
// Called for every poll from the Remote, also when the ride was started at the Main Unit
void updateRideSignal(float rssi, uint16_t remoteBatteryMv);
void endRide(RideEnd end);

// Writes a changed ride to flash. Called after the outputs are updated, so that a flash write
// never delays an engine stop.
void saveRideLogIfNeeded();

// index 0 = latest ride. Returns nullptr when there are no more rides.
const RideRecord* getRide(int index);
const char* getRideEndText(const RideRecord& ride);
bool isRideActive(const RideRecord& ride);

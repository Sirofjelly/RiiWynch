#pragma once
#include <Preferences.h>

// Remote-specific persistent settings (radio profile is fixed in Protocol.h)
void loadRemoteSettings();
void saveRemoteSettings();
void applyReceivedRemoteSettings(unsigned long stopDelayMs);

// Pair ID shared with the paired Main Unit, 0 if this Remote was never paired
uint16_t loadPairId();
bool savePairId(uint16_t pairId);

extern unsigned long remoteStopDelayMs; // Configurable delay before stopping motor (ms)
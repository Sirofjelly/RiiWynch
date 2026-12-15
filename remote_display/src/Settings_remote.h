#pragma once
#include <Preferences.h>

// Remote-specific persistent settings (radio profile is fixed in Protocol.h)
void loadRemoteSettings();
void saveRemoteSettings();
void applyReceivedRemoteSettings(unsigned long stopDelayMs);

extern unsigned long remoteStopDelayMs; // Configurable delay before stopping motor (ms)
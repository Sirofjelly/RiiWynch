#pragma once

extern const int START_RELAY_PIN;
extern const int STOP_RELAY_PIN;

void setupRelays();
void updateRelays(bool isStopped, unsigned long stoppedSince, bool stopButtonHeld);
bool isStopRelayInCooldown();
extern unsigned long stopCooldownDuration;

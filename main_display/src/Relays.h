#pragma once

extern const int START_RELAY_PIN;
extern const int STOP_RELAY_PIN;

void setupRelays();
void updateRelays(bool stopState);
bool isStopRelayInCooldown();
extern unsigned long stopCooldownDuration;

#include <Arduino.h>
#include "Relays.h"
#include "Settings.h"

const int START_RELAY_PIN = 41;
const int STOP_RELAY_PIN  = 42;

unsigned long stopCooldownStart = 0;
bool stopCooldownActive = false;

void setupRelays() {
  pinMode(START_RELAY_PIN, OUTPUT);
  pinMode(STOP_RELAY_PIN, OUTPUT);

  digitalWrite(START_RELAY_PIN, HIGH);
  digitalWrite(STOP_RELAY_PIN, LOW);
}

// The cooldown runs once per stop, counted from the moment the ride stopped. Holding the
// stop button keeps restarting it, so it then counts from the release.
void updateRelays(bool isStopped, unsigned long stoppedSince, bool stopButtonHeld) {
  static bool wasStopped = false;
  static bool relayOn = false;

  if (stopButtonHeld) {
    stopCooldownStart = millis();
    stopCooldownActive = true;
  } else if (isStopped && !wasStopped) {
    stopCooldownStart = stoppedSince;
    stopCooldownActive = true;
  } else if (stopCooldownActive && millis() - stopCooldownStart >= stopCooldownDuration) {
    stopCooldownActive = false;
  }
  wasStopped = isStopped;

  const bool energize = stopButtonHeld || isStopped || stopCooldownActive;
  digitalWrite(STOP_RELAY_PIN, energize ? HIGH : LOW);
  if (energize != relayOn) {
    Serial.printf("[Main] Stop relay %s\n", energize ? "ON" : "OFF");
    relayOn = energize;
  }
}

bool isStopRelayInCooldown() {
  return stopCooldownActive;
}
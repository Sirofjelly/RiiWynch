#include <Arduino.h>
#include "Relays.h"
#include "Settings.h"

const int START_RELAY_PIN = 41;
const int STOP_RELAY_PIN  = 42;

// HIGH stops the engine. The stop relay's normally closed contact pulls the spark plug to
// ground, so the engine also stops when the relay has no power.

unsigned long stopCooldownStart = 0;
bool stopCooldownActive = false;

// A restart during a ride leaves the engine running with nobody in control, and the firmware
// cannot tell whether it runs. So every start of the Main Unit begins with a full stop cooldown.
void setupRelays() {
  // Set the levels before enabling the outputs, otherwise the active-LOW starter relay
  // would be switched on for a moment.
  digitalWrite(START_RELAY_PIN, HIGH);
  digitalWrite(STOP_RELAY_PIN, HIGH);
  pinMode(START_RELAY_PIN, OUTPUT);
  pinMode(STOP_RELAY_PIN, OUTPUT);
  digitalWrite(START_RELAY_PIN, HIGH);
  digitalWrite(STOP_RELAY_PIN, HIGH);

  stopCooldownStart = millis();
  stopCooldownActive = true;
}

// The cooldown runs once per stop, counted from the moment the ride stopped. Holding the
// stop button keeps restarting it, so it then counts from the release.
void updateRelays(bool isStopped, unsigned long stoppedSince, bool stopButtonHeld) {
  static bool wasStopped = false;
  static bool stopWasOn = false;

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

  const bool stopEngine = stopButtonHeld || isStopped || stopCooldownActive;
  digitalWrite(STOP_RELAY_PIN, stopEngine ? HIGH : LOW);
  if (stopEngine != stopWasOn) {
    Serial.printf("[Main] Engine stop %s\n", stopEngine ? "ON" : "OFF");
    stopWasOn = stopEngine;
  }
}

bool isStopRelayInCooldown() {
  return stopCooldownActive;
}
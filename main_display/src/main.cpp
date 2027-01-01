#include <Arduino.h>
#include <esp_task_wdt.h>
#include "Buttons.h"
#include "Relays.h"
#include "Servos.h"
#include "StartupManager.h"
#include "WebUI.h"
#include "DisplayManager.h"
#include "StateManager.h"
#include "Settings.h"
#include "LoRaManager.h"
#include "ProfileManager.h"
#include "Button.h"

// Component instances
DisplayManager display;
Button upButton(7);
Button downButton(40);
StateManager state;
ProfileManager profileManager(state, display, upButton, downButton);
LoRaManager loraManager(state, profileManager);

StateManager& getGlobalStateManager() {
  return state;
}

LoRaManager& getGlobalLoRaManager() {
  return loraManager;
}

ProfileManager& getGlobalProfileManager() {
  return profileManager;
}

void handleDisplayUpdates(bool isStopped);

static void setupWatchdog() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  esp_task_wdt_config_t wdtConfig = {
    .timeout_ms = 3000,
    .idle_core_mask = 0,
    .trigger_panic = true
  };
  if (esp_task_wdt_reconfigure(&wdtConfig) != ESP_OK) {
    esp_task_wdt_init(&wdtConfig);
  }
#else
  esp_task_wdt_init(3, true); // Arduino core 2.x: 3 s timeout, panic on expiry
#endif
  esp_task_wdt_add(NULL);
}

void setup() {
  Serial.begin(115200);
  Serial.println("Starting Setup (Fast LoRa Poll-Response v2)...");

  upButton.onPress([&]() {
    if (!profileManager.isInModeSwitchState()) {
      state.increase();
    }
  });
  upButton.onHold([&]() {
    if (!profileManager.isInModeSwitchState()) {
      state.increase();
    }
  }, 75);

  downButton.onPress([&]() {
    if (!profileManager.isInModeSwitchState()) {
      state.decrease();
    }
  });
  downButton.onHold([&]() {
    if (!profileManager.isInModeSwitchState()) {
      state.decrease();
    }
  }, 75);

  upButton.begin();
  downButton.begin();
  setupButtons();
  setupRelays();
  setupServos();
  setupStartup();
  setupWebUI();
  display.begin();

  loadGlobalSettings();
  loadStats();
  profileManager.begin();

  display.update(state.getDisplayedPercentage(),
                 loraManager.getCurrentRSSI(),
                 profileManager.getCurrentModeName(),
                 loraManager.isRemoteConnected());

  if (!loraManager.begin()) {
    Serial.println("Failed to initialize LoRa Manager!");
  }

  setupWatchdog();
  Serial.println("Setup complete.");
}

void loop() {
  esp_task_wdt_reset();

  // Read local buttons and update state machine timers
  upButton.update();
  downButton.update();
  state.update();

  const bool localStartPressed = isStartPressed();
  const bool localStopPressed = isStopPressed();

  static bool previousLocalStopPressed = false;
  const bool localStopJustPressed = localStopPressed && !previousLocalStopPressed;
  const bool localStopJustReleased = !localStopPressed && previousLocalStopPressed;

  // 1. Local Stop ALWAYS takes highest priority
  if (localStopJustPressed || (localStopPressed && state.getState() == StateManager::State::RUNNING)) {
    loraManager.onLocalStop();
  } else if (localStopPressed) {
    state.shouldStayStopped(true);
  } else if (localStopJustReleased) {
    state.shouldStayStopped(false);
  }
  previousLocalStopPressed = localStopPressed;

  // 2. Local Start (when Stop and cooldown are clear)
  const bool cooldownActive = isStopRelayInCooldown();
  if (!localStopPressed && !cooldownActive && localStartPressed) {
    loraManager.onLocalStart();
  }

  // 3. Process incoming Remote poll (if any), enforce 600ms remote fail-safe, and reply immediately
  loraManager.pollAndRespond(localStopPressed, cooldownActive, startupInProgress);

  // 4. Update hardware outputs
  const bool chokePressed = isChokePressed();
  const bool brakePressed = isBrakePressed();
  const bool isStopped = (state.getState() == StateManager::State::STOPPED);

  // Stop button always drives the stop relay, even when no ride is running
  updateRelays(isStopped || localStopPressed);
  updateServos(chokePressed, brakePressed);

  const bool disconnectedLocalOverrideActive = !loraManager.isRemoteConnected() &&
                                               state.getState() == StateManager::State::RUNNING;
  static bool lastDisconnectedLocalOverrideActive = false;
  if (disconnectedLocalOverrideActive != lastDisconnectedLocalOverrideActive) {
    Serial.printf("[Main] Local disconnect speed override %s\n",
                  disconnectedLocalOverrideActive ? "active" : "inactive");
    lastDisconnectedLocalOverrideActive = disconnectedLocalOverrideActive;
  }

  const bool startTrigger = !localStopPressed &&
                            !isStopRelayInCooldown() &&
                            state.getState() == StateManager::State::RUNNING &&
                            (localStartPressed || loraManager.isRemoteRideActive());
  const bool stopTrigger = localStopPressed || isStopped;
  updateStartup(startTrigger, stopTrigger, disconnectedLocalOverrideActive);

  // 5. Pause WebUI HTTP handling during active pulls so WiFi/NVS never adds control latency
  if (state.getState() != StateManager::State::RUNNING) {
    handleWebUI();
  }

  // 6. Mode switching & OLED refresh
  profileManager.update();
  profileManager.checkModeSwitch();
  handleDisplayUpdates(isStopped);

  // 7. Servo throttle control once startup ramp has handed over to MANUAL_CONTROL
  if (currentState == MANUAL_CONTROL) {
    if (loraManager.isRemoteConnected() ||
        state.getTargetPercentage() == 0 ||
        disconnectedLocalOverrideActive) {
      gasServo.write(calculateTargetAngle());
    }
  }

  delay(2);
}

void handleDisplayUpdates(bool isStopped) {
  static bool wasStopped = false;
  static bool lastModeActive = false;
  static unsigned long lastDisplayRefreshTime = 0;
  static constexpr unsigned long DISPLAY_REFRESH_INTERVAL = 250;

  const bool modeActive = display.isModeDisplayActive();
  const int dispPct = state.getDisplayedPercentage();
  const char* currentMode = profileManager.getCurrentModeName();
  const float currentRssi = loraManager.getCurrentRSSI();
  const bool isConnected = loraManager.isRemoteConnected();

  bool shouldRefreshDisplay = false;
  unsigned long now = millis();
  if (now - lastDisplayRefreshTime >= DISPLAY_REFRESH_INTERVAL) {
    shouldRefreshDisplay = true;
    lastDisplayRefreshTime = now;
  }

  if (isStopped) {
    if (!wasStopped || shouldRefreshDisplay) {
      display.drawStopScreen(dispPct, currentRssi, currentMode, isConnected);
    }
  } else {
    if (!modeActive && lastModeActive) {
      display.update(dispPct, currentRssi, currentMode, isConnected);
    }
    if (state.needsDisplayUpdate() || wasStopped || shouldRefreshDisplay) {
      state.updateDisplayStep();
      display.update(dispPct, currentRssi, currentMode, isConnected);
    }
  }

  wasStopped = isStopped;
  lastModeActive = modeActive;
}

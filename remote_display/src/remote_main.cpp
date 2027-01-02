#include <Arduino.h>
#include <Wire.h>
#include <esp_task_wdt.h>
#include "LoRaManager_remote.h"
#include "Button.h"
#include "DisplayManager_remote.h"
#include "StateManager_remote.h"
#include "Settings_remote.h"

using namespace RiiWynch::Protocol;

// ─────────────────────────────────────────
//         BASIC FORWARD DECLARATIONS
// ─────────────────────────────────────────
void incPct(int step);
void decPct(int step);
uint16_t readBattery();
void incPctSingle();
void decPctSingle();
void onMainStatusReceived(const MainStatusPacket& status, float rssi);

// ─────────────────────────────────────────
//            CONFIGURATION CONSTANTS
// ─────────────────────────────────────────
namespace Config {
    static constexpr unsigned long MENU_TIMEOUT_MS          = 1500;
    static constexpr unsigned long START_UPDATE_MS          = 250;
    static constexpr unsigned long TRIPLE_TAP_WINDOW        = 1500;
    static constexpr unsigned long MENU_SEND_INTERVAL_MS    = 150; // Speed to the Main Unit while it is being changed

    // Dead man's switch & dual-button gesture timings
    static constexpr unsigned long ARMING_DURATION_MS       = 1000;
    static constexpr unsigned long DUAL_PRESS_WINDOW_MS     = 150;
    static constexpr unsigned long DELAY_HOLD_MS            = 600;

    // Low-battery serial watchdog
    static constexpr unsigned long BAT_WATCHDOG_INTERVAL_MS = 15000;
    static constexpr uint16_t      BATTERY_WARN_MV          = 3500;
    static constexpr uint16_t      BATTERY_CRIT_MV          = 3300;
}

// ─── Managers and Components ───
DisplayManager_remote displayManager;
LoRaManager_remote loraManager;
StateManager_remote stateManager;
Button upButton(7);
Button downButton(4);

// ─── Pins ───
#define VEXT     21
#define VBAT     1  // Battery voltage pin for Heltec V3 is GPIO1 (voltage divider output)
#define ADC_CTRL 37 // ADC control pin (must be LOW to enable the onboard divider)

// ─── Application State ───
unsigned long lastDisplayUpdate = 0;
unsigned long armingStartTime = 0;
unsigned long startWaitBeginMs = 0;
unsigned long noButtonPressStartTime = 0;
bool stopDelayActive = false;  // Set by the rider for one ride only
bool delayOffNotice = false;   // Delay was dropped because the ride ended unexpectedly

// Buttons are ignored until both are released. Set at power-on, while pairing and after a ride
// was cut short, so a button that is still held can never start the engine again by itself.
bool waitForRelease = true;

unsigned long pollIntervalMs = TimingConfig::IDLE_POLL_INTERVAL_MS;

bool waitingForStartAcceptance = false;
uint16_t currentRideId = 0;
static int menuSentPct = 0;              // Speed last sent from the menu
static unsigned long menuSentMs = 0;
static unsigned long stopSentMs = 0; // Last stop sent by this Remote, 0 = none yet

bool hasSyncedInitialSpeed = false;
uint8_t lastSeenMainSpeedSeq = 0;

// Main Unit state from its latest status reply
static MainEngineState mainEngineState = MainEngineState::IDLE;
static uint8_t mainFlags = 0;

// Mode tracking
static uint8_t currentModeIdx = 0;
static const char* const builtInNames[BUILT_IN_PROFILES] = {"SURF", "SKIM", "SMOOTH", "MANUAL"};

// Name of a profile added by the rider, received in parts
static char customName[PROFILE_NAME_LENGTH + 1] = {};
static uint8_t customNameParts = 0; // One bit per part received

static const char* currentModeName() {
    if (currentModeIdx < BUILT_IN_PROFILES) return builtInNames[currentModeIdx];
    return customNameParts == (1 << NAME_PARTS) - 1 ? customName : "...";
}

static void updateMode(const MainStatusPacket& status) {
    static bool nameLogged = false;
    if (status.modeIdx != currentModeIdx) {
        currentModeIdx = status.modeIdx;
        customNameParts = 0;
        nameLogged = false;
    }
    if (currentModeIdx >= BUILT_IN_PROFILES) {
        const uint8_t part = status.ackSeq % NAME_PARTS;
        memcpy(customName + part * NAME_CHARS_PER_STATUS, status.namePart, NAME_CHARS_PER_STATUS);
        customNameParts |= 1 << part;
    }
    if (!nameLogged && strcmp(currentModeName(), "...") != 0) {
        Serial.printf("[Remote] Mode: %s\n", currentModeName());
        nameLogged = true;
    }
}

// Dual-button gesture FSM
enum class DualPressState { IDLE_WAIT, FIRST_DOWN, BOTH_DOWN };
static DualPressState dualState = DualPressState::IDLE_WAIT;
static unsigned long firstButtonTime = 0;
static unsigned long bothButtonsTime = 0;
static bool dualActionProcessed = false;

static uint16_t nextRideId() {
    currentRideId++;
    if (currentRideId == 0) {
        currentRideId = 1; // Reserve 0 for "no active ride"
    }
    return currentRideId;
}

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

// The Remote Stop Delay never carries over to another ride. If it was still set when the
// ride was cut short, tell the rider that it has to be set again.
static void handleAbortedRide() {
    waitForRelease = true;
    if (stopDelayActive) {
        stopDelayActive = false;
        delayOffNotice = true;
        Serial.println("[Remote] Delay dropped with the ride - set it again");
    }
}

// ─────────────────────────────────────────
//           LORA STATUS CALLBACK
// ─────────────────────────────────────────

void onMainStatusReceived(const MainStatusPacket& status, float rssi) {
    (void)rssi;

    mainEngineState = static_cast<MainEngineState>(status.engineState);
    mainFlags = status.flags;

    // 1. Sync mode & Remote Stop Delay continuously from Main's authoritative status
    updateMode(status);
    applyReceivedRemoteSettings(status.stopDelayMs);

    // 2. Sync target speed from Main whenever not editing in MENU or waiting for our own speed commit
    if (stateManager.getState() != StateManager_remote::State::MENU &&
        !loraManager.isSpeedUpdatePending()) {
        if (!hasSyncedInitialSpeed ||
            status.speedSeq != lastSeenMainSpeedSeq ||
            status.speedPct != stateManager.getTargetPercentage()) {
            stateManager.setTargetPercentage(status.speedPct);
            lastSeenMainSpeedSeq = status.speedSeq;
            hasSyncedInitialSpeed = true;
        }
    }

    // 3. Reconcile ride state with Main Unit
    const auto engineState = static_cast<MainEngineState>(status.engineState);
    const bool mainAcceptedOurRide =
        (currentRideId != 0) &&
        (status.activeRideId == currentRideId) &&
        (engineState == MainEngineState::STARTING || engineState == MainEngineState::RUNNING);

    if (stateManager.getState() == StateManager_remote::State::ARMING && waitingForStartAcceptance) {
        if (mainAcceptedOurRide) {
            Serial.printf("ARMING → CRUISING (ride #%u accepted by Main)\n", currentRideId);
            waitingForStartAcceptance = false;
            noButtonPressStartTime = 0;
            delayOffNotice = false;
            stateManager.switchToCruising();
        }
    } else if (stateManager.getState() == StateManager_remote::State::CRUISING) {
        if (!mainAcceptedOurRide) {
            Serial.printf("CRUISING → IDLE (Main terminated ride #%u, state=%u)\n",
                          currentRideId, static_cast<unsigned>(status.engineState));
            handleAbortedRide();
            stateManager.switchToIdle();
        }
    }
}

// ─────────────────────────────────────────
//           BUTTON HANDLING
// ─────────────────────────────────────────

void handleMenuNavigation(bool isUp) {
    if (stateManager.getState() != StateManager_remote::State::MENU) return;
    if (isUp) {
        incPctSingle();
    } else {
        decPctSingle();
    }
}

void enterMenuOnTriplePress() {
    if (stateManager.getState() != StateManager_remote::State::IDLE) return;

    static unsigned long lastTapTime = 0;
    static int tapCount = 0;

    // Both buttons together are the gesture for the hands-free delay, not taps
    if (upButton.isPressed() && downButton.isPressed()) {
        tapCount = 0;
        return;
    }

    if (millis() - lastTapTime > Config::TRIPLE_TAP_WINDOW) {
        tapCount = 0;
    }

    tapCount++;
    lastTapTime = millis();

    if (tapCount >= 3) {
        Serial.println("TRIPLE PRESS → MENU");
        stateManager.switchToMenu();
        menuSentPct = stateManager.getTargetPercentage();
        tapCount = 0;
    }
}

void handleUpButtonPress() {
    if (stateManager.getState() == StateManager_remote::State::IDLE) {
        enterMenuOnTriplePress();
    } else if (stateManager.getState() == StateManager_remote::State::MENU) {
        handleMenuNavigation(true);
    }
}

void handleDownButtonPress() {
    if (stateManager.getState() == StateManager_remote::State::IDLE) {
        enterMenuOnTriplePress();
    } else if (stateManager.getState() == StateManager_remote::State::MENU) {
        handleMenuNavigation(false);
    }
}

void incPct(int step) {
    if (stateManager.getState() == StateManager_remote::State::MENU) {
        stateManager.increasePercentage(step);
        Serial.printf("INC (%d) → %d\n", step, stateManager.getTargetPercentage());
    }
}

void decPct(int step) {
    if (stateManager.getState() == StateManager_remote::State::MENU) {
        stateManager.decreasePercentage(step);
        Serial.printf("DEC (%d) → %d\n", step, stateManager.getTargetPercentage());
    }
}

void incPctSingle() { incPct(1); }
void decPctSingle() { decPct(1); }

static void sendStop() {
    stopSentMs = millis();
    loraManager.triggerStopBurst();
}

// ─────────────────────────────────────────
//              DISPLAY LOGIC
// ─────────────────────────────────────────
// Large title for the start screen. While the Remote is not cruising it shows what the
// Main Unit reports, so the rider can see whether a start would be accepted.
static const char* startScreenTitle() {
    const auto st = stateManager.getState();
    if (st == StateManager_remote::State::CRUISING) return "CRUISE";
    if (loraManager.isPairing()) return "PAIR";
    // Allow for the longer gaps between polls while idle, but report a lost link quickly otherwise
    const unsigned long linkTimeoutMs = (pollIntervalMs == TimingConfig::IDLE_POLL_INTERVAL_MS)
        ? TimingConfig::LINK_TIMEOUT_MS
        : TimingConfig::RIDE_LINK_TIMEOUT_MS;
    if (!loraManager.isLinkAlive(linkTimeoutMs)) return "NO LINK";
    if (mainEngineState == MainEngineState::STOPPED || (mainFlags & MainFlags::LOCAL_STOP_HELD)) return "STOP";
    if (mainFlags & MainFlags::COOLDOWN_ACTIVE) return "WAIT";
    if (st == StateManager_remote::State::ARMING) return "ARMING";
    if (mainEngineState == MainEngineState::STARTING || mainEngineState == MainEngineState::RUNNING) {
        // Right after our own stop this is still the status from before it. If the engine keeps
        // running for longer than the failsafe allows, show that.
        const bool justStopped = stopSentMs != 0 && millis() - stopSentMs < TimingConfig::REMOTE_RUN_FAILSAFE_MS + 100;
        return justStopped ? "STOP" : "RUN";
    }
    return "READY";
}

void drawForState() {
    switch (stateManager.getState()) {
        case StateManager_remote::State::IDLE:
        case StateManager_remote::State::ARMING:
        case StateManager_remote::State::CRUISING: {
            const char* title = startScreenTitle();
            static const char* lastTitle = nullptr;
            if (title != lastTitle) {
                Serial.printf("[Remote] Screen: %s\n", title);
                lastTitle = title;
            }
            displayManager.drawStartScreen(
                stateManager.getTargetPercentage(),
                loraManager.getCurrentRSSI(),
                readBattery(),
                title,
                currentModeName(),
                stopDelayActive,
                remoteStopDelayMs,
                delayOffNotice
            );
            break;
        }
        case StateManager_remote::State::MENU:
            displayManager.drawMenuScreen(stateManager.getTargetPercentage());
            break;
    }
}

uint16_t readBattery() {
    const float VREF = 3.3f;
    const int MAX = 4095;
    // Calibrated divider ratio (measured display=3.4V vs actual=3.6V)
    const float DIV = 5.189f;
    const float MIN_VOLTAGE = 2.5f;
    const float MAX_VOLTAGE = 4.2f;

    digitalWrite(ADC_CTRL, LOW);
    delayMicroseconds(100);
    int raw = analogRead(VBAT);

    float voltage = (raw * VREF / MAX) * DIV;
    float percentage = constrain((voltage - MIN_VOLTAGE) / (MAX_VOLTAGE - MIN_VOLTAGE) * 100.0f, 0.0f, 100.0f);

    Serial.printf("[BAT] raw=%d, volt=%.3fV, pct=%.1f%%\n", raw, voltage, percentage);
    const uint16_t batteryMv = static_cast<uint16_t>(voltage * 1000.0f);
    loraManager.setBatteryMv(batteryMv); // Sent to the Main Unit with every poll
    return batteryMv;
}

// ─────────────────────────────────────────
//                 SETUP
// ─────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    Serial.println("Starting Setup of Remote (Fast LoRa Poll-Response v3)...");

    pinMode(VEXT, OUTPUT);
    digitalWrite(VEXT, LOW);
    analogReadResolution(12);
    pinMode(ADC_CTRL, OUTPUT);
    digitalWrite(ADC_CTRL, LOW);
    analogSetPinAttenuation(VBAT, ADC_11db);

    upButton.begin();
    downButton.begin();

    loadRemoteSettings();

    displayManager.begin();
    drawForState();

    // Both buttons held while switching on: pair with another Main Unit
    if (!loraManager.begin(upButton.isPressed() && downButton.isPressed())) {
        Serial.println("LoRa Manager init failed!");
    }
    loraManager.onStatusReceived(onMainStatusReceived);

    upButton.onPress(handleUpButtonPress);
    upButton.onHold(incPctSingle, 75);

    downButton.onPress(handleDownButtonPress);
    downButton.onHold(decPctSingle, 75);

    setupWatchdog();
    Serial.println("Setup complete.");
}

// ─────────────────────────────────────────
//                 MAIN LOOP
// ─────────────────────────────────────────
void loop() {
    esp_task_wdt_reset();

    upButton.update();
    downButton.update();

    const bool anyButtonPressed = upButton.isPressed() || downButton.isPressed();

    if (loraManager.isPairing()) {
        waitForRelease = true;
    } else if (!anyButtonPressed) {
        waitForRelease = false;
    }

    if (!waitForRelease) switch (stateManager.getState()) {
        case StateManager_remote::State::IDLE: {
            switch (dualState) {
                case DualPressState::IDLE_WAIT:
                    if (anyButtonPressed) {
                        dualState = DualPressState::FIRST_DOWN;
                        firstButtonTime = millis();
                    }
                    break;

                case DualPressState::FIRST_DOWN:
                    if (upButton.isPressed() && downButton.isPressed()) {
                        dualState = DualPressState::BOTH_DOWN;
                        bothButtonsTime = millis();
                        dualActionProcessed = false;
                    } else if (millis() - firstButtonTime > Config::DUAL_PRESS_WINDOW_MS) {
                        dualState = DualPressState::IDLE_WAIT;
                        loraManager.cancelStopBurst();
                        waitingForStartAcceptance = false;
                        stateManager.switchToArming();
                        armingStartTime = millis();
                        Serial.println("IDLE → ARMING (single button confirmed)");
                    } else if (!anyButtonPressed) {
                        dualState = DualPressState::IDLE_WAIT;
                    }
                    break;

                case DualPressState::BOTH_DOWN:
                    if (!(upButton.isPressed() && downButton.isPressed())) {
                        dualState = DualPressState::IDLE_WAIT;
                    } else if (!dualActionProcessed && millis() - bothButtonsTime >= Config::DELAY_HOLD_MS) {
                        stopDelayActive = !stopDelayActive;
                        delayOffNotice = false;
                        dualActionProcessed = true;
                        Serial.println(stopDelayActive ? "[Remote] Delay activated for next ride"
                                                       : "[Remote] Delay deactivated");
                    }
                    break;
            }
            break;
        }

        case StateManager_remote::State::ARMING: {
            if (!anyButtonPressed) {
                if (waitingForStartAcceptance) {
                    sendStop();
                }
                waitingForStartAcceptance = false;
                stateManager.switchToIdle();
                Serial.println("ARMING → IDLE (released)");
                break;
            }

            // Second button pressed late, but before a start was requested: delay gesture, not a start
            if (!waitingForStartAcceptance && upButton.isPressed() && downButton.isPressed()) {
                dualState = DualPressState::BOTH_DOWN;
                bothButtonsTime = millis();
                dualActionProcessed = false;
                stateManager.switchToIdle();
                Serial.println("ARMING → IDLE (both buttons: delay gesture)");
                break;
            }

            if (millis() - armingStartTime >= Config::ARMING_DURATION_MS) {
                if (!waitingForStartAcceptance) {
                    nextRideId();
                    waitingForStartAcceptance = true;
                    startWaitBeginMs = millis();
                    loraManager.requestImmediatePoll();
                    Serial.printf("ARMING: requesting Start Acceptance for ride #%u\n", currentRideId);
                } else if (millis() - startWaitBeginMs >= TimingConfig::START_ACCEPT_TIMEOUT_MS) {
                    Serial.printf("ARMING → IDLE (ride #%u timed out without Main acceptance)\n", currentRideId);
                    waitingForStartAcceptance = false;
                    sendStop();
                    stateManager.switchToIdle();
                }
            }
            break;
        }

        case StateManager_remote::State::CRUISING: {
            if (!loraManager.isLinkAlive(TimingConfig::RIDE_LINK_TIMEOUT_MS)) {
                Serial.println("CRUISING → IDLE (lost Main link)");
                handleAbortedRide();
                stateManager.switchToIdle();
                break;
            }

            if (anyButtonPressed) {
                noButtonPressStartTime = 0;
            } else {
                if (stopDelayActive) {
                    if (noButtonPressStartTime == 0) {
                        noButtonPressStartTime = millis();
                        Serial.println("CRUISING: Remote Stop Delay timer started");
                    } else if (millis() - noButtonPressStartTime >= remoteStopDelayMs) {
                        Serial.println("CRUISING → IDLE (Remote Stop Delay elapsed)");
                        stopDelayActive = false;
                        sendStop();
                        stateManager.switchToIdle();
                    }
                } else {
                    Serial.println("CRUISING → IDLE (buttons released)");
                    sendStop();
                    stateManager.switchToIdle();
                }
            }
            break;
        }

        case StateManager_remote::State::MENU: {
            if (anyButtonPressed) {
                stateManager.resetMenuActivityTimer();
            }

            // Send every change at once, but leave the radio time for the replies.
            // Each poll repeats the speed until the Main Unit has confirmed it.
            const int targetPct = stateManager.getTargetPercentage();
            if (targetPct != menuSentPct && millis() - menuSentMs >= Config::MENU_SEND_INTERVAL_MS) {
                loraManager.queueSpeedChange(static_cast<uint8_t>(targetPct));
                menuSentPct = targetPct;
                menuSentMs = millis();
            } else if (targetPct == menuSentPct && stateManager.isMenuTimedOut(Config::MENU_TIMEOUT_MS)) {
                Serial.printf("[Remote] Menu closed, speed %d%%\n", targetPct);
                stateManager.switchToIdle();
            }
            break;
        }
    }

    // Single-threaded Poll-Response tick:
    // desiredRun is level-triggered true while waiting for start acceptance or cruising
    const auto st = stateManager.getState();
    const bool desiredRun = (st == StateManager_remote::State::CRUISING) ||
                            (st == StateManager_remote::State::ARMING && waitingForStartAcceptance);
    const bool rideActive = (st == StateManager_remote::State::CRUISING) ||
                            (st == StateManager_remote::State::ARMING);

    // Poll slowly only when nothing has happened for a while, to save radio airtime
    static unsigned long lastActivityMs = 0;
    if (rideActive || anyButtonPressed) {
        lastActivityMs = millis();
    }
    pollIntervalMs = TimingConfig::IDLE_POLL_INTERVAL_MS;
    if (rideActive) {
        pollIntervalMs = TimingConfig::ACTIVE_POLL_INTERVAL_MS;
    } else if (millis() - lastActivityMs < TimingConfig::IDLE_DELAY_MS) {
        pollIntervalMs = TimingConfig::RECENT_POLL_INTERVAL_MS;
    }

    loraManager.update(desiredRun, currentRideId, stopDelayActive, pollIntervalMs);

    // Periodic low-battery serial watchdog
    static unsigned long lastBatWatchdog = 0;
    unsigned long currentMs = millis();
    if (currentMs - lastBatWatchdog >= Config::BAT_WATCHDOG_INTERVAL_MS) {
        uint16_t batMv = readBattery();
        if (batMv > 0 && batMv < Config::BATTERY_CRIT_MV) {
            Serial.printf("[Battery] CRITICAL: %.2fV — charge immediately!\n", batMv / 1000.0f);
        } else if (batMv > 0 && batMv < Config::BATTERY_WARN_MV) {
            Serial.printf("[Battery] WARNING: Low battery %.2fV\n", batMv / 1000.0f);
        }
        lastBatWatchdog = currentMs;
    }

    // Centralized display update, at once if the speed menu opens, changes or closes
    static bool menuDrawn = false;
    static int drawnPct = 0;
    const bool inMenu = stateManager.getState() == StateManager_remote::State::MENU;
    const bool menuChanged = inMenu != menuDrawn || (inMenu && stateManager.getTargetPercentage() != drawnPct);
    if (menuChanged || millis() - lastDisplayUpdate >= Config::START_UPDATE_MS) {
        menuDrawn = inMenu;
        drawnPct = stateManager.getTargetPercentage();
        drawForState();
        lastDisplayUpdate = millis();
    }

    delay(2);
}
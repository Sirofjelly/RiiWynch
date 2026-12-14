#include "HeartbeatManager.h"
#include "ProfileManager.h"
#include <Arduino.h>

// Static member definitions
HeartbeatManager* HeartbeatManager::instance = nullptr;

HeartbeatManager::HeartbeatManager(StateManager& stateMgr, DisplayManager& displayMgr)
    : state(stateMgr),
      display(displayMgr),
      profileManager(nullptr),
      lastHeartbeatTime(0),
      remoteConnected(false),
      consecutiveTimeouts(0),
      inEmergencyStop(false),
      emergencyStopStartTime(0),
      pendingEmergencyStop(false),
      pendingRecoveryExit(false),
      pendingDisconnectElapsedMs(0),
      taskHandle(NULL),
      heartbeatMutex(NULL) {
    instance = this;
}

HeartbeatManager::~HeartbeatManager() {
    if (taskHandle != NULL) {
        vTaskDelete(taskHandle);
        taskHandle = NULL;
    }
    if (heartbeatMutex != NULL) {
        vSemaphoreDelete(heartbeatMutex);
        heartbeatMutex = NULL;
    }
}

bool HeartbeatManager::begin() {
    lastHeartbeatTime = millis();

    // Create mutex for heartbeat monitoring
    if (heartbeatMutex == NULL) {
        heartbeatMutex = xSemaphoreCreateMutex();
        if (heartbeatMutex == NULL) {
            Serial.println("Failed to create heartbeat mutex!");
            return false;
        }
    }

    // Create heartbeat monitoring task on core 0 (core 1 is used by Arduino loop by default)
    xTaskCreatePinnedToCore(
        heartbeatTask,        // Task function
        "HeartbeatMonitor",   // Task name
        4096,                 // Stack size (bytes)
        NULL,                 // Task parameter
        2,                    // Priority (balanced priority for monitoring)
        &taskHandle,          // Task handle
        0                     // Core ID (0 or 1)
    );
    
    if (taskHandle == NULL) {
        Serial.println("Failed to create heartbeat monitor task!");
        return false;
    }
    
    Serial.println("Heartbeat monitor task created successfully on core 0");
    return true;
}

void HeartbeatManager::setProfileManager(ProfileManager* profMgr) {
    profileManager = profMgr;
}

void HeartbeatManager::update(bool localStopHeld) {
    // Execute deferred state transitions on Core 1 so StateManager and LoRaManager
    // are never mutated concurrently from Core 0 or while holding heartbeatMutex.
    bool doEmergencyStop = false;
    bool doRecoveryExit = false;
    unsigned long disconnectElapsed = 0;

    if (heartbeatMutex != NULL && xSemaphoreTake(heartbeatMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        if (pendingEmergencyStop) {
            doEmergencyStop = true;
            disconnectElapsed = pendingDisconnectElapsedMs;
            pendingEmergencyStop = false;
        }
        if (pendingRecoveryExit) {
            doRecoveryExit = true;
            pendingRecoveryExit = false;
        }
        xSemaphoreGive(heartbeatMutex);
    }

    if (doEmergencyStop) {
        Serial.printf("[HBT Monitor] DISCONNECT: last heartbeat %lu ms ago — triggering emergency stop\n",
                      disconnectElapsed);
        state.stopWithTimeout(RECOVERY_TIMEOUT);
        Serial.printf("[HBT Monitor] Emergency stop executed with %lu ms recovery timeout\n", RECOVERY_TIMEOUT);
    }

    if (doRecoveryExit && !localStopHeld) {
        Serial.println("[HBT Monitor] Recovery timeout reached, exiting emergency stop.");
        state.exitStop();
    }
}

void HeartbeatManager::onHeartbeatReceived() {
    if (heartbeatMutex == NULL) {
        return;
    }
    // Take mutex before accessing shared heartbeat variables
    if (xSemaphoreTake(heartbeatMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        lastHeartbeatTime = millis();
        consecutiveTimeouts = 0; // Reset timeout counter on valid heartbeat

        // Check if we're recovering from an emergency stop
        if (!remoteConnected && inEmergencyStop) {
            Serial.println("[HBT Monitor] Remote reconnected! Starting recovery sequence.");
            handleReconnection();
        }

        remoteConnected = true;
        xSemaphoreGive(heartbeatMutex);
    }
}

bool HeartbeatManager::isRemoteConnected() const {
    return remoteConnected;
}

void HeartbeatManager::heartbeatTask(void* parameter) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t checkPeriod = pdMS_TO_TICKS(100); // Check every 100ms for responsiveness
    
    for (;;) {
        // Wait for the next check time
        vTaskDelayUntil(&lastWakeTime, checkPeriod);
        
        if (instance) {
            instance->checkTimeout();
        }
    }
}

void HeartbeatManager::checkTimeout() {
    if (heartbeatMutex == NULL) {
        return;
    }
    // Take mutex before accessing shared heartbeat variables
    if (xSemaphoreTake(heartbeatMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        unsigned long currentTime = millis();
        // Rollover-safe elapsed time calculation (unsigned subtraction handles wrap correctly)
        unsigned long elapsed = currentTime - lastHeartbeatTime;

        // Check for heartbeat timeout with hysteresis (connection loss)
        // Use timeout + hysteresis and require consecutive confirmations to avoid oscillation
        if (remoteConnected && (elapsed > HEARTBEAT_TIMEOUT + HEARTBEAT_HYSTERESIS)) {
            consecutiveTimeouts++;
            if (consecutiveTimeouts >= TIMEOUT_CONFIRM_COUNT) {
                Serial.printf("[HBT Monitor] Remote connection lost! (%lu ms since last heartbeat, %d confirms)\n",
                             elapsed, consecutiveTimeouts);
                executeEmergencyStop();
                consecutiveTimeouts = 0; // Reset after triggering
            } else {
                Serial.printf("[HBT Monitor] Timeout detected (%lu ms), awaiting confirmation (%d/%d)\n",
                             elapsed, consecutiveTimeouts, TIMEOUT_CONFIRM_COUNT);
            }
        } else if (remoteConnected && elapsed <= HEARTBEAT_TIMEOUT) {
            // Connection is healthy, reset counter
            consecutiveTimeouts = 0;
        }

        // Check for recovery timeout (auto-exit after reconnection)
        // Rollover-safe calculation
        unsigned long recoveryElapsed = currentTime - emergencyStopStartTime;
        if (inEmergencyStop && remoteConnected && (recoveryElapsed >= RECOVERY_TIMEOUT)) {
            pendingRecoveryExit = true;
            inEmergencyStop = false;
        }

        // Release mutex
        xSemaphoreGive(heartbeatMutex);
    }
}

void HeartbeatManager::executeEmergencyStop() {
    // Runs while holding heartbeatMutex on Core 0: defer StateManager/LoRa actions to Core 1 update().
    pendingDisconnectElapsedMs = millis() - lastHeartbeatTime;
    pendingEmergencyStop = true;
    pendingRecoveryExit = false;

    // Update connection status and emergency stop tracking
    remoteConnected = false;
    inEmergencyStop = true;
    emergencyStopStartTime = millis();
}

void HeartbeatManager::handleReconnection() {
    // When remote reconnects, start the recovery timer.
    // The system will automatically exit STOPPED state after RECOVERY_TIMEOUT if not locally stopped.
    emergencyStopStartTime = millis();
    Serial.printf("[HBT Monitor] Recovery timer started, will auto-exit stop in %lu ms\n", RECOVERY_TIMEOUT);
} 
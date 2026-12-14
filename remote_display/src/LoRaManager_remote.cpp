#include "LoRaManager_remote.h"
#include "Settings_remote.h"
#include <Arduino.h>

LoRaManager_remote::LoRaManager_remote() {}

bool LoRaManager_remote::begin() {
    // Use global LoRa settings from Settings_remote.h
    Serial.printf("[LoRa Remote] Initializing with freq=%.1f MHz, power=%d dBm, SF=%d, CR=%d, BW=%.1f kHz\n", 
                  loraFrequency, loraPower, loraSpreadingFactor, loraCodingRate, loraBandwidth);
    bool ok = transceiver.begin(loraFrequency, loraPower, loraSpreadingFactor, loraCodingRate, loraBandwidth);
    if (!ok) {
        Serial.println("[LoRa Remote] Init failed — check hardware connections and LoRa config values");
    }
    return ok;
}

bool LoRaManager_remote::restart() {
    Serial.println("[LoRa Remote] Restarting with new settings...");
    // Use updated global LoRa settings
    Serial.printf("[LoRa Remote] New settings: freq=%.1f MHz, power=%d dBm, SF=%d, CR=%d, BW=%.1f kHz\n", 
                  loraFrequency, loraPower, loraSpreadingFactor, loraCodingRate, loraBandwidth);
    bool ok = transceiver.begin(loraFrequency, loraPower, loraSpreadingFactor, loraCodingRate, loraBandwidth);
    if (!ok) {
        Serial.println("[LoRa Remote] Restart failed — LoRa hardware may be unresponsive or settings are invalid");
    }
    return ok;
}

void LoRaManager_remote::onDisplayUpdate(void (*callback)(int percentage, float rssi)) {
    _displayUpdateCallback = callback;
}

void LoRaManager_remote::onAckForValue(void (*callback)(int percentage)) {
    _ackForValueCallback = callback;
}

void LoRaManager_remote::onLoRaSettingsReceived(void (*callback)()) {
    _loraSettingsReceivedCallback = callback;
}

void LoRaManager_remote::onRemoteSettingsReceived(void (*callback)()) {
    _remoteSettingsReceivedCallback = callback;
}

void LoRaManager_remote::onStopMotor(void (*callback)()) {
    _stopMotorCallback = callback;
}

void LoRaManager_remote::onStartAccepted(void (*callback)()) {
    _startAcceptedCallback = callback;
}

void LoRaManager_remote::onModeUpdate(void (*callback)(uint8_t modeIdx)) {
    _modeUpdateCallback = callback;
}

void LoRaManager_remote::update() {
    RiiWynch::Protocol::Message msg;
    if (transceiver.receive(msg)) {
        handleMessage(msg);
    }

    // Handle resend logic for value set
    if (waitingForValAck && (millis() - lastValSendTime > VAL_RESEND_INTERVAL)) {
        Serial.printf("[LORA] Resending VAL: %d%%\n", lastSentValPct);
        sendValue(lastSentValPct);
    }
}

void LoRaManager_remote::handleMessage(const RiiWynch::Protocol::Message& msg) {
    if (msg.source != RiiWynch::Protocol::DeviceID::MAIN_DISPLAY) {
        return;
    }
    
    switch (msg.type) {
        case RiiWynch::Protocol::MessageType::DISPLAY_UPDATE: {
            uint8_t clampedPct = static_cast<uint8_t>(constrain(static_cast<int>(msg.payload.percentage), 0, 100));
            Serial.printf("[LORA RX] DSP: %u%% (raw %u%%)\n", clampedPct, msg.payload.percentage);
            sendAck(RiiWynch::Protocol::MessageType::ACK_DSP, clampedPct);
            if (_displayUpdateCallback) {
                _displayUpdateCallback(clampedPct, transceiver.getCurrentRSSI());
            }
            break;
        }

        case RiiWynch::Protocol::MessageType::ACK_VAL:
            if (waitingForValAck && msg.payload.percentage == lastSentValPct) {
                Serial.printf("[LORA RX] ACK for VAL %d%% received.\n", msg.payload.percentage);
                waitingForValAck = false;
                if (_ackForValueCallback) {
                    _ackForValueCallback(msg.payload.percentage);
                }
            }
            break;

        case RiiWynch::Protocol::MessageType::LORA_SETTINGS: {
            Serial.println("[LORA RX] LoRa settings received from main");
            float prevFreq = loraFrequency;
            int prevPower = loraPower;
            int prevSF = loraSpreadingFactor;
            int prevCR = loraCodingRate;
            float prevBW = loraBandwidth;

            if (!applyReceivedLoRaSettings(
                    msg.payload.loraSettings.frequency,
                    static_cast<int>(msg.payload.loraSettings.power),
                    static_cast<int>(msg.payload.loraSettings.spreadingFactor),
                    static_cast<int>(msg.payload.loraSettings.codingRate),
                    msg.payload.loraSettings.bandwidth)) {
                break;
            }

            if (restart()) {
                saveGlobalLoRaSettings();
                if (_loraSettingsReceivedCallback) {
                    _loraSettingsReceivedCallback();
                }
            } else {
                Serial.println("⚠️ [LORA RX] Restart failed with received settings — rolling back");
                loraFrequency = prevFreq;
                loraPower = prevPower;
                loraSpreadingFactor = prevSF;
                loraCodingRate = prevCR;
                loraBandwidth = prevBW;
                restart();
            }
            break;
        }

        case RiiWynch::Protocol::MessageType::REMOTE_SETTINGS:
            Serial.println("[LORA RX] Remote settings received from main");
            applyReceivedRemoteSettings(msg.payload.remoteSettings.stopDelayMs);
            sendRemoteSettingsAck(remoteStopDelayMs);
            if (_remoteSettingsReceivedCallback) {
                _remoteSettingsReceivedCallback();
            }
            break;

        case RiiWynch::Protocol::MessageType::ACK_START_MOTOR:
            Serial.println("[LORA RX] START accepted by main");
            if (_startAcceptedCallback) {
                _startAcceptedCallback();
            }
            break;

        case RiiWynch::Protocol::MessageType::MODE_UPDATE:
            Serial.printf("[LORA RX] MODE_UPDATE received: %d\n", msg.payload.modeIndex);
            if (_modeUpdateCallback) {
                Serial.println("[LORA RX] Calling mode update callback");
                _modeUpdateCallback(msg.payload.modeIndex);
            } else {
                Serial.println("[LORA RX] No mode update callback registered!");
            }
            break;

        case RiiWynch::Protocol::MessageType::STOP_MOTOR:
            Serial.println("[LORA RX] STOP_MOTOR from main");
            if (_stopMotorCallback) {
                _stopMotorCallback();
            }
            break;

        default:
            Serial.printf("[LORA RX] Unknown message type: %d\n", static_cast<uint8_t>(msg.type));
            break;
    }
}

void LoRaManager_remote::sendValue(uint8_t percentage) {
    uint8_t clampedPct = static_cast<uint8_t>(constrain(static_cast<int>(percentage), 0, 100));
    RiiWynch::Protocol::Message msg{};
    msg.type = RiiWynch::Protocol::MessageType::VALUE_SET;
    msg.source = RiiWynch::Protocol::DeviceID::REMOTE;
    msg.packetCounter = packetCounter++;
    msg.payload.percentage = clampedPct;

    if (transceiver.transmit(msg)) {
        Serial.printf("[LORA TX] VAL: %u%%\n", clampedPct);
        lastSentValPct = clampedPct;
        lastValSendTime = millis();
        waitingForValAck = true;
    } else {
        Serial.printf("[LORA TX] Failed to send VAL: %u%%\n", clampedPct);
    }
}

void LoRaManager_remote::sendButtonPress(bool isPressed) {
    RiiWynch::Protocol::Message msg{};
    msg.type = RiiWynch::Protocol::MessageType::BUTTON_PRESS;
    msg.source = RiiWynch::Protocol::DeviceID::REMOTE;
    msg.packetCounter = packetCounter++;
    msg.payload.isPressed = isPressed;
    transceiver.transmit(msg);
}

void LoRaManager_remote::sendHeartbeat() {
    RiiWynch::Protocol::Message msg{};
    msg.type = RiiWynch::Protocol::MessageType::HEARTBEAT;
    msg.source = RiiWynch::Protocol::DeviceID::REMOTE;
    msg.packetCounter = packetCounter++;
    transceiver.transmit(msg);
}

bool LoRaManager_remote::sendStartMotor() {
    RiiWynch::Protocol::Message msg{};
    msg.type = RiiWynch::Protocol::MessageType::START_MOTOR;
    msg.source = RiiWynch::Protocol::DeviceID::REMOTE;
    msg.packetCounter = packetCounter++;
    if (!transceiver.transmitWithPriority(msg, MessagePriority::CRITICAL_PRIORITY)) {
        Serial.println("[LORA TX] Failed to send START_MOTOR");
        return false;
    }
    return true;
}

bool LoRaManager_remote::sendStopMotor() {
    RiiWynch::Protocol::Message msg{};
    msg.type = RiiWynch::Protocol::MessageType::STOP_MOTOR;
    msg.source = RiiWynch::Protocol::DeviceID::REMOTE;
    msg.packetCounter = packetCounter++;
    if (!transceiver.transmitWithPriority(msg, MessagePriority::CRITICAL_PRIORITY)) {
        Serial.println("[LORA TX] Failed to send STOP_MOTOR");
        return false;
    }
    return true;
}

void LoRaManager_remote::sendKeepalive() {
    RiiWynch::Protocol::Message msg{};
    msg.type = RiiWynch::Protocol::MessageType::KEEPALIVE;
    msg.source = RiiWynch::Protocol::DeviceID::REMOTE;
    msg.packetCounter = packetCounter++;
    if (!transceiver.transmit(msg)) {
        Serial.println("[LORA TX] Failed to send KEEPALIVE");
    }
}

void LoRaManager_remote::sendAck(RiiWynch::Protocol::MessageType type, uint8_t percentage) {
    RiiWynch::Protocol::Message msg{};
    msg.type = type;
    msg.source = RiiWynch::Protocol::DeviceID::REMOTE;
    msg.packetCounter = packetCounter++;
    msg.payload.percentage = percentage;
    transceiver.transmit(msg);
}

void LoRaManager_remote::sendRemoteSettingsAck(unsigned long stopDelayMs) {
    RiiWynch::Protocol::Message msg{};
    msg.type = RiiWynch::Protocol::MessageType::ACK_REMOTE_SETTINGS;
    msg.source = RiiWynch::Protocol::DeviceID::REMOTE;
    msg.packetCounter = packetCounter++;
    msg.payload.remoteSettings.stopDelayMs = stopDelayMs;

    if (transceiver.transmit(msg)) {
        Serial.printf("[LORA TX] ACK_REMOTE_SETTINGS: %lu ms\n", stopDelayMs);
    } else {
        Serial.println("[LORA TX] Failed to send ACK_REMOTE_SETTINGS");
    }
}

float LoRaManager_remote::getCurrentRSSI() {
    return transceiver.getCurrentRSSI();
}

void LoRaManager_remote::updateRealTimeRSSI() {
    transceiver.updateRealTimeRSSI();
} 
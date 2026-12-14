#pragma once

#include <atomic>
#include "LoRaTransceiver.h"
#include "Protocol.h"

class LoRaManager_remote {
public:
    LoRaManager_remote();
    
    bool begin();
    bool restart(); // Restart LoRa with new settings
    void update();
    
    void sendValue(uint8_t percentage);
    void sendButtonPress(bool isPressed);
    void sendHeartbeat();
    bool sendStartMotor();
    bool sendStopMotor();
    void sendKeepalive();
    
    float getCurrentRSSI(); // RSSI from last valid Main Unit packet
    void updateRealTimeRSSI(); // Marks RSSI stale when no packet arrived recently
    
    // Callback functions to link with main application logic
    void onDisplayUpdate(void (*callback)(int percentage, float rssi));
    void onAckForValue(void (*callback)(int percentage));
    void onLoRaSettingsReceived(void (*callback)()); // Callback when LoRa settings are received and applied
    void onRemoteSettingsReceived(void (*callback)()); // Callback when remote settings are received and applied
    void onStopMotor(void (*callback)());
    void onStartAccepted(void (*callback)());
    void onModeUpdate(void (*callback)(uint8_t modeIdx)); // 🔄 New: mode update callback

private:
    void handleMessage(const RiiWynch::Protocol::Message& msg);
    void sendAck(RiiWynch::Protocol::MessageType type, uint8_t percentage);
    void sendRemoteSettingsAck(unsigned long stopDelayMs);

    LoRaTransceiver transceiver;
    std::atomic<uint16_t> packetCounter{0};

    // Callbacks
    void (*_displayUpdateCallback)(int percentage, float rssi) = nullptr;
    void (*_ackForValueCallback)(int percentage) = nullptr;
    void (*_loraSettingsReceivedCallback)() = nullptr;
    void (*_remoteSettingsReceivedCallback)() = nullptr;
    void (*_stopMotorCallback)() = nullptr;
    void (*_startAcceptedCallback)() = nullptr;
    void (*_modeUpdateCallback)(uint8_t) = nullptr; // 🔄
    
    // State for resending VAL messages
    bool waitingForValAck = false;
    uint8_t lastSentValPct = 0;
    unsigned long lastValSendTime = 0;
    static const unsigned long VAL_RESEND_INTERVAL = 2000; // ms
}; 
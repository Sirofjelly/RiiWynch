#pragma once

#include "LoRaTransceiver.h"
#include "Protocol.h"

class LoRaManager_remote {
public:
    using StatusCallback = void (*)(const RiiWynch::Protocol::MainStatusPacket& status, float rssi);

    LoRaManager_remote();

    bool begin();

    // Single-threaded Poll-Response tick:
    // - Receives any MainStatusPacket reply
    // - Transmits RemotePollPacket on the appropriate cadence (idle / active / stop burst)
    void update(bool desiredRun, uint16_t rideId, bool stopDelayActive, bool fastPollMode);

    void queueSpeedChange(uint8_t percentage);
    void requestImmediatePoll();
    void triggerStopBurst();
    void cancelStopBurst();

    void onStatusReceived(StatusCallback callback) { _statusCallback = callback; }

    bool isLinkAlive() const;
    bool isSpeedUpdatePending() const { return _speedUpdatePending; }
    float getCurrentRSSI() const { return _transceiver.getCurrentRSSI(); }
    uint16_t getSessionId() const { return _sessionId; }

private:
    void sendPoll(bool desiredRun, uint16_t rideId, bool stopDelayActive);

    LoRaTransceiver _transceiver;
    StatusCallback _statusCallback = nullptr;

    uint16_t _sessionId = 1;
    uint16_t _seq = 0;

    uint8_t _reqSpeedPct = 0;
    uint8_t _reqSpeedSeq = 0;
    bool _speedUpdatePending = false;

    bool _sendImmediately = false;
    uint8_t _stopBurstRemaining = 0;
    unsigned long _lastStopBurstMs = 0;

    unsigned long _lastPollSentMs = 0;
    bool _hasReceivedStatus = false;
    unsigned long _lastStatusRxMs = 0;
};
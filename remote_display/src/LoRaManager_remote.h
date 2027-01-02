#pragma once

#include "LoRaTransceiver.h"
#include "Protocol.h"

class LoRaManager_remote {
public:
    using StatusCallback = void (*)(const RiiWynch::Protocol::MainStatusPacket& status, float rssi);

    LoRaManager_remote();

    // Pairs if this Remote was never paired, or if the rider asks for a new pairing
    bool begin(bool pairingRequested);
    bool isPairing() const { return _pairing; }

    // Single-threaded Poll-Response tick:
    // - Receives any MainStatusPacket reply
    // - Transmits RemotePollPacket on the appropriate cadence (pollIntervalMs / stop burst)
    void update(bool desiredRun, uint16_t rideId, bool stopDelayActive, unsigned long pollIntervalMs);

    void setBatteryMv(uint16_t batteryMv) { _batteryMv = batteryMv; }
    void queueSpeedChange(uint8_t percentage);
    void requestImmediatePoll();
    void triggerStopBurst();
    void cancelStopBurst();

    void onStatusReceived(StatusCallback callback) { _statusCallback = callback; }

    bool isLinkAlive(unsigned long timeoutMs = RiiWynch::Protocol::TimingConfig::LINK_TIMEOUT_MS) const;
    bool isSpeedUpdatePending() const { return _speedUpdatePending; }
    float getCurrentRSSI() const { return _transceiver.getCurrentRSSI(); }
    uint16_t getSessionId() const { return _sessionId; }

private:
    void updatePairing();
    void sendPoll(bool desiredRun, uint16_t rideId, bool stopDelayActive);

    LoRaTransceiver _transceiver;
    StatusCallback _statusCallback = nullptr;

    uint16_t _sessionId = 1;
    uint16_t _seq = 0;

    uint16_t _pairId = RiiWynch::Protocol::NO_PAIR_ID;
    bool _pairing = false;
    unsigned long _pairingStartMs = 0;
    unsigned long _lastPairRequestMs = 0;

    uint16_t _batteryMv = 0;
    uint8_t _reqSpeedPct = 0;
    uint8_t _reqSpeedSeq = 0;
    bool _speedUpdatePending = false;
    unsigned long _speedQueuedMs = 0;
    bool _replyReceived = true; // To the last poll

    bool _sendImmediately = false;
    uint8_t _stopBurstRemaining = 0;
    unsigned long _lastStopBurstMs = 0;

    unsigned long _lastPollSentMs = 0;
    bool _hasReceivedStatus = false;
    unsigned long _lastStatusRxMs = 0;
};
#include "LoRaManager_remote.h"
#include <Arduino.h>
#include <esp_system.h>

using namespace RiiWynch::Protocol;

LoRaManager_remote::LoRaManager_remote() {}

bool LoRaManager_remote::begin() {
    // Generate a random non-zero session ID per boot so Main cleanly detects Remote restarts
    uint16_t sid = static_cast<uint16_t>(esp_random() & 0xFFFF);
    if (sid == 0) {
        sid = 1;
    }
    _sessionId = sid;

    bool ok = _transceiver.begin(
        RadioConfig::FREQUENCY_MHZ,
        RadioConfig::TX_POWER_DBM,
        RadioConfig::SPREADING_FACTOR,
        RadioConfig::CODING_RATE,
        RadioConfig::BANDWIDTH_KHZ
    );
    if (!ok) {
        Serial.println("[Remote LoRa] Init failed — check SX1262 hardware connections");
    } else {
        Serial.printf("[Remote LoRa] Session 0x%04X initialized\n", _sessionId);
    }
    return ok;
}

bool LoRaManager_remote::isLinkAlive() const {
    if (!_hasReceivedStatus) {
        return false;
    }
    return (millis() - _lastStatusRxMs) <= TimingConfig::LINK_TIMEOUT_MS;
}

void LoRaManager_remote::queueSpeedChange(uint8_t percentage) {
    _reqSpeedPct = static_cast<uint8_t>(constrain(static_cast<int>(percentage), 0, 100));
    _reqSpeedSeq++;
    _speedUpdatePending = true;
    _sendImmediately = true;
    Serial.printf("[Remote LoRa] Queued speed change: %u%% (seq %u)\n", _reqSpeedPct, _reqSpeedSeq);
}

void LoRaManager_remote::requestImmediatePoll() {
    _sendImmediately = true;
}

void LoRaManager_remote::triggerStopBurst() {
    _stopBurstRemaining = TimingConfig::STOP_BURST_COUNT;
    _lastStopBurstMs = 0; // Send first stop poll immediately
}

void LoRaManager_remote::cancelStopBurst() {
    _stopBurstRemaining = 0;
}

void LoRaManager_remote::update(bool desiredRun, uint16_t rideId, bool stopDelayActive, bool fastPollMode) {
    // 1. Check for MainStatusPacket reply
    MainStatusPacket status{};
    if (_transceiver.receiveStatus(status)) {
        _hasReceivedStatus = true;
        _lastStatusRxMs = millis();

        if (_speedUpdatePending && status.ackSpeedSeq == _reqSpeedSeq) {
            Serial.printf("[Remote LoRa] Speed change seq %u acknowledged by Main (%u%%)\n",
                          _reqSpeedSeq, status.speedPct);
            _speedUpdatePending = false;
        }

        if (_statusCallback) {
            _statusCallback(status, _transceiver.getCurrentRSSI());
        }
    }

    // 2. Transmit next RemotePollPacket on schedule (Remote is sole RF initiator)
    unsigned long now = millis();

    if (_stopBurstRemaining > 0 && !desiredRun) {
        if (_lastStopBurstMs == 0 || (now - _lastStopBurstMs >= TimingConfig::STOP_BURST_INTERVAL_MS)) {
            sendPoll(false, 0, false);
            _stopBurstRemaining--;
            _lastStopBurstMs = now;
            _lastPollSentMs = now;
            _sendImmediately = false;
        }
        return;
    }

    const unsigned long pollInterval = fastPollMode
        ? TimingConfig::ACTIVE_POLL_INTERVAL_MS
        : TimingConfig::IDLE_POLL_INTERVAL_MS;

    if (_sendImmediately || (now - _lastPollSentMs >= pollInterval)) {
        _sendImmediately = false;
        sendPoll(desiredRun, rideId, stopDelayActive);
        _lastPollSentMs = now;
    }
}

void LoRaManager_remote::sendPoll(bool desiredRun, uint16_t rideId, bool stopDelayActive) {
    RemotePollPacket poll{};
    poll.seq = ++_seq;
    poll.sessionId = _sessionId;
    poll.rideId = desiredRun ? rideId : 0;
    poll.reqSpeedPct = _reqSpeedPct;
    poll.reqSpeedSeq = _reqSpeedSeq;

    uint8_t flags = 0;
    if (desiredRun)      flags |= RemoteFlags::DESIRED_RUN;
    if (stopDelayActive) flags |= RemoteFlags::STOP_DELAY_ACTIVE;
    poll.flags = flags;

    if (!_transceiver.sendPoll(poll)) {
        Serial.printf("[Remote LoRa] Poll #%u TX failed\n", poll.seq);
    }
}
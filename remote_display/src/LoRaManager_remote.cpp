#include "LoRaManager_remote.h"
#include "MessageParser.h"
#include "Settings_remote.h"
#include <Arduino.h>
#include <esp_system.h>

using namespace RiiWynch::Protocol;

LoRaManager_remote::LoRaManager_remote() {}

bool LoRaManager_remote::begin(bool pairingRequested) {
    // Generate a random non-zero session ID per boot so Main cleanly detects Remote restarts
    uint16_t sid = static_cast<uint16_t>(esp_random() & 0xFFFF);
    if (sid == 0) {
        sid = 1;
    }
    _sessionId = sid;

    _pairId = loadPairId();
    _pairing = pairingRequested || _pairId == NO_PAIR_ID;
    _pairingStartMs = millis();
    if (_pairing) {
        Serial.println("[Remote LoRa] Pairing: looking for a Main Unit");
    } else {
        Serial.printf("[Remote LoRa] Paired, ID 0x%04X\n", _pairId);
    }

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

bool LoRaManager_remote::isLinkAlive(unsigned long timeoutMs) const {
    if (!_hasReceivedStatus) {
        return false;
    }
    return (millis() - _lastStatusRxMs) <= timeoutMs;
}

void LoRaManager_remote::queueSpeedChange(uint8_t percentage) {
    _reqSpeedPct = static_cast<uint8_t>(constrain(static_cast<int>(percentage), 0, 100));
    _reqSpeedSeq++;
    _speedUpdatePending = true;
    _speedQueuedMs = millis();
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

void LoRaManager_remote::updatePairing() {
    uint8_t buffer[sizeof(MainStatusPacket)];
    const size_t len = _transceiver.receive(buffer, sizeof(buffer));
    PairPacket reply{};
    if (len > 0 && MessageParser::deserializePair(buffer, len, PacketKind::PAIR_REPLY, reply) &&
        reply.token == _sessionId && reply.pairId != NO_PAIR_ID) {
        _pairId = reply.pairId;
        _pairing = false;
        _sendImmediately = true; // The first poll with the new ID confirms it to the Main Unit
        Serial.printf("[Remote LoRa] Paired, ID 0x%04X%s\n", _pairId,
                      savePairId(_pairId) ? "" : " (could not be saved)");
        return;
    }

    const unsigned long now = millis();
    if (_pairId != NO_PAIR_ID && now - _pairingStartMs >= TimingConfig::PAIR_WINDOW_MS) {
        _pairing = false;
        Serial.println("[Remote LoRa] No Main Unit found, existing pairing kept");
        return;
    }
    if (now - _lastPairRequestMs >= TimingConfig::PAIR_REQUEST_INTERVAL_MS) {
        _lastPairRequestMs = now;
        PairPacket request{};
        request.token = _sessionId;
        request.pairId = NO_PAIR_ID;
        _transceiver.sendPair(request, PacketKind::PAIR_REQUEST);
    }
}

void LoRaManager_remote::update(bool desiredRun, uint16_t rideId, bool stopDelayActive, unsigned long pollIntervalMs) {
    if (_pairing) {
        updatePairing();
        return;
    }

    // 1. Check for MainStatusPacket reply
    MainStatusPacket status{};
    uint8_t buffer[sizeof(MainStatusPacket)];
    const size_t len = _transceiver.receive(buffer, sizeof(buffer));
    if (len > 0 && !MessageParser::deserializeStatus(buffer, len, _pairId, status)) {
        _transceiver.markInvalidRx(); // Damaged, or from another pair
    } else if (len > 0) {
        _transceiver.markValidRx();
        _hasReceivedStatus = true;
        _replyReceived = true;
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

    // A poll during the Main Unit's reply would be lost, so a new speed waits for the reply.
    // Starts and stops never wait.
    const bool speedDue = _speedUpdatePending && now - _speedQueuedMs < TimingConfig::SPEED_RETRY_MS &&
                          (_replyReceived || now - _lastPollSentMs >= TimingConfig::REPLY_WAIT_MS);

    if (_sendImmediately || speedDue || (now - _lastPollSentMs >= pollIntervalMs)) {
        _sendImmediately = false;
        sendPoll(desiredRun, rideId, stopDelayActive);
        _lastPollSentMs = now;
    }
}

void LoRaManager_remote::sendPoll(bool desiredRun, uint16_t rideId, bool stopDelayActive) {
    _replyReceived = false;
    RemotePollPacket poll{};
    poll.seq = ++_seq;
    poll.sessionId = _sessionId;
    poll.rideId = desiredRun ? rideId : 0;
    poll.reqSpeedPct = _reqSpeedPct;
    poll.reqSpeedSeq = _reqSpeedSeq;
    poll.battery = static_cast<uint8_t>(min((_batteryMv + 10) / 20, 255));

    uint8_t flags = 0;
    if (desiredRun)      flags |= RemoteFlags::DESIRED_RUN;
    if (stopDelayActive) flags |= RemoteFlags::STOP_DELAY_ACTIVE;
    poll.flags = flags;

    if (!_transceiver.sendPoll(poll, _pairId)) {
        Serial.printf("[Remote LoRa] Poll #%u TX failed\n", poll.seq);
    }
}
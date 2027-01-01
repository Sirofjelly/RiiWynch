#include "LoRaManager.h"
#include "Settings.h"
#include "MessageParser.h"
#include "RideLog.h"
#include <Arduino.h>

using namespace RiiWynch::Protocol;

LoRaManager::LoRaManager(StateManager& stateMgr, ProfileManager& profileMgr)
    : _state(stateMgr), _profile(profileMgr) {}

bool LoRaManager::begin() {
    _pairId = loadPairId();
    if (isPaired()) {
        Serial.printf("[Main LoRa] Paired, ID 0x%04X\n", _pairId);
    } else {
        startPairing(); // Stays open until the first Remote is paired
    }

    bool ok = _transceiver.begin(
        RadioConfig::FREQUENCY_MHZ,
        RadioConfig::TX_POWER_DBM,
        RadioConfig::SPREADING_FACTOR,
        RadioConfig::CODING_RATE,
        RadioConfig::BANDWIDTH_KHZ
    );
    if (!ok) {
        Serial.println("[Main LoRa] Init failed — check SX1262 hardware connections");
    }
    return ok;
}

void LoRaManager::startPairing() {
    _pendingPairId = NO_PAIR_ID;
    _pendingToken = 0;
    _pairingOpen = true;
    _pairingEndsMs = millis() + TimingConfig::PAIR_WINDOW_MS;
    Serial.println("[Main LoRa] Pairing open");
}

void LoRaManager::handlePairRequest(const PairPacket& request) {
    if (!_pairingOpen || _state.getState() != StateManager::State::IDLE) {
        return;
    }
    // Repeated requests from one Remote get the same ID, another Remote gets a new one
    if (_pendingPairId == NO_PAIR_ID || request.token != _pendingToken) {
        do {
            _pendingPairId = static_cast<uint16_t>(esp_random());
        } while (_pendingPairId == NO_PAIR_ID || _pendingPairId == _pairId);
        _pendingToken = request.token;
    }

    PairPacket reply{};
    reply.token = request.token;
    reply.pairId = _pendingPairId;
    _transceiver.sendPair(reply, PacketKind::PAIR_REPLY);
    Serial.printf("[Main LoRa] Pair ID 0x%04X sent to remote 0x%04X\n", _pendingPairId, _pendingToken);

    const unsigned long confirmBy = millis() + TimingConfig::PAIR_CONFIRM_MS;
    if (static_cast<long>(confirmBy - _pairingEndsMs) > 0) {
        _pairingEndsMs = confirmBy;
    }
}

// The Remote polled with the new ID, so it has stored it
void LoRaManager::confirmPairing() {
    _pairId = _pendingPairId;
    _pendingPairId = NO_PAIR_ID;
    _pendingToken = 0;
    _pairingOpen = false;
    Serial.printf("[Main LoRa] Paired, ID 0x%04X%s\n", _pairId,
                  savePairId(_pairId) ? "" : " (could not be saved)");
}

bool LoRaManager::isRemoteConnected() const {
    if (!_hasSeenRemote) {
        return false;
    }
    return (millis() - _lastRemotePollMs) <= TimingConfig::LINK_TIMEOUT_MS;
}

bool LoRaManager::isRemoteRideActive() const {
    return _controlSource == ControlSource::REMOTE &&
           _activeRideId != 0 &&
           _state.getState() == StateManager::State::RUNNING;
}

const char* LoRaManager::getControlSourceName() const {
    switch (_controlSource) {
        case ControlSource::LOCAL:  return "LOCAL";
        case ControlSource::REMOTE: return "REMOTE";
        case ControlSource::NONE:
        default:                    return "NONE";
    }
}

void LoRaManager::onLocalStart() {
    if (_state.getState() == StateManager::State::IDLE) {
        _controlSource = ControlSource::LOCAL;
        _activeRideId = 0;
        _state.start();
        beginRide(false, _profile.getCurrentModeName());
        Serial.println("[Main] Local start engaged");
    }
}

void LoRaManager::onLocalStop() {
    if (_controlSource == ControlSource::REMOTE && _activeRideId != 0) {
        Serial.printf("[Main] Local stop overrode remote ride #%u\n", _activeRideId);
        _lastTerminatedRideId = _activeRideId;
    }
    _activeRideId = 0;
    _controlSource = ControlSource::NONE;
    _state.stop();
    endRide(RideEnd::STOP_BUTTON);
}

void LoRaManager::pollAndRespond(bool localStopHeld, bool cooldownActive, bool startupRamping) {
    uint8_t buffer[sizeof(RemotePollPacket)];
    const size_t len = _transceiver.receive(buffer, sizeof(buffer));
    if (len > 0) {
        RemotePollPacket poll{};
        PairPacket request{};
        bool validPoll = MessageParser::deserializePoll(buffer, len, _pairId, poll);
        if (!validPoll && _pairingOpen && _state.getState() == StateManager::State::IDLE &&
            MessageParser::deserializePoll(buffer, len, _pendingPairId, poll)) {
            confirmPairing();
            validPoll = true;
        }

        if (validPoll) {
            _transceiver.markValidRx();
            handleRemotePoll(poll, localStopHeld, cooldownActive, startupRamping);
            sendStatusReply(poll.seq, localStopHeld, cooldownActive, startupRamping);
        } else if (MessageParser::deserializePair(buffer, len, PacketKind::PAIR_REQUEST, request)) {
            handlePairRequest(request);
        } else {
            _transceiver.markInvalidRx(); // Damaged, or from another pair
        }
    }

    if (_pairingOpen && isPaired() && static_cast<long>(millis() - _pairingEndsMs) >= 0) {
        _pairingOpen = false;
        _pendingPairId = NO_PAIR_ID;
        Serial.println("[Main LoRa] Pairing closed, existing pairing kept");
    }

    // Fast fail-safe: cut engine immediately if active remote ride stops receiving RUN polls
    if (_controlSource == ControlSource::REMOTE && _state.getState() == StateManager::State::RUNNING) {
        unsigned long elapsed = millis() - _lastRemoteRunPacketMs;
        if (elapsed >= TimingConfig::REMOTE_RUN_FAILSAFE_MS) {
            Serial.printf("[Main LoRa] FAILSAFE: no RUN poll for %lu ms — stopping ride #%u\n",
                          elapsed, _activeRideId);
            _lastTerminatedRideId = _activeRideId;
            _activeRideId = 0;
            _controlSource = ControlSource::NONE;
            _state.stopWithTimeout(stopCooldownDuration);
            endRide(RideEnd::SIGNAL_LOST);
        }
    }

    // Clear ownership once engine returns to IDLE
    if (_state.getState() == StateManager::State::IDLE && _controlSource != ControlSource::NONE) {
        _controlSource = ControlSource::NONE;
        _activeRideId = 0;
    }
}

void LoRaManager::handleRemotePoll(const RemotePollPacket& poll,
                                   bool localStopHeld,
                                   bool cooldownActive,
                                   bool startupRamping) {
    (void)startupRamping;
    unsigned long now = millis();
    _lastRemotePollMs = now;
    _hasSeenRemote = true;
    _remoteBatteryMv = static_cast<uint16_t>(poll.battery) * 20;
    updateRideSignal(_transceiver.getCurrentRSSI(), _remoteBatteryMv);

    // Detect freshly booted Remote session: inherit Main's current speed & reset ride tracking
    if (poll.sessionId != _lastRemoteSessionId) {
        Serial.printf("[Main LoRa] New remote session 0x%04X (prev 0x%04X)\n",
                      poll.sessionId, _lastRemoteSessionId);
        if (_controlSource == ControlSource::REMOTE && _state.getState() == StateManager::State::RUNNING) {
            Serial.println("[Main LoRa] Remote rebooted mid-ride — stopping engine");
            _state.stopWithTimeout(stopCooldownDuration);
            endRide(RideEnd::REMOTE_RESTARTED);
        }
        _lastRemoteSessionId = poll.sessionId;
        _lastAppliedRemoteSpeedSeq = poll.reqSpeedSeq;
        _lastTerminatedRideId = 0;
        _activeRideId = 0;
        if (_controlSource == ControlSource::REMOTE) {
            _controlSource = ControlSource::NONE;
        }
    }

    // Apply Remote MENU speed changes (only when reqSpeedSeq advances)
    if (poll.reqSpeedSeq != _lastAppliedRemoteSpeedSeq) {
        uint8_t clampedPct = static_cast<uint8_t>(constrain(static_cast<int>(poll.reqSpeedPct), 0, 100));
        Serial.printf("[Main LoRa] Remote speed update: %u%% (seq %u)\n", clampedPct, poll.reqSpeedSeq);
        _state.setDirectPercentage(clampedPct);
        _lastAppliedRemoteSpeedSeq = poll.reqSpeedSeq;
    }

    const bool desiredRun = (poll.flags & RemoteFlags::DESIRED_RUN) != 0;

    if (desiredRun && poll.rideId != 0) {
        if (_controlSource == ControlSource::REMOTE &&
            _activeRideId == poll.rideId &&
            _state.getState() == StateManager::State::RUNNING) {
            // Ongoing remote ride supervision
            _lastRemoteRunPacketMs = now;
        } else if (_state.getState() == StateManager::State::IDLE &&
                   !localStopHeld &&
                   !cooldownActive &&
                   poll.rideId != _lastTerminatedRideId) {
            // Accept new remote start request
            _controlSource = ControlSource::REMOTE;
            _activeRideId = poll.rideId;
            _lastRemoteRunPacketMs = now;
            _state.start();
            beginRide(true, _profile.getCurrentModeName());
            updateRideSignal(_transceiver.getCurrentRSSI(), _remoteBatteryMv);
            Serial.printf("[Main LoRa] Accepted remote ride #%u (session 0x%04X)\n",
                          _activeRideId, _lastRemoteSessionId);
        }
    } else {
        // Remote wants STOP / IDLE — only stop rides owned by Remote (never stop a LOCAL run)
        if (_controlSource == ControlSource::REMOTE && _state.getState() == StateManager::State::RUNNING) {
            Serial.printf("[Main LoRa] Remote stopped ride #%u\n", _activeRideId);
            _lastTerminatedRideId = _activeRideId;
            _activeRideId = 0;
            _controlSource = ControlSource::NONE;
            _state.stopWithTimeout(stopCooldownDuration);
            endRide(RideEnd::RELEASED);
        }
    }
}

void LoRaManager::sendStatusReply(uint16_t ackSeq,
                                  bool localStopHeld,
                                  bool cooldownActive,
                                  bool startupRamping) {
    MainStatusPacket reply{};
    reply.ackSeq = ackSeq;
    reply.activeRideId = isRemoteRideActive() ? _activeRideId : 0;

    switch (_state.getState()) {
        case StateManager::State::IDLE:
            reply.engineState = static_cast<uint8_t>(MainEngineState::IDLE);
            break;
        case StateManager::State::RUNNING:
            reply.engineState = static_cast<uint8_t>(startupRamping ? MainEngineState::STARTING
                                                                    : MainEngineState::RUNNING);
            break;
        case StateManager::State::STOPPED:
        default:
            reply.engineState = static_cast<uint8_t>(MainEngineState::STOPPED);
            break;
    }

    reply.speedPct = static_cast<uint8_t>(constrain(_state.getDisplayedPercentage(), 0, 100));
    reply.speedSeq = _state.getSpeedSeq();
    reply.ackSpeedSeq = _lastAppliedRemoteSpeedSeq;
    reply.modeIdx = static_cast<uint8_t>(_profile.getCurrentProfile());

    // The name of a profile added by the rider travels in small parts, see namePart
    char name[PROFILE_NAME_LENGTH + 1] = {};
    strlcpy(name, _profile.getCurrentModeName(), sizeof(name));
    memcpy(reply.namePart, name + (ackSeq % NAME_PARTS) * NAME_CHARS_PER_STATUS, NAME_CHARS_PER_STATUS);

    reply.stopDelayMs = static_cast<uint16_t>(constrain(remoteStopDelayMs, 0UL, 30000UL));

    uint8_t flags = 0;
    if (cooldownActive) flags |= MainFlags::COOLDOWN_ACTIVE;
    if (localStopHeld)  flags |= MainFlags::LOCAL_STOP_HELD;
    if (_controlSource == ControlSource::LOCAL && _state.getState() == StateManager::State::RUNNING) {
        flags |= MainFlags::LOCAL_CONTROL;
    }
    if (startupRamping) flags |= MainFlags::STARTUP_RAMPING;
    reply.flags = flags;

    _transceiver.sendStatus(reply, _pairId);
}
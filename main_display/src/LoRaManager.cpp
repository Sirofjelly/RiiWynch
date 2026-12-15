#include "LoRaManager.h"
#include "Settings.h"
#include <Arduino.h>

using namespace RiiWynch::Protocol;

LoRaManager::LoRaManager(StateManager& stateMgr, ProfileManager& profileMgr)
    : _state(stateMgr), _profile(profileMgr) {}

bool LoRaManager::begin() {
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
}

void LoRaManager::pollAndRespond(bool localStopHeld, bool cooldownActive, bool startupRamping) {
    RemotePollPacket poll{};
    if (_transceiver.receivePoll(poll)) {
        handleRemotePoll(poll, localStopHeld, cooldownActive, startupRamping);
        sendStatusReply(poll.seq, localStopHeld, cooldownActive, startupRamping);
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

    // Detect freshly booted Remote session: inherit Main's current speed & reset ride tracking
    if (poll.sessionId != _lastRemoteSessionId) {
        Serial.printf("[Main LoRa] New remote session 0x%04X (prev 0x%04X)\n",
                      poll.sessionId, _lastRemoteSessionId);
        if (_controlSource == ControlSource::REMOTE && _state.getState() == StateManager::State::RUNNING) {
            Serial.println("[Main LoRa] Remote rebooted mid-ride — stopping engine");
            _state.stopWithTimeout(stopCooldownDuration);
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
    reply.modeIdx = static_cast<uint8_t>(constrain(_profile.getCurrentProfile(), 0, 3));
    reply.stopDelayMs = static_cast<uint16_t>(constrain(remoteStopDelayMs, 0UL, 30000UL));

    uint8_t flags = 0;
    if (cooldownActive) flags |= MainFlags::COOLDOWN_ACTIVE;
    if (localStopHeld)  flags |= MainFlags::LOCAL_STOP_HELD;
    if (_controlSource == ControlSource::LOCAL && _state.getState() == StateManager::State::RUNNING) {
        flags |= MainFlags::LOCAL_CONTROL;
    }
    if (startupRamping) flags |= MainFlags::STARTUP_RAMPING;
    reply.flags = flags;

    _transceiver.sendStatus(reply);
}
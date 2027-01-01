#pragma once

#include "StateManager.h"
#include "ProfileManager.h"
#include "LoRaTransceiver.h"
#include "Protocol.h"

class LoRaManager {
public:
    enum class ControlSource : uint8_t {
        NONE = 0,
        LOCAL = 1,
        REMOTE = 2
    };

    LoRaManager(StateManager& stateMgr, ProfileManager& profileMgr);

    bool begin();

    // Poll for incoming RemotePollPacket, apply commands/fail-safe, and immediately reply
    // with a MainStatusPacket (Main never transmits unsolicited).
    void pollAndRespond(bool localStopHeld, bool cooldownActive, bool startupRamping);

    void onLocalStart();
    void onLocalStop();

    // Pairing: opens a window in which a pairing Remote gets a new pair ID. The old pairing
    // stays valid until the new Remote has confirmed.
    void startPairing();
    bool isPaired() const { return _pairId != RiiWynch::Protocol::NO_PAIR_ID; }
    bool isPairingOpen() const { return _pairingOpen; }

    bool isRemoteConnected() const;
    bool isRemoteRideActive() const;
    ControlSource getControlSource() const { return _controlSource; }
    const char* getControlSourceName() const;
    uint16_t getActiveRideId() const { return _activeRideId; }

    // Battery voltage reported by the Remote, 0 while there is no link
    uint16_t getRemoteBatteryMv() const { return isRemoteConnected() ? _remoteBatteryMv : 0; }

    float getCurrentRSSI() const { return _transceiver.getCurrentRSSI(); }
    unsigned long getLastRxAgeMs() const { return _transceiver.getLastRxAgeMs(); }
    uint32_t getTxCount() const { return _transceiver.getTxCount(); }
    uint32_t getRxCount() const { return _transceiver.getRxCount(); }
    uint32_t getTxFailureCount() const { return _transceiver.getTxFailureCount(); }
    uint32_t getRxErrorCount() const { return _transceiver.getRxErrorCount(); }

private:
    void handlePairRequest(const RiiWynch::Protocol::PairPacket& request);
    void confirmPairing();
    void handleRemotePoll(const RiiWynch::Protocol::RemotePollPacket& poll,
                          bool localStopHeld,
                          bool cooldownActive,
                          bool startupRamping);
    void sendStatusReply(uint16_t ackSeq,
                         bool localStopHeld,
                         bool cooldownActive,
                         bool startupRamping);

    LoRaTransceiver _transceiver;
    StateManager& _state;
    ProfileManager& _profile;

    ControlSource _controlSource = ControlSource::NONE;
    uint16_t _activeRideId = 0;
    uint16_t _lastTerminatedRideId = 0;

    uint16_t _lastRemoteSessionId = 0;
    uint8_t _lastAppliedRemoteSpeedSeq = 0;

    uint16_t _pairId = RiiWynch::Protocol::NO_PAIR_ID;
    uint16_t _pendingPairId = RiiWynch::Protocol::NO_PAIR_ID; // Sent to a Remote, not confirmed yet
    uint16_t _pendingToken = 0;
    bool _pairingOpen = false;
    unsigned long _pairingEndsMs = 0;

    uint16_t _remoteBatteryMv = 0;
    bool _hasSeenRemote = false;
    unsigned long _lastRemotePollMs = 0;
    unsigned long _lastRemoteRunPacketMs = 0;
};
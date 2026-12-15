#pragma once
#include <stdint.h>

namespace RiiWynch {
namespace Protocol {

// Fixed Fast LoRa radio profile shared by Main Unit and Remote.
// 869.525 MHz lies in the EU/Swiss 869.4-869.65 MHz 10% duty-cycle SRD sub-band.
// At SF7 / BW 250 kHz / CR 4/5, each 14-17 byte packet has ~21 ms time-on-air.
struct RadioConfig {
    static constexpr float   FREQUENCY_MHZ    = 869.525f;
    static constexpr int     TX_POWER_DBM     = 14;
    static constexpr int     SPREADING_FACTOR = 7;
    static constexpr int     CODING_RATE      = 5;      // 4/5
    static constexpr float   BANDWIDTH_KHZ    = 250.0f;
    static constexpr uint8_t SYNC_WORD        = 0x2B;   // Private sync word (distinct from public LoRaWAN 0x34)
};

// Poll-Response timing & fail-safe parameters
struct TimingConfig {
    static constexpr unsigned long IDLE_POLL_INTERVAL_MS    = 250;  // 4 Hz while idle/menu (~8.2% duty cycle)
    static constexpr unsigned long ACTIVE_POLL_INTERVAL_MS  = 120;  // ~8.3 Hz while arming/cruising
    static constexpr unsigned long STOP_BURST_INTERVAL_MS   = 50;   // Fast follow-up polls on release/stop
    static constexpr uint8_t       STOP_BURST_COUNT         = 3;    // Immediate stop + 2 rapid confirmations
    static constexpr unsigned long START_ACCEPT_TIMEOUT_MS  = 1200; // Max time Remote waits for Start Acceptance
    static constexpr unsigned long REMOTE_RUN_FAILSAFE_MS   = 600;  // Main cuts engine if no RUN poll for 600 ms
    static constexpr unsigned long LINK_TIMEOUT_MS          = 1000; // Link status / RSSI expiry threshold
};

static constexpr uint8_t MAGIC_BYTE       = 0x52; // 'R'
static constexpr uint8_t PROTOCOL_VERSION = 2;

enum class PacketKind : uint8_t {
    REMOTE_POLL = 1,
    MAIN_STATUS = 2
};

enum class MainEngineState : uint8_t {
    IDLE     = 0,
    STARTING = 1,
    RUNNING  = 2,
    STOPPED  = 3
};

namespace RemoteFlags {
    static constexpr uint8_t DESIRED_RUN       = 1 << 0; // Level-triggered: 1 while rider wants motor running
    static constexpr uint8_t STOP_DELAY_ACTIVE = 1 << 1; // Informational: Remote Stop Delay armed
}

namespace MainFlags {
    static constexpr uint8_t COOLDOWN_ACTIVE = 1 << 0; // Stop relay cooldown active
    static constexpr uint8_t LOCAL_STOP_HELD = 1 << 1; // Physical stop switch held on Main Unit
    static constexpr uint8_t LOCAL_CONTROL   = 1 << 2; // Engine running under local Main Unit start
    static constexpr uint8_t STARTUP_RAMPING = 1 << 3; // Crank or startup ramp in progress
}

#pragma pack(push, 1)
// Remote -> Main (RF Initiator). 14 bytes total.
struct RemotePollPacket {
    uint8_t  magic;        // MAGIC_BYTE
    uint8_t  version;      // PROTOCOL_VERSION
    uint8_t  kind;         // PacketKind::REMOTE_POLL
    uint8_t  flags;        // RemoteFlags bitmask
    uint16_t seq;          // Monotonic poll sequence number
    uint16_t sessionId;    // Random non-zero ID per Remote boot
    uint16_t rideId;       // Incremented on each new ARMING attempt (0 when idle)
    uint8_t  reqSpeedPct;  // Requested target speed (0-100)
    uint8_t  reqSpeedSeq;  // Incremented only when rider commits a speed in MENU
    uint16_t crc16;        // CRC-16/CCITT-FALSE over preceding bytes
};

// Main -> Remote (RF Responder — transmitted only in reply to RemotePollPacket). 17 bytes total.
struct MainStatusPacket {
    uint8_t  magic;        // MAGIC_BYTE
    uint8_t  version;      // PROTOCOL_VERSION
    uint8_t  kind;         // PacketKind::MAIN_STATUS
    uint8_t  flags;        // MainFlags bitmask
    uint16_t ackSeq;       // Echoes RemotePollPacket::seq
    uint16_t activeRideId; // 0 if no active remote ride; echoes accepted rideId while running
    uint8_t  engineState;  // MainEngineState
    uint8_t  speedPct;     // Authoritative speed percentage on Main (0-100)
    uint8_t  speedSeq;     // Incremented whenever Main's speed changes
    uint8_t  ackSpeedSeq;  // Echoes RemotePollPacket::reqSpeedSeq once applied
    uint8_t  modeIdx;      // 0=SURF, 1=SKIM, 2=SMOOTH, 3=MANUAL
    uint16_t stopDelayMs;  // Configured Remote Stop Delay (0-30000 ms)
    uint16_t crc16;        // CRC-16/CCITT-FALSE over preceding bytes
};
#pragma pack(pop)

static_assert(sizeof(RemotePollPacket) == 14, "RemotePollPacket must be 14 bytes");
static_assert(sizeof(MainStatusPacket) == 17, "MainStatusPacket must be 17 bytes");

} // namespace Protocol
} // namespace RiiWynch
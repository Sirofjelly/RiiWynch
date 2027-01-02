#pragma once
#include <stdint.h>

namespace RiiWynch {
namespace Protocol {

// Fixed Fast LoRa radio profile shared by Main Unit and Remote.
// 869.525 MHz lies in the EU/Swiss 869.4-869.65 MHz 10% duty-cycle SRD sub-band.
// At SF7 / BW 250 kHz / CR 4/5, each packet has 23-26 ms time-on-air. Polls of up to 15 bytes and
// replies of up to 19 bytes take no longer than shorter ones.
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
    static constexpr unsigned long IDLE_POLL_INTERVAL_MS    = 500;  // After IDLE_DELAY_MS without a ride or button press (~5% duty cycle)
    static constexpr unsigned long RECENT_POLL_INTERVAL_MS  = 250;  // Until then, e.g. right after a ride
    static constexpr unsigned long IDLE_DELAY_MS            = 5000; // Longer than the stop burst and the default cooldown
    static constexpr unsigned long ACTIVE_POLL_INTERVAL_MS  = 120;  // ~8.3 Hz while arming/cruising
    static constexpr unsigned long REPLY_WAIT_MS            = 120;  // A new speed waits this long for the previous reply
    static constexpr unsigned long SPEED_RETRY_MS           = 2000; // Time a new speed is repeated quickly, then with every poll
    static constexpr unsigned long STOP_BURST_INTERVAL_MS   = 50;   // Fast follow-up polls on release/stop
    static constexpr uint8_t       STOP_BURST_COUNT         = 3;    // Immediate stop + 2 rapid confirmations
    static constexpr unsigned long START_ACCEPT_TIMEOUT_MS  = 1200; // Max time Remote waits for Start Acceptance
    static constexpr unsigned long REMOTE_RUN_FAILSAFE_MS   = 600;  // Main cuts engine if no RUN poll for 600 ms
    static constexpr unsigned long LINK_TIMEOUT_MS          = 2000; // Link status / RSSI display, allows 3 lost idle polls
    static constexpr unsigned long RIDE_LINK_TIMEOUT_MS     = 1000; // Remote ends its ride, and shows NO LINK during and after one
    static constexpr unsigned long PAIR_REQUEST_INTERVAL_MS = 500;
    static constexpr unsigned long PAIR_WINDOW_MS           = 60000; // Pairing ends after this if a pairing already exists
    static constexpr unsigned long PAIR_CONFIRM_MS          = 2000;  // Time the Remote has to confirm a new pair ID
};

static constexpr uint8_t MAGIC_BYTE       = 0x52; // 'R'
static constexpr uint8_t PROTOCOL_VERSION = 4;

// Riding profiles. 0 to 3 are built in, the rider can add more up to MAX_PROFILES.
static constexpr uint8_t BUILT_IN_PROFILES   = 4;  // 0=SURF, 1=SKIM, 2=SMOOTH, 3=MANUAL
static constexpr uint8_t MAX_PROFILES        = 10;
static constexpr uint8_t PROFILE_NAME_LENGTH = 8;
static constexpr uint8_t NAME_CHARS_PER_STATUS = 2;
static constexpr uint8_t NAME_PARTS = PROFILE_NAME_LENGTH / NAME_CHARS_PER_STATUS;

enum class PacketKind : uint8_t {
    REMOTE_POLL = 1,
    MAIN_STATUS = 2,
    PAIR_REQUEST = 3, // Remote -> Main, only while the Remote is pairing
    PAIR_REPLY   = 4  // Main -> Remote, only while the Main Unit's pairing window is open
};

// Each Main Unit / Remote pair shares a random non-zero 16-bit pair ID. It is not sent in
// polls and replies: it seeds their CRC, so packets from another pair fail the CRC check
// without adding airtime. This prevents mix-ups between winches, it is not encryption.
static constexpr uint16_t NO_PAIR_ID = 0;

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
// Remote -> Main (RF Initiator). 15 bytes total.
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
    uint8_t  battery;      // Remote battery voltage in 20 mV steps
    uint16_t crc16;        // CRC-16/CCITT-FALSE over preceding bytes
};

// Main -> Remote (RF Responder — transmitted only in reply to RemotePollPacket). 19 bytes total.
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
    uint8_t  modeIdx;      // Profile, 0 to MAX_PROFILES - 1
    char     namePart[NAME_CHARS_PER_STATUS]; // Part (ackSeq % NAME_PARTS) of the profile name, padded with 0
    uint16_t stopDelayMs;  // Configured Remote Stop Delay (0-30000 ms)
    uint16_t crc16;        // CRC-16/CCITT-FALSE over preceding bytes
};

// Exchanged only while pairing, with an unseeded CRC. 9 bytes total.
struct PairPacket {
    uint8_t  magic;
    uint8_t  version;
    uint8_t  kind;    // PAIR_REQUEST or PAIR_REPLY
    uint16_t token;   // Remote's session ID, so a reply reaches only the Remote that asked
    uint16_t pairId;  // New pair ID in PAIR_REPLY, NO_PAIR_ID in PAIR_REQUEST
    uint16_t crc16;
};
#pragma pack(pop)

static_assert(sizeof(RemotePollPacket) == 15, "RemotePollPacket must be 15 bytes");
static_assert(sizeof(MainStatusPacket) == 19, "MainStatusPacket must be 19 bytes");
static_assert(sizeof(PairPacket) == 9, "PairPacket must be 9 bytes");

} // namespace Protocol
} // namespace RiiWynch
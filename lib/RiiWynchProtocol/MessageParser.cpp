#include "MessageParser.h"
#include <string.h>

namespace RiiWynch {
namespace Protocol {

uint16_t MessageParser::computeCrc16(const uint8_t* data, size_t length, uint16_t pairId) {
    // CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF), seeded with the pair ID. For packets of
    // the same length, different seeds always give different CRCs.
    uint16_t crc = 0xFFFF ^ pairId;
    for (size_t i = 0; i < length; ++i) {
        crc ^= static_cast<uint16_t>(data[i]) << 8;
        for (uint8_t bit = 0; bit < 8; ++bit) {
            if (crc & 0x8000) {
                crc = static_cast<uint16_t>((crc << 1) ^ 0x1021);
            } else {
                crc = static_cast<uint16_t>(crc << 1);
            }
        }
    }
    return crc;
}

size_t MessageParser::serializePoll(RemotePollPacket& pkt, uint16_t pairId, uint8_t* buffer, size_t bufferSize) {
    if (pairId == NO_PAIR_ID || buffer == nullptr || bufferSize < sizeof(RemotePollPacket)) {
        return 0;
    }
    pkt.magic = MAGIC_BYTE;
    pkt.version = PROTOCOL_VERSION;
    pkt.kind = static_cast<uint8_t>(PacketKind::REMOTE_POLL);
    pkt.crc16 = computeCrc16(reinterpret_cast<const uint8_t*>(&pkt), sizeof(RemotePollPacket) - sizeof(pkt.crc16), pairId);
    memcpy(buffer, &pkt, sizeof(RemotePollPacket));
    return sizeof(RemotePollPacket);
}

bool MessageParser::deserializePoll(const uint8_t* buffer, size_t bufferSize, uint16_t pairId, RemotePollPacket& pkt) {
    if (pairId == NO_PAIR_ID || buffer == nullptr || bufferSize != sizeof(RemotePollPacket)) {
        return false;
    }
    memcpy(&pkt, buffer, sizeof(RemotePollPacket));

    if (pkt.magic != MAGIC_BYTE ||
        pkt.version != PROTOCOL_VERSION ||
        pkt.kind != static_cast<uint8_t>(PacketKind::REMOTE_POLL) ||
        pkt.sessionId == 0) {
        return false;
    }

    const uint16_t expectedCrc = computeCrc16(buffer, sizeof(RemotePollPacket) - sizeof(pkt.crc16), pairId);
    if (pkt.crc16 != expectedCrc) {
        return false;
    }
    return true;
}

size_t MessageParser::serializeStatus(MainStatusPacket& pkt, uint16_t pairId, uint8_t* buffer, size_t bufferSize) {
    if (pairId == NO_PAIR_ID || buffer == nullptr || bufferSize < sizeof(MainStatusPacket)) {
        return 0;
    }
    pkt.magic = MAGIC_BYTE;
    pkt.version = PROTOCOL_VERSION;
    pkt.kind = static_cast<uint8_t>(PacketKind::MAIN_STATUS);
    pkt.crc16 = computeCrc16(reinterpret_cast<const uint8_t*>(&pkt), sizeof(MainStatusPacket) - sizeof(pkt.crc16), pairId);
    memcpy(buffer, &pkt, sizeof(MainStatusPacket));
    return sizeof(MainStatusPacket);
}

bool MessageParser::deserializeStatus(const uint8_t* buffer, size_t bufferSize, uint16_t pairId, MainStatusPacket& pkt) {
    if (pairId == NO_PAIR_ID || buffer == nullptr || bufferSize != sizeof(MainStatusPacket)) {
        return false;
    }
    memcpy(&pkt, buffer, sizeof(MainStatusPacket));

    if (pkt.magic != MAGIC_BYTE ||
        pkt.version != PROTOCOL_VERSION ||
        pkt.kind != static_cast<uint8_t>(PacketKind::MAIN_STATUS) ||
        pkt.engineState > static_cast<uint8_t>(MainEngineState::STOPPED) ||
        pkt.modeIdx >= MAX_PROFILES) {
        return false;
    }

    const uint16_t expectedCrc = computeCrc16(buffer, sizeof(MainStatusPacket) - sizeof(pkt.crc16), pairId);
    if (pkt.crc16 != expectedCrc) {
        return false;
    }
    return true;
}

size_t MessageParser::serializePair(PairPacket& pkt, PacketKind kind, uint8_t* buffer, size_t bufferSize) {
    if (buffer == nullptr || bufferSize < sizeof(PairPacket)) {
        return 0;
    }
    pkt.magic = MAGIC_BYTE;
    pkt.version = PROTOCOL_VERSION;
    pkt.kind = static_cast<uint8_t>(kind);
    pkt.crc16 = computeCrc16(reinterpret_cast<const uint8_t*>(&pkt), sizeof(PairPacket) - sizeof(pkt.crc16));
    memcpy(buffer, &pkt, sizeof(PairPacket));
    return sizeof(PairPacket);
}

bool MessageParser::deserializePair(const uint8_t* buffer, size_t bufferSize, PacketKind kind, PairPacket& pkt) {
    if (buffer == nullptr || bufferSize != sizeof(PairPacket)) {
        return false;
    }
    memcpy(&pkt, buffer, sizeof(PairPacket));

    return pkt.magic == MAGIC_BYTE &&
           pkt.version == PROTOCOL_VERSION &&
           pkt.kind == static_cast<uint8_t>(kind) &&
           pkt.token != 0 &&
           pkt.crc16 == computeCrc16(buffer, sizeof(PairPacket) - sizeof(pkt.crc16));
}

} // namespace Protocol
} // namespace RiiWynch
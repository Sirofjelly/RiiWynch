#include "MessageParser.h"
#include <string.h>

namespace RiiWynch {
namespace Protocol {

uint16_t MessageParser::computeCrc16(const uint8_t* data, size_t length) {
    // CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF)
    uint16_t crc = 0xFFFF;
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

size_t MessageParser::serializePoll(RemotePollPacket& pkt, uint8_t* buffer, size_t bufferSize) {
    if (buffer == nullptr || bufferSize < sizeof(RemotePollPacket)) {
        return 0;
    }
    pkt.magic = MAGIC_BYTE;
    pkt.version = PROTOCOL_VERSION;
    pkt.kind = static_cast<uint8_t>(PacketKind::REMOTE_POLL);
    pkt.crc16 = computeCrc16(reinterpret_cast<const uint8_t*>(&pkt), sizeof(RemotePollPacket) - sizeof(pkt.crc16));
    memcpy(buffer, &pkt, sizeof(RemotePollPacket));
    return sizeof(RemotePollPacket);
}

bool MessageParser::deserializePoll(const uint8_t* buffer, size_t bufferSize, RemotePollPacket& pkt) {
    if (buffer == nullptr || bufferSize != sizeof(RemotePollPacket)) {
        return false;
    }
    memcpy(&pkt, buffer, sizeof(RemotePollPacket));

    if (pkt.magic != MAGIC_BYTE ||
        pkt.version != PROTOCOL_VERSION ||
        pkt.kind != static_cast<uint8_t>(PacketKind::REMOTE_POLL) ||
        pkt.sessionId == 0) {
        return false;
    }

    const uint16_t expectedCrc = computeCrc16(buffer, sizeof(RemotePollPacket) - sizeof(pkt.crc16));
    if (pkt.crc16 != expectedCrc) {
        return false;
    }
    return true;
}

size_t MessageParser::serializeStatus(MainStatusPacket& pkt, uint8_t* buffer, size_t bufferSize) {
    if (buffer == nullptr || bufferSize < sizeof(MainStatusPacket)) {
        return 0;
    }
    pkt.magic = MAGIC_BYTE;
    pkt.version = PROTOCOL_VERSION;
    pkt.kind = static_cast<uint8_t>(PacketKind::MAIN_STATUS);
    pkt.crc16 = computeCrc16(reinterpret_cast<const uint8_t*>(&pkt), sizeof(MainStatusPacket) - sizeof(pkt.crc16));
    memcpy(buffer, &pkt, sizeof(MainStatusPacket));
    return sizeof(MainStatusPacket);
}

bool MessageParser::deserializeStatus(const uint8_t* buffer, size_t bufferSize, MainStatusPacket& pkt) {
    if (buffer == nullptr || bufferSize != sizeof(MainStatusPacket)) {
        return false;
    }
    memcpy(&pkt, buffer, sizeof(MainStatusPacket));

    if (pkt.magic != MAGIC_BYTE ||
        pkt.version != PROTOCOL_VERSION ||
        pkt.kind != static_cast<uint8_t>(PacketKind::MAIN_STATUS) ||
        pkt.engineState > static_cast<uint8_t>(MainEngineState::STOPPED) ||
        pkt.modeIdx >= 4) {
        return false;
    }

    const uint16_t expectedCrc = computeCrc16(buffer, sizeof(MainStatusPacket) - sizeof(pkt.crc16));
    if (pkt.crc16 != expectedCrc) {
        return false;
    }
    return true;
}

} // namespace Protocol
} // namespace RiiWynch
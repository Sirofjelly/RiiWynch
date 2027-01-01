#pragma once
#include "Protocol.h"
#include <stddef.h>

namespace RiiWynch {
namespace Protocol {

class MessageParser {
public:
    static uint16_t computeCrc16(const uint8_t* data, size_t length, uint16_t pairId = NO_PAIR_ID);

    static size_t serializePoll(RemotePollPacket& pkt, uint16_t pairId, uint8_t* buffer, size_t bufferSize);
    static bool deserializePoll(const uint8_t* buffer, size_t bufferSize, uint16_t pairId, RemotePollPacket& pkt);

    static size_t serializeStatus(MainStatusPacket& pkt, uint16_t pairId, uint8_t* buffer, size_t bufferSize);
    static bool deserializeStatus(const uint8_t* buffer, size_t bufferSize, uint16_t pairId, MainStatusPacket& pkt);

    static size_t serializePair(PairPacket& pkt, PacketKind kind, uint8_t* buffer, size_t bufferSize);
    static bool deserializePair(const uint8_t* buffer, size_t bufferSize, PacketKind kind, PairPacket& pkt);
};

} // namespace Protocol
} // namespace RiiWynch
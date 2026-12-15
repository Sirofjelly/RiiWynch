#pragma once
#include "Protocol.h"
#include <stddef.h>

namespace RiiWynch {
namespace Protocol {

class MessageParser {
public:
    static uint16_t computeCrc16(const uint8_t* data, size_t length);

    static size_t serializePoll(RemotePollPacket& pkt, uint8_t* buffer, size_t bufferSize);
    static bool deserializePoll(const uint8_t* buffer, size_t bufferSize, RemotePollPacket& pkt);

    static size_t serializeStatus(MainStatusPacket& pkt, uint8_t* buffer, size_t bufferSize);
    static bool deserializeStatus(const uint8_t* buffer, size_t bufferSize, MainStatusPacket& pkt);
};

} // namespace Protocol
} // namespace RiiWynch
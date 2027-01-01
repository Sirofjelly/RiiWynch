#include "LoRaTransceiver.h"
#include "MessageParser.h"
#include <Arduino.h>

LoRaTransceiver* LoRaTransceiver::_instance = nullptr;

LoRaTransceiver::LoRaTransceiver()
    : _mod(new Module(L_CS, L_DIO1, L_RST, L_BUSY, SPI)),
      _radio(_mod) {
    _instance = this;
}

LoRaTransceiver::~LoRaTransceiver() {
    if (_initialized) {
        _radio.setDio1Action(nullptr);
    }
    delete _mod;
}

void IRAM_ATTR LoRaTransceiver::onReceive() {
    if (_instance) {
        _instance->_packetReady = true;
    }
}

bool LoRaTransceiver::begin(float freq, int power, int sf, int cr, float bw) {
    _initialized = false;
    _packetReady = false;

    // Enable LoRa power rail (VEXT active LOW on Heltec V3)
    pinMode(VEXT, OUTPUT);
    digitalWrite(VEXT, LOW);

    // Heltec WiFi LoRa 32 V3 SX1262 SPI pins: SCK=9, MISO=11, MOSI=10, SS=8
    SPI.begin(9, 11, 10, 8);

    int state = _radio.begin(freq, bw, sf, cr, RiiWynch::Protocol::RadioConfig::SYNC_WORD, power);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[LoRa] SX1262 begin failed: %d\n", state);
        return false;
    }

    state = _radio.setCRC(true);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[LoRa] setCRC failed: %d\n", state);
        return false;
    }

    _radio.setDio1Action(onReceive);
    state = _radio.startReceive();
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[LoRa] startReceive failed: %d\n", state);
        _radio.setDio1Action(nullptr);
        return false;
    }

    _initialized = true;
    _consecutiveTxFailures = 0;
    Serial.printf("[LoRa] Fast LoRa ready: %.3f MHz, SF%d, BW %.1f kHz, CR 4/%d, %d dBm, Sync 0x%02X\n",
                  freq, sf, bw, cr, power, RiiWynch::Protocol::RadioConfig::SYNC_WORD);
    return true;
}

void LoRaTransceiver::reportTxFailure() {
    _txFailures++;
    if (_consecutiveTxFailures < UINT8_MAX) {
        _consecutiveTxFailures++;
    }
    if (_consecutiveTxFailures == TX_WATCHDOG_WARN) {
        Serial.printf("[LoRa] WARNING: %u consecutive TX failures\n", _consecutiveTxFailures);
    } else if (_consecutiveTxFailures == TX_WATCHDOG_CRIT ||
               (_consecutiveTxFailures > TX_WATCHDOG_CRIT && (_consecutiveTxFailures % TX_WATCHDOG_CRIT) == 0)) {
        Serial.printf("[LoRa] CRITICAL: %u consecutive TX failures — radio may be unresponsive\n",
                      _consecutiveTxFailures);
    }
}

bool LoRaTransceiver::transmitRaw(const uint8_t* buffer, size_t len) {
    if (!_initialized || buffer == nullptr || len == 0) {
        reportTxFailure();
        return false;
    }

    _radio.setDio1Action(nullptr);
    int txState = _radio.transmit(const_cast<uint8_t*>(buffer), len);
    _packetReady = false;
    _radio.setDio1Action(onReceive);
    int rxState = _radio.startReceive();

    if (rxState != RADIOLIB_ERR_NONE) {
        Serial.printf("[LoRa] Failed to return to RX after TX: %d\n", rxState);
    }

    if (txState != RADIOLIB_ERR_NONE) {
        Serial.printf("[LoRa TX] Error: %d\n", txState);
        reportTxFailure();
        return false;
    }

    _txCount++;
    _consecutiveTxFailures = 0;
    return true;
}

size_t LoRaTransceiver::receive(uint8_t* buffer, size_t bufferSize) {
    if (!_initialized || !_packetReady) {
        return 0;
    }

    _packetReady = false;
    _radio.setDio1Action(nullptr);

    size_t packetLen = _radio.getPacketLength();
    bool ok = false;

    if (packetLen == 0 || packetLen > bufferSize) {
        _rxErrors++;
    } else {
        int state = _radio.readData(buffer, packetLen);
        if (state == RADIOLIB_ERR_NONE) {
            _packetRssi = _radio.getRSSI();
            ok = true;
        } else {
            _rxErrors++;
            if (state != RADIOLIB_ERR_CRC_MISMATCH) {
                Serial.printf("[LoRa RX] Read error: %d\n", state);
            }
        }
    }

    _radio.setDio1Action(onReceive);
    _radio.startReceive();
    return ok ? packetLen : 0;
}

void LoRaTransceiver::markValidRx() {
    if (_packetRssi > -200.0f && _packetRssi < 50.0f) {
        _lastRSSI = _packetRssi;
    }
    _lastRxTimeMs = millis();
    _hasReceivedPacket = true;
    _rxCount++;
}

bool LoRaTransceiver::sendPoll(RiiWynch::Protocol::RemotePollPacket& pkt, uint16_t pairId) {
    uint8_t buffer[sizeof(pkt)];
    size_t len = RiiWynch::Protocol::MessageParser::serializePoll(pkt, pairId, buffer, sizeof(buffer));
    return (len > 0) && transmitRaw(buffer, len);
}

bool LoRaTransceiver::sendStatus(RiiWynch::Protocol::MainStatusPacket& pkt, uint16_t pairId) {
    uint8_t buffer[sizeof(pkt)];
    size_t len = RiiWynch::Protocol::MessageParser::serializeStatus(pkt, pairId, buffer, sizeof(buffer));
    return (len > 0) && transmitRaw(buffer, len);
}

bool LoRaTransceiver::sendPair(RiiWynch::Protocol::PairPacket& pkt, RiiWynch::Protocol::PacketKind kind) {
    uint8_t buffer[sizeof(pkt)];
    size_t len = RiiWynch::Protocol::MessageParser::serializePair(pkt, kind, buffer, sizeof(buffer));
    return (len > 0) && transmitRaw(buffer, len);
}

bool LoRaTransceiver::isRSSIStale() const {
    if (!_hasReceivedPacket) {
        return true;
    }
    return (millis() - _lastRxTimeMs) > RiiWynch::Protocol::TimingConfig::LINK_TIMEOUT_MS;
}

float LoRaTransceiver::getCurrentRSSI() const {
    return isRSSIStale() ? -999.0f : _lastRSSI;
}

unsigned long LoRaTransceiver::getLastRxAgeMs() const {
    if (!_hasReceivedPacket) {
        return UINT32_MAX;
    }
    return millis() - _lastRxTimeMs;
}

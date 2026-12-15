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

bool LoRaTransceiver::receiveRaw(uint8_t* buffer, size_t expectedLen, float& outRssi) {
    if (!_initialized || !_packetReady) {
        return false;
    }

    _packetReady = false;
    _radio.setDio1Action(nullptr);

    size_t packetLen = _radio.getPacketLength();
    bool ok = false;

    if (packetLen != expectedLen) {
        _rxErrors++;
    } else {
        int state = _radio.readData(buffer, packetLen);
        if (state == RADIOLIB_ERR_NONE) {
            outRssi = _radio.getRSSI();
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
    return ok;
}

void LoRaTransceiver::recordValidRx(float packetRssi) {
    if (packetRssi > -200.0f && packetRssi < 50.0f) {
        _lastRSSI = packetRssi;
    }
    _lastRxTimeMs = millis();
    _hasReceivedPacket = true;
    _rxCount++;
}

bool LoRaTransceiver::sendPoll(RiiWynch::Protocol::RemotePollPacket& pkt) {
    uint8_t buffer[sizeof(RiiWynch::Protocol::RemotePollPacket)];
    size_t len = RiiWynch::Protocol::MessageParser::serializePoll(pkt, buffer, sizeof(buffer));
    return (len > 0) && transmitRaw(buffer, len);
}

bool LoRaTransceiver::receivePoll(RiiWynch::Protocol::RemotePollPacket& pkt) {
    uint8_t buffer[sizeof(RiiWynch::Protocol::RemotePollPacket)];
    float packetRssi = -999.0f;
    if (!receiveRaw(buffer, sizeof(buffer), packetRssi)) {
        return false;
    }
    if (!RiiWynch::Protocol::MessageParser::deserializePoll(buffer, sizeof(buffer), pkt)) {
        _rxErrors++;
        return false;
    }
    recordValidRx(packetRssi);
    return true;
}

bool LoRaTransceiver::sendStatus(RiiWynch::Protocol::MainStatusPacket& pkt) {
    uint8_t buffer[sizeof(RiiWynch::Protocol::MainStatusPacket)];
    size_t len = RiiWynch::Protocol::MessageParser::serializeStatus(pkt, buffer, sizeof(buffer));
    return (len > 0) && transmitRaw(buffer, len);
}

bool LoRaTransceiver::receiveStatus(RiiWynch::Protocol::MainStatusPacket& pkt) {
    uint8_t buffer[sizeof(RiiWynch::Protocol::MainStatusPacket)];
    float packetRssi = -999.0f;
    if (!receiveRaw(buffer, sizeof(buffer), packetRssi)) {
        return false;
    }
    if (!RiiWynch::Protocol::MessageParser::deserializeStatus(buffer, sizeof(buffer), pkt)) {
        _rxErrors++;
        return false;
    }
    recordValidRx(packetRssi);
    return true;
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

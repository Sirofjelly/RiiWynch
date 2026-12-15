#pragma once
#include <RadioLib.h>
#include "Protocol.h"

// LoRa pinout definitions for Heltec WiFi LoRa 32 V3 (SX1262)
#define L_CS   8
#define L_DIO1 14
#define L_RST  12
#define L_BUSY 13
#define VEXT   21

class LoRaTransceiver {
public:
    LoRaTransceiver();
    ~LoRaTransceiver();

    bool begin(float freq = RiiWynch::Protocol::RadioConfig::FREQUENCY_MHZ,
               int power = RiiWynch::Protocol::RadioConfig::TX_POWER_DBM,
               int sf = RiiWynch::Protocol::RadioConfig::SPREADING_FACTOR,
               int cr = RiiWynch::Protocol::RadioConfig::CODING_RATE,
               float bw = RiiWynch::Protocol::RadioConfig::BANDWIDTH_KHZ);

    bool isInitialized() const { return _initialized; }

    bool sendPoll(RiiWynch::Protocol::RemotePollPacket& pkt);
    bool receivePoll(RiiWynch::Protocol::RemotePollPacket& pkt);

    bool sendStatus(RiiWynch::Protocol::MainStatusPacket& pkt);
    bool receiveStatus(RiiWynch::Protocol::MainStatusPacket& pkt);

    bool isPacketAvailable() const { return _packetReady; }

    float getCurrentRSSI() const;
    bool isRSSIStale() const;
    unsigned long getLastRxAgeMs() const;

    uint32_t getTxCount() const { return _txCount; }
    uint32_t getRxCount() const { return _rxCount; }
    uint32_t getTxFailureCount() const { return _txFailures; }
    uint32_t getRxErrorCount() const { return _rxErrors; }

private:
    bool transmitRaw(const uint8_t* buffer, size_t len);
    bool receiveRaw(uint8_t* buffer, size_t expectedLen, float& outRssi);
    void recordValidRx(float packetRssi);
    void reportTxFailure();

    Module* _mod;
    SX1262 _radio;
    volatile bool _packetReady = false;
    bool _initialized = false;

    float _lastRSSI = -999.0f;
    unsigned long _lastRxTimeMs = 0;
    bool _hasReceivedPacket = false;

    uint32_t _txCount = 0;
    uint32_t _rxCount = 0;
    uint32_t _txFailures = 0;
    uint32_t _rxErrors = 0;
    uint8_t _consecutiveTxFailures = 0;

    static constexpr uint8_t TX_WATCHDOG_WARN = 5;
    static constexpr uint8_t TX_WATCHDOG_CRIT = 15;

    static void IRAM_ATTR onReceive();
    static LoRaTransceiver* _instance;
};
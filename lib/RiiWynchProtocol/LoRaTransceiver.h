#pragma once
#include <RadioLib.h>
#include <FreeRTOS.h>
#include <semphr.h>
#include <atomic>
#include "Protocol.h"

// LoRa pinout definitions
#define L_CS   8
#define L_DIO1 14
#define L_RST  12
#define L_BUSY 13
#define VEXT   21

// Message priority levels for queue handling
enum class MessagePriority : uint8_t {
    LOW_PRIORITY = 0,        // HEARTBEAT, regular messages
    NORMAL_PRIORITY = 1,     // KEEPALIVE, VALUE_SET, DISPLAY_UPDATE
    HIGH_PRIORITY = 2,       // ACK messages, MODE_UPDATE  
    CRITICAL_PRIORITY = 3    // START_MOTOR, STOP_MOTOR (safety critical)
};

class LoRaTransceiver {
public:
    LoRaTransceiver();
    ~LoRaTransceiver();

    static bool isValidBandwidth(float bw);
    static bool isValidConfig(float freq, int power, int sf, int cr, float bw);

    bool begin(float freq = 868.0, int power = 14, int sf = 8, int cr = 5, float bw = 125.0);
    bool isInitialized() const { return _initialized; }
    bool transmit(const RiiWynch::Protocol::Message& msg);
    bool transmitWithPriority(const RiiWynch::Protocol::Message& msg, MessagePriority priority);
    bool isMessageAvailable();
    bool receive(RiiWynch::Protocol::Message& msg);
    float getRSSI();
    float getCurrentRSSI();
    void updateRealTimeRSSI();
    bool isRSSIStale(); // Returns true if RSSI data is stale (mutex timeout or old data)

private:
    Module* mod;
    SX1262 radio;
    SemaphoreHandle_t loraMutex;
    volatile bool messageReady;
    volatile bool _initialized;
    volatile float lastRSSI;
    volatile unsigned long lastRSSIUpdate;
    volatile bool rssiIsStale; // True if RSSI couldn't be updated due to mutex timeout
    static const unsigned long RSSI_STALE_THRESHOLD = 10000; // ms - RSSI older than this is considered stale
    
    // TX failure watchdog
    std::atomic<uint8_t> _consecutiveTxFailures{0};
    static const uint8_t TX_WATCHDOG_WARN = 3;   // Warn after this many consecutive TX failures
    static const uint8_t TX_WATCHDOG_CRIT = 10;  // Critical alert after this many consecutive TX failures
    void reportTxFailure(); // Increment watchdog counter and emit warn/critical log

    // Priority-based mutex acquisition
    bool acquireMutexWithPriority(MessagePriority priority, TickType_t maxWait);
    TickType_t getTimeoutForPriority(MessagePriority priority);
    MessagePriority getMessagePriority(const RiiWynch::Protocol::Message& msg);
    
    static void IRAM_ATTR onReceive();
    static LoRaTransceiver* instance;
}; 
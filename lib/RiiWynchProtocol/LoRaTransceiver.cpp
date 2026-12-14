#include "LoRaTransceiver.h"
#include "MessageParser.h"
#include <Arduino.h>
#include <math.h>

LoRaTransceiver* LoRaTransceiver::instance = nullptr;

LoRaTransceiver::LoRaTransceiver()
    : mod(new Module(L_CS, L_DIO1, L_RST, L_BUSY, SPI)),
      radio(mod),
      loraMutex(NULL),
      messageReady(false),
      _initialized(false),
      lastRSSI(-999.0f),  // Initialize with invalid RSSI value
      lastRSSIUpdate(0),
      rssiIsStale(true) {  // Start as stale until first successful read
    instance = this;
}

LoRaTransceiver::~LoRaTransceiver() {
    if (loraMutex != NULL) {
        vSemaphoreDelete(loraMutex);
        loraMutex = NULL;
    }
    delete mod;
}

void IRAM_ATTR LoRaTransceiver::onReceive() {
    if (instance) {
        instance->messageReady = true;
    }
}

bool LoRaTransceiver::isValidBandwidth(float bw) {
    static const float validBandwidths[] = {
        7.8f, 10.4f, 15.6f, 20.8f, 31.25f, 41.7f, 62.5f, 125.0f, 250.0f, 500.0f
    };
    if (!isfinite(bw)) {
        return false;
    }
    for (float valid : validBandwidths) {
        if (fabsf(bw - valid) < 0.15f) {
            return true;
        }
    }
    return false;
}

bool LoRaTransceiver::isValidConfig(float freq, int power, int sf, int cr, float bw) {
    if (!isfinite(freq) || freq < 137.0f || freq > 1020.0f) {
        return false;
    }
    if (power < 2 || power > 22) {
        return false;
    }
    if (sf < 6 || sf > 12) {
        return false;
    }
    if (cr < 5 || cr > 8) {
        return false;
    }
    if (!isValidBandwidth(bw)) {
        return false;
    }
    return true;
}

bool LoRaTransceiver::begin(float freq, int power, int sf, int cr, float bw) {
    // Validate configuration parameters before touching hardware
    if (!isfinite(freq) || freq < 137.0f || freq > 1020.0f) {
        Serial.printf("[Transceiver] Bad config: frequency %.1f MHz out of range (137-1020 MHz)\n", freq);
        return false;
    }
    if (power < 2 || power > 22) {
        Serial.printf("[Transceiver] Bad config: power %d dBm out of range (2-22 dBm)\n", power);
        return false;
    }
    if (sf < 6 || sf > 12) {
        Serial.printf("[Transceiver] Bad config: spreading factor %d out of range (6-12)\n", sf);
        return false;
    }
    if (cr < 5 || cr > 8) {
        Serial.printf("[Transceiver] Bad config: coding rate %d out of range (5-8)\n", cr);
        return false;
    }
    if (!isValidBandwidth(bw)) {
        Serial.printf("[Transceiver] Bad config: bandwidth %.2f kHz not supported by SX1262\n", bw);
        return false;
    }

    // Create mutex once; begin() can be called repeatedly via restart().
    if (loraMutex == NULL) {
        loraMutex = xSemaphoreCreateMutex();
        if (loraMutex == NULL) {
            Serial.println("[Transceiver] Failed to create LoRa mutex!");
            return false;
        }
    }

    if (xSemaphoreTake(loraMutex, pdMS_TO_TICKS(2000)) != pdTRUE) {
        Serial.println("[Transceiver] Failed to acquire LoRa mutex for begin/restart!");
        return false;
    }

    // Pause RX callbacks while reconfiguring radio
    radio.setDio1Action(nullptr);
    messageReady = false;

    // Enable LoRa power (VEXT)
    pinMode(VEXT, OUTPUT);
    digitalWrite(VEXT, LOW); // Enable LoRa power

    // Use correct SPI pins for Heltec WiFi LoRa 32 (V3)
    SPI.begin(9, 11, 10, 8); // SCK, MISO, MOSI, SS

    int state = radio.begin(freq);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[Transceiver] LoRa init failed: %d\n", state);
        _initialized = false;
        xSemaphoreGive(loraMutex);
        return false;
    }

    state = radio.setOutputPower(power);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[Transceiver] LoRa setOutputPower failed: %d\n", state);
        _initialized = false;
        xSemaphoreGive(loraMutex);
        return false;
    }

    state = radio.setSpreadingFactor(sf);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[Transceiver] LoRa setSpreadingFactor failed: %d\n", state);
        _initialized = false;
        xSemaphoreGive(loraMutex);
        return false;
    }

    state = radio.setCodingRate(cr);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[Transceiver] LoRa setCodingRate failed: %d\n", state);
        _initialized = false;
        xSemaphoreGive(loraMutex);
        return false;
    }

    state = radio.setBandwidth(bw);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[Transceiver] LoRa setBandwidth failed: %d\n", state);
        _initialized = false;
        xSemaphoreGive(loraMutex);
        return false;
    }

    radio.setDio1Action(onReceive);
    state = radio.startReceive();
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[Transceiver] LoRa startReceive failed: %d\n", state);
        radio.setDio1Action(nullptr);
        _initialized = false;
        xSemaphoreGive(loraMutex);
        return false;
    }

    _initialized = true;
    _consecutiveTxFailures.store(0);
    xSemaphoreGive(loraMutex);
    return true;
}

MessagePriority LoRaTransceiver::getMessagePriority(const RiiWynch::Protocol::Message& msg) {
    switch (msg.type) {
        case RiiWynch::Protocol::MessageType::START_MOTOR:
        case RiiWynch::Protocol::MessageType::STOP_MOTOR:
            return MessagePriority::CRITICAL_PRIORITY;
            
        case RiiWynch::Protocol::MessageType::ACK_VAL:
        case RiiWynch::Protocol::MessageType::ACK_DSP:
        case RiiWynch::Protocol::MessageType::MODE_UPDATE:
        case RiiWynch::Protocol::MessageType::ACK_START_MOTOR:
        case RiiWynch::Protocol::MessageType::ACK_REMOTE_SETTINGS:
            return MessagePriority::HIGH_PRIORITY;
            
        case RiiWynch::Protocol::MessageType::KEEPALIVE:
        case RiiWynch::Protocol::MessageType::VALUE_SET:
        case RiiWynch::Protocol::MessageType::DISPLAY_UPDATE:
        case RiiWynch::Protocol::MessageType::LORA_SETTINGS:
        case RiiWynch::Protocol::MessageType::REMOTE_SETTINGS:
            return MessagePriority::NORMAL_PRIORITY;
            
        case RiiWynch::Protocol::MessageType::HEARTBEAT:
        case RiiWynch::Protocol::MessageType::BUTTON_PRESS:
        default:
            return MessagePriority::LOW_PRIORITY;
    }
}

TickType_t LoRaTransceiver::getTimeoutForPriority(MessagePriority priority) {
    switch (priority) {
        case MessagePriority::CRITICAL_PRIORITY:
            return pdMS_TO_TICKS(1000);  // 1 second for safety-critical messages
        case MessagePriority::HIGH_PRIORITY:
            return pdMS_TO_TICKS(500);   // 500ms for important messages
        case MessagePriority::NORMAL_PRIORITY:
            return pdMS_TO_TICKS(100);   // 100ms for normal messages
        case MessagePriority::LOW_PRIORITY:
        default:
            return pdMS_TO_TICKS(50);    // 50ms for low priority messages
    }
}

bool LoRaTransceiver::acquireMutexWithPriority(MessagePriority priority, TickType_t maxWait) {
    if (loraMutex == NULL) {
        return false;
    }

    // For critical messages, temporarily raise task priority to ensure they get through
    UBaseType_t originalPriority = 0;
    bool priorityRaised = false;
    TaskHandle_t currentTask = xTaskGetCurrentTaskHandle();
    
    if (priority == MessagePriority::CRITICAL_PRIORITY && currentTask != NULL) {
        originalPriority = uxTaskPriorityGet(currentTask);
        if (originalPriority < configMAX_PRIORITIES - 1) {
            vTaskPrioritySet(currentTask, configMAX_PRIORITIES - 1);
            priorityRaised = true;
            Serial.printf("[Transceiver] CRITICAL message - raised task priority from %u to %u\n", 
                         static_cast<unsigned>(originalPriority),
                         static_cast<unsigned>(configMAX_PRIORITIES - 1));
        }
    }
    
    bool acquired = xSemaphoreTake(loraMutex, maxWait) == pdTRUE;
    
    // Always restore original priority if it was raised (even if originalPriority == 0)
    if (priorityRaised) {
        vTaskPrioritySet(currentTask, originalPriority);
        Serial.printf("[Transceiver] Restored task priority to %u\n",
                      static_cast<unsigned>(originalPriority));
    }
    
    return acquired;
}

bool LoRaTransceiver::transmit(const RiiWynch::Protocol::Message& msg) {
    MessagePriority priority = getMessagePriority(msg);
    return transmitWithPriority(msg, priority);
}

void LoRaTransceiver::reportTxFailure() {
    uint8_t prev = _consecutiveTxFailures.load();
    while (prev < UINT8_MAX && !_consecutiveTxFailures.compare_exchange_weak(prev, prev + 1)) {
    }
    uint8_t current = (prev < UINT8_MAX) ? static_cast<uint8_t>(prev + 1) : UINT8_MAX;

    if (current == TX_WATCHDOG_WARN) {
        Serial.printf("[Transceiver] WARNING: %u consecutive TX failures — possible LoRa disconnect or interference\n",
                      current);
    } else if (current == TX_WATCHDOG_CRIT || (current > TX_WATCHDOG_CRIT && (current % TX_WATCHDOG_CRIT) == 0)) {
        Serial.printf("[Transceiver] CRITICAL: %u consecutive TX failures — LoRa hardware may be unresponsive\n",
                      current);
    }
}

bool LoRaTransceiver::transmitWithPriority(const RiiWynch::Protocol::Message& msg, MessagePriority priority) {
    if (!_initialized || loraMutex == NULL) {
        reportTxFailure();
        return false;
    }

    TickType_t timeout = getTimeoutForPriority(priority);
    
    if (priority == MessagePriority::CRITICAL_PRIORITY) {
        Serial.printf("[Transceiver] CRITICAL message type %d - using %lums timeout\n", 
                     static_cast<int>(msg.type), static_cast<unsigned long>(pdTICKS_TO_MS(timeout)));
    }
    
    if (!acquireMutexWithPriority(priority, timeout)) {
        Serial.printf("[Transceiver TX] Failed to get mutex for priority %d message (type %d) after %lums\n", 
                     static_cast<int>(priority), static_cast<int>(msg.type),
                     static_cast<unsigned long>(pdTICKS_TO_MS(timeout)));
        
        reportTxFailure();

        // For critical messages, this is a severe error that needs attention
        if (priority == MessagePriority::CRITICAL_PRIORITY) {
            Serial.println("[Transceiver TX] !!! CRITICAL MESSAGE FAILED - SAFETY COMPROMISED !!!");
        }
        return false;
    }

    uint8_t buffer[sizeof(RiiWynch::Protocol::Message)];
    size_t len = RiiWynch::Protocol::MessageParser::serialize(msg, buffer, sizeof(buffer));

    bool result = false;
    if (len > 0) {
        // Disable interrupt while transmitting, then re-arm interrupt before entering RX mode
        radio.setDio1Action(nullptr);
        int txResult = radio.transmit(buffer, len);
        messageReady = false;
        radio.setDio1Action(onReceive);
        radio.startReceive();
        
        if (txResult != RADIOLIB_ERR_NONE) {
            Serial.printf("[Transceiver TX] Error: %d\n", txResult);
            reportTxFailure();
        } else {
            result = true;
            _consecutiveTxFailures.store(0); // Reset watchdog on successful transmit
            if (priority == MessagePriority::CRITICAL_PRIORITY) {
                Serial.printf("[Transceiver] CRITICAL message type %d sent successfully\n", 
                             static_cast<int>(msg.type));
            }
        }
    }

    xSemaphoreGive(loraMutex);
    return result;
}

bool LoRaTransceiver::isMessageAvailable() {
    return messageReady;
}

bool LoRaTransceiver::receive(RiiWynch::Protocol::Message& msg) {
    if (!_initialized || !messageReady || loraMutex == NULL) {
        return false;
    }

    if (xSemaphoreTake(loraMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
        return false; // Could not get mutex, try again later
    }
    
    messageReady = false; 

    radio.setDio1Action(nullptr); // Disable interrupt while processing

    int packetLength = radio.getPacketLength();
    uint8_t buffer[sizeof(RiiWynch::Protocol::Message)];
    bool success = false;

    if (packetLength != static_cast<int>(sizeof(buffer))) {
        Serial.printf("[Transceiver RX] Invalid packet size: %d, expected %u. Flushing.\n",
                      packetLength, static_cast<unsigned>(sizeof(buffer)));
    } else {
        int state = radio.readData(buffer, packetLength);
        if (state == RADIOLIB_ERR_NONE) {
            if (RiiWynch::Protocol::MessageParser::deserialize(buffer, packetLength, msg)) {
                float packetRSSI = radio.getRSSI();
                if (packetRSSI > -200.0f && packetRSSI < 50.0f) {
                    lastRSSI = packetRSSI;
                    lastRSSIUpdate = millis();
                    rssiIsStale = false;
                }
                success = true;
            } else {
                Serial.println("[Transceiver RX] Deserialization failed.");
            }
        } else {
            Serial.printf("[Transceiver RX] Read error: %d\n", state);
        }
    }

    // Re-arm DIO1 callback before starting receive so no packet IRQ is missed
    radio.setDio1Action(onReceive);
    radio.startReceive();
    xSemaphoreGive(loraMutex);

    return success;
}

float LoRaTransceiver::getRSSI() {
    if (!_initialized || loraMutex == NULL) {
        return -999.0f;
    }
    if (xSemaphoreTake(loraMutex, pdMS_TO_TICKS(20)) != pdTRUE) {
        return getCurrentRSSI();
    }
    float rssi = radio.getRSSI();
    xSemaphoreGive(loraMutex);
    return rssi;
}

float LoRaTransceiver::getCurrentRSSI() {
    return isRSSIStale() ? -999.0f : lastRSSI;
}

void LoRaTransceiver::updateRealTimeRSSI() {
    // RSSI is meaningful for the last valid packet, not as a free-running poll.
    // Keep this method for callers, but only mark stale when no packet arrived recently.
    if (millis() - lastRSSIUpdate > RSSI_STALE_THRESHOLD) {
        rssiIsStale = true;
    }
}

bool LoRaTransceiver::isRSSIStale() {
    // RSSI is stale if explicitly marked or if too much time has passed since last update
    unsigned long elapsed = millis() - lastRSSIUpdate;
    return rssiIsStale || (elapsed > RSSI_STALE_THRESHOLD);
} 

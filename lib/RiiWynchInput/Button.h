#pragma once
#include <Arduino.h>
#include <atomic>
#include <functional>

// The pin is read by a timer, so that short presses are not lost while loop() draws or sends.
// The callbacks run in update().
class Button {
public:
    using ButtonCallback = std::function<void()>;

    Button(uint8_t pin, uint8_t pullup_type = INPUT_PULLUP, bool active_low = true);

    void begin();
    void update();

    void onPress(ButtonCallback callback);
    void onHold(ButtonCallback callback, unsigned long repeat_interval = 200);

    bool isPressed() const;

private:
    void sample();
    bool readPin() const;

    static constexpr unsigned long SAMPLE_INTERVAL_MS = 5;
    static constexpr uint8_t       DEBOUNCE_SAMPLES   = 6;   // Equal readings in a row, 30 ms
    static constexpr unsigned long SAMPLE_TIMEOUT_MS  = 250; // No readings for this long: not pressed
    static constexpr unsigned long HOLD_START_MS      = 500;

    const uint8_t _pin;
    const uint8_t _pullup_type;
    const bool _active_low;
    bool _initialized = false;

    // Written by the timer
    uint8_t _changed_samples = 0;
    std::atomic<bool> _pressed{false};
    std::atomic<uint8_t> _press_count{0};
    std::atomic<uint32_t> _press_start_time{0};
    std::atomic<uint32_t> _last_sample_time{0};

    uint8_t _handled_presses = 0;
    unsigned long _last_repeat_time = 0;
    unsigned long _hold_repeat_interval = 200;

    ButtonCallback _press_callback = nullptr;
    ButtonCallback _hold_callback = nullptr;
};

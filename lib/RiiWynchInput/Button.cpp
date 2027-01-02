#include "Button.h"
#include <esp_timer.h>

Button::Button(uint8_t pin, uint8_t pullup_type, bool active_low)
    : _pin(pin),
      _pullup_type(pullup_type),
      _active_low(active_low) {}

bool Button::readPin() const {
    return digitalRead(_pin) == (_active_low ? LOW : HIGH);
}

void Button::begin() {
    if (_initialized) {
        return;
    }
    _initialized = true;
    pinMode(_pin, _pullup_type);
    _last_sample_time = millis();
    _press_start_time = millis();
    _pressed = readPin();

    esp_timer_create_args_t args{};
    args.callback = [](void* button) { static_cast<Button*>(button)->sample(); };
    args.arg = this;
    args.name = "button";
    esp_timer_handle_t timer = nullptr;
    if (esp_timer_create(&args, &timer) != ESP_OK ||
        esp_timer_start_periodic(timer, SAMPLE_INTERVAL_MS * 1000) != ESP_OK) {
        Serial.printf("[Button] Timer for pin %u failed\n", _pin);
    }
}

void Button::sample() {
    _last_sample_time = millis();
    const bool pressed = readPin();
    if (pressed == _pressed) {
        _changed_samples = 0;
        return;
    }
    if (++_changed_samples < DEBOUNCE_SAMPLES) {
        return;
    }
    _changed_samples = 0;
    if (pressed) {
        _press_start_time = millis();
        _press_count++;
    }
    _pressed = pressed;
}

void Button::update() {
    begin();

    if (_handled_presses != _press_count) {
        _handled_presses++;
        _last_repeat_time = 0;
        if (_press_callback) {
            _press_callback();
        }
    }

    if (_hold_callback && isPressed()) {
        const uint32_t start = _press_start_time; // Read before millis(), the timer may change it
        const uint32_t now = millis();
        if (now - start >= HOLD_START_MS &&
            (_last_repeat_time == 0 || now - _last_repeat_time >= _hold_repeat_interval)) {
            _last_repeat_time = now;
            _hold_callback();
        }
    }
}

void Button::onPress(ButtonCallback callback) {
    _press_callback = callback;
}

void Button::onHold(ButtonCallback callback, unsigned long repeat_interval) {
    _hold_callback = callback;
    _hold_repeat_interval = repeat_interval;
}

bool Button::isPressed() const {
    const uint32_t lastSample = _last_sample_time; // Read before millis(), the timer may change it
    return _pressed && millis() - lastSample < SAMPLE_TIMEOUT_MS;
}

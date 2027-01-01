#pragma once
#include <stdint.h>

class StateManager {
public:
    enum class State {
        IDLE,
        RUNNING,
        STOPPED
    };

    void setState(State newState);
    State getState() const;
    unsigned long getStateEnterTime() const;
    void start();
    void stop();
    void stopWithTimeout(unsigned long timeoutMs = 5000);
    void shouldStayStopped(bool stopButtonPressed);
    void exitStop();

    void increase();
    void decrease();
    bool needsDisplayUpdate();
    void updateDisplayStep();
    int getTargetPercentage() const;
    int getDisplayedPercentage() const;
    uint8_t getSpeedSeq() const;
    void setTargetPercentage(int percentage);
    void setDirectPercentage(int percentage); // Set both target and displayed immediately
    void update(); // Add an update method for state transitions

private:
    State currentState = State::IDLE;
    unsigned long stateEnterTime = 0;
    unsigned long lastRuntimeUpdateTime = 0;
    bool hasTimeout = false; // Track if current stop has a timeout
    unsigned long timeoutDuration = 0; // Duration for timeout

    int targetPercentage = 0;
    int displayedPercentage = 0;
    uint8_t speedSeq = 0;
    unsigned long lastUpdateTime = 0;
    const unsigned long updateInterval = 10;
    bool displayUpdateRequested = false; // Flag to trigger display updates
};
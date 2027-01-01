# How RiiWynch works

## Communication

The Remote sends a poll and the Main Unit answers each valid one. The Main Unit never sends on its own.

```mermaid
sequenceDiagram
    participant R as Remote
    participant M as Main Unit
    loop every 120 ms while riding, 500 ms when idle
        R->>M: Poll (run wanted, ride ID, speed, battery)
        Note over M: Ignore if the checksum does not match the pair ID
        M->>R: Status (engine state, stop, cooldown, speed, mode and its name, delay)
    end
```

## Pairing

```mermaid
sequenceDiagram
    participant R as Remote
    participant M as Main Unit
    Note over M: Never paired, or "Pair New Remote" pressed
    Note over R: Never paired, or both buttons held at power-on
    R->>M: Pair request (session ID)
    M->>R: Pair reply (session ID, new pair ID)
    Note over R: Save the pair ID
    R->>M: First poll with the new pair ID
    Note over M: Save the pair ID, the old Remote is no longer accepted
```

## Remote

```mermaid
stateDiagram-v2
    [*] --> Pairing: never paired, or both buttons held
    [*] --> Idle: paired
    Pairing --> Idle: paired, or 60 s without success if paired before
    Idle --> Arming: one button held
    Idle --> Menu: 3 taps
    Menu --> Idle: 1.5 s without a press, speed sent
    Arming --> Idle: released, both pressed (delay gesture), or not accepted within 1.2 s
    Arming --> Cruising: start accepted by the Main Unit
    Cruising --> Idle: released (after the hands-free delay, if set)
    Cruising --> Idle: ride ended by the Main Unit, or no link for 1 s
```

After pairing, power-on or a ride that was cut short, buttons are ignored until both are released.

## Main Unit

```mermaid
stateDiagram-v2
    [*] --> Cooldown: power-on or restart
    Cooldown --> Idle: cooldown over and stop button not pressed
    Idle --> Running: start button, or start from the paired Remote
    Idle --> Stopped: stop button
    Running --> Stopped: stop button
    Running --> Stopped: Remote released, or no run signal for 600 ms (Remote rides only)
    Stopped --> Cooldown: stop button released
    Stopped --> Idle: cooldown over
```

The engine stop is active in `Stopped` and `Cooldown`. Both end after the stop cooldown, which is counted once per stop. While the stop button is held, it starts again.

## Start sequence

```mermaid
flowchart LR
    A[Gas to idle angle] --> B[Starter on]
    B --> C{Mode}
    C -->|SURF, SKIM, SMOOTH, own profiles| D[Ramp to stage 1] --> E[Ramp to stage 2] --> F[Ramp to set speed] --> G[Set speed]
    C -->|MANUAL| G
```

A stop at any point switches the starter off and sets the gas servo to 0.

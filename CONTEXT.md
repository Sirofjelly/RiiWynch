# RiiWynch

RiiWynch controls an engine-driven wakeboard winch through a main unit on the winch and a handheld remote.

## Language

**Main Unit**:
The controller on the winch, responsible for the engine hardware.
_Avoid_: Main display, receiver

**Remote**:
The handheld controller used by the rider to start, stop, and adjust the ride.
_Avoid_: Remote display, sender

**Cruising**:
The ride state in which the Remote considers the motor run accepted by the Main Unit and actively supervised by rider input.
_Avoid_: Running, started

**Arming**:
The pre-cruise state in which the rider is intentionally requesting a motor start, but the ride is not yet cruising.
_Avoid_: Starting, warmup

**Start Acceptance**:
The Main Unit's confirmation that a rider's start request is valid and the motor start sequence has begun.
_Avoid_: Start ACK, received start

**Remote Stop Delay**:
The grace period after the rider releases the Remote controls before the ride is stopped.
_Avoid_: Delay, timeout

**Stop Request**:
The rider's request to end the ride as soon and as reliably as possible.
_Avoid_: Stop packet, release event

**Ride Supervision**:
The Remote's ongoing signal that cruising is still intentionally active, including during the Remote Stop Delay grace period.
_Avoid_: Keepalive, heartbeat

**Pairing**:
The permanent link between one Main Unit and one Remote, based on a shared pair ID. Both ignore packets from other pairs.
_Avoid_: Connection, binding

**Stop Cooldown**:
The time during which the engine stop stays active after a stop or a restart of the Main Unit, and no start is accepted.
_Avoid_: Wait time, lockout

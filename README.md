# RiiWynch

Wireless control for an engine-driven wakeboard winch, built from two ESP32 boards that talk over LoRa:

- **Main Unit**: sits on the winch and controls throttle, choke, brake, starter and engine stop.
- **Remote**: handheld, used by the rider to start, stop and set the speed.

> ⚠️ This project controls a combustion engine that pulls a person. Test every change without an engine first. You are responsible for safe wiring, testing and use.

## Hardware

Both units use a **Heltec WiFi LoRa 32 V3** (ESP32-S3, SX1262) and an external 128x64 SSD1306 OLED. The Heltec's built-in display is not used.

### Main Unit pins

| Function | GPIO | Notes |
|---|---|---|
| Start button | 2 | To GND |
| Stop button | 4 | **Normally closed** to GND. Pressed or broken wire = stop |
| Choke button | 5 | To GND |
| Brake button | 6 | To GND |
| Up button | 7 | To GND |
| Down button | 40 | To GND |
| Starter relay | 41 | LOW = starter on |
| Stop relay | 42 | HIGH = stop engine |
| Gas servo | 35 | |
| Choke servo | 36 | |
| Brake servo | 47 | |
| OLED SDA / SCL | 19 / 20 | |

### Remote pins

| Function | GPIO | Notes |
|---|---|---|
| Up button | 7 | To GND |
| Down button | 4 | To GND |
| OLED SDA / SCL | 19 / 20 | |
| Battery voltage | 1 | On the Heltec board, switched with GPIO 37 |

### Engine stop wiring

The engine must stop when the Main Unit loses power, and no software can do that. Wire the stop relay so that its **normally closed** contact pulls the spark plug to ground:

| Main Unit | GPIO 42 | Stop relay | Spark |
|---|---|---|---|
| No power | - | released | grounded, engine stops |
| Stop or cooldown | HIGH | released | grounded, engine stops |
| Ready or running | LOW | pulled in | free |

Check all three rows with a multimeter before connecting an engine. If the relay is pulled in during a stop, its input logic is the wrong way round for this firmware.

## Build and flash

Install [PlatformIO](https://platformio.org/) (for example the VS Code extension), then flash each board with its own environment:

```bash
pio run -e main_display -t upload
pio run -e remote_display -t upload
```

With both boards plugged in, add `--upload-port` so that each gets the right firmware. The `_production` environments build the same firmware without debug logging.

**Always flash both units from the same version.** Units with different protocol versions ignore each other, and the Remote then shows `NO LINK`.

Keep ESP32Servo at 3.0.6: version 6.0.0 sends the choke signal to the gas servo.

## Pairing

A Main Unit only obeys the Remote it is paired with, so several winches can be used near each other.

- **First time:** switch on both units. They pair by themselves within a few seconds. Set up one winch at a time.
- **New Remote:** open the *Remote* tab of the web interface and press *Pair new remote*. Within 60 seconds, switch on the Remote while holding both of its buttons until it shows `PAIR`. The old Remote stops working once the new one is paired.

The pairing survives restarts. It prevents mix-ups, but it is not encryption and does not protect against a deliberate attack. All units share one radio channel, so a second winch nearby can still cause lost packets.

## Using the Remote

| Action | How |
|---|---|
| Start | Hold one button for about 1 second |
| Ride | Keep holding at least one button |
| Stop | Release both buttons |
| Hands-free delay | While `READY`, hold both buttons for about 0.6 seconds. Repeat to switch it off |
| Change speed | Tap 3 times, then use Up / Down. The Main Unit follows at once. The menu closes after 1.5 seconds without a press |

With the **hands-free delay**, the engine keeps running for the set time after both buttons are released. It applies to one ride only and must be set again for the next one. `DELAY OFF` means that it was cancelled because the ride was cut short.

After a ride was cut short, release both buttons before starting again.

| Remote shows | Meaning |
|---|---|
| `READY` | A start will be accepted |
| `ARMING` | Start requested |
| `CRUISE` | Riding |
| `STOP` | The engine is being stopped, or stop is pressed on the Main Unit |
| `WAIT` | Cooldown, no start possible yet |
| `RUN` | The engine was started at the Main Unit |
| `NO LINK` | No contact with the paired Main Unit |
| `PAIR` | Looking for a Main Unit to pair with |

Around it, the Remote shows the signal, the profile and its battery at the top, and the set speed and hands-free delay at the bottom.

| Symbol | Meaning |
|---|---|
| Signal bars | 4 bars from -80 dBm, 3 from -95, 2 from -105, 1 from -113. Also on the Main Unit. See [Reception limits](#reception-limits) |
| X instead of the bars | No contact with the other unit |
| Battery | 4 segments from 4.0 V, 3 from 3.85 V, 2 from 3.7 V, 1 from 3.5 V. Empty: charge the Remote |

The exact values are in the *Remote* tab of the web interface.

## Using the Main Unit

- **Start / Stop**: start and stop locally. Stop always has priority.
- **Up / Down**: change the speed.
- **Up + Down for 1 second**: next mode (SURF, SKIM, SMOOTH, MANUAL, then your own profiles). The Main Unit always starts in SURF.
- **Choke / Brake**: move the servo while pressed.

In SURF, SKIM, SMOOTH and your own profiles the throttle follows a start ramp, with its own settings for each mode. MANUAL goes straight to the set speed after the starter.

**A ride started at the Main Unit does not depend on the Remote.** Releasing the Remote's buttons or losing its signal does not stop it. Stop it at the Main Unit.

## Web interface

Connect to the Wi-Fi network `RiiWynch` (default password `123456789`). The phone then usually opens the page by itself or offers it as a sign-in page. If not, or for longer use, open <http://192.168.4.1> in the browser. The winch has no internet, so the phone may warn about that.

- **Home**: state, profile, set speed, Remote battery, signal and the last ride.
- **Profiles**: start ramp with a live curve, separately for each profile.
- **Engine**: starter time, stop cooldown and servo angles, the same for all profiles.
- **Remote**: hands-free delay, connection and pairing.
- **Stats**: starts, running time and the last 20 rides with length, end, weakest signal and Remote battery.
- **Wi-Fi**: password. Change the default one, because anyone on this Wi-Fi can change the engine settings.

Times are entered in seconds. Changed fields are highlighted until you press *Save*.

**Your own profiles:** choose the profile you want to copy in the *Profiles* tab, enter a name under *New profile* and press *Add*. You can add up to 6, with names of up to 8 characters. The four built-in ones cannot be deleted.

During a ride the web interface shows the live values, but refuses changes. It runs on its own processor core, so a slow phone cannot delay a stop.

**Forgotten password:** hold Up + Down on the Main Unit while switching it on and keep holding for 3 seconds, until it shows `WIFI RST`. The default password is then valid again.

## Safety functions

| Situation | Reaction |
|---|---|
| Both Remote buttons released | Engine stop, after the hands-free delay if set |
| Main Unit gets no valid run signal for 600 ms in a Remote ride | Engine stop |
| Stop button pressed or its wire broken | Engine stop, no start possible |
| Main Unit restarts | Engine stop for the cooldown time before any start is possible |
| Main Unit loses power | Engine stop through the normally closed relay, see [Engine stop wiring](#engine-stop-wiring) |
| Firmware hangs for 3 seconds | Restart, and so an engine stop |
| Button still held after a ride was cut short | No new start until both buttons are released |

The stop cooldown is 3 seconds by default and applies to all profiles (*Engine* tab). Make sure that this is long enough to bring your engine to a halt.

## Radio

| Setting | Value |
|---|---|
| Frequency | 869.525 MHz (EU and Swiss 869.4 to 869.65 MHz band) |
| LoRa | SF7, 250 kHz, coding rate 4/5 |
| Power | 14 dBm |
| Poll interval | 120 ms while starting and riding, then 250 ms for 5 s, then 500 ms |

The Remote polls and the Main Unit only ever replies. Each packet is about 23 to 26 ms long. This band allows 10 % transmit time on average. Each unit uses about 5 % when idle and about 20 % while riding, which averages out at 10 % with roughly 18 minutes of riding per hour. The profile is fixed in `lib/RiiWynchProtocol/Protocol.h`; check your local rules before using it elsewhere.

### Reception limits

Reception ends at about **-120 dBm**, the theoretical limit for these radio settings. With interference nearby it can end earlier, at around -110 to -115 dBm. The closer the value is to 0, the better.

| Signal | Bars | Meaning |
|---|---|---|
| -80 dBm or better | 4 | Very good |
| -95 to -80 dBm | 3 | Good |
| -105 to -95 dBm | 2 | Usable, little reserve |
| -113 to -105 dBm | 1 | Weak, dropouts possible |
| Below -113 dBm | 0 | At the limit, the connection can be lost at any moment |

Stay at **-100 dBm or better** while riding. A body or water between the two units can quickly cost 10 to 20 dB, for example after a fall. Twice the distance costs at least 6 dB, and usually more close to the water.

If the signal is lost in a ride started with the Remote, the engine stops after 0.6 seconds. A ride started at the Main Unit keeps running.

These levels are estimates and have not been measured on the water yet. To check your spot, ride at different distances and look at the *Stats* tab: it shows the weakest signal of each ride and whether it ended with a lost signal.

## Project structure

```
main_display/src/       Main Unit firmware
remote_display/src/     Remote firmware
lib/RiiWynchProtocol/   Packets, pairing and radio driver
lib/RiiWynchDisplay/    Shared display drawing
lib/RiiWynchInput/      Buttons
platformio.ini          Build environments
```

More: [how the system works](system_flowchart.md) and [terms used in the code](CONTEXT.md).

To see the log of a connected board, run `pio device monitor`. GitHub builds all four environments for every pull request.

# Constellation firmware app

Constellation is the eleventh native MeowKit app. The current screen references are
in [design/constellation.md](design/constellation.md). The app is built into the
firmware image; it is not loaded from the SD card.

## Controls

- Sky: swipe up or press joystick Up for the next signal; swipe down or press
  Down for the previous signal. Tap a planet or press A for its details. B
  starts a new scan. Hold B to leave the app.
- Signal details: A starts body-shadow bearing for that signal; B returns to
  the sky. The page shows the observed name, radio, RSSI, channel for WiFi,
  address, and age of the last observation.
- Bearing: keep the device flat against your chest and turn slowly through one
  circle. A restarts the measurement; B returns to signal details. Angles are
  relative to the start of the turn. The arrow appears only after at least
  330 degrees of rotation, 12 of 16 angular bins with observations, no gap
  longer than two bins, an 8 dB peak-to-dip swing, and a neighboring weak bin.

The sky maps stronger RSSI to a larger planet closer to the center. Position,
color, rings, and moons are visual cues based on the radio address, not measured
direction or distance. WiFi observations expire after 20 seconds and BLE after
10 seconds. BLE requires Bluetooth to be enabled in Settings. WiFi scan results
may be interrupted or delayed by other WiFi activity.

## Build and check

```sh
clang++ -std=c++17 -Wall -Wextra -Werror host_tests/signal_scope_model_test.cpp -o /tmp/constellation_model_test
/tmp/constellation_model_test
uvx --from platformio pio run -e esp32s3box
```

The build creates `.pio/build/esp32s3box/firmware.bin`. The app has not yet been
checked on a physical MeowKit. The bearing method is an estimate based on a
body-shadow RSSI dip and can be distorted by reflections or sparse samples.

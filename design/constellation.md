# Constellation screen concept

![Constellation sky and signal details](constellation-v3.png)

![Body-shadow bearing screen](body-shadow-bearing-v1.png)

These mockups guide the firmware's Constellation sky, signal details, and
per-signal bearing screen. They are visual references, not pixel-perfect
renders of the firmware. The earlier
`constellation-v1.png` and `constellation-v2.png` are retained as prior concepts.

## Screen and controls

- Use the firmware's 320 × 240 landscape layout and the black, lime (`#BBE700`),
  white, and dark-gray palette from `src/app/app_common/mk_tui.h`.
- Draw one planet per recently observed Wi-Fi access point or BLE advertiser.
  Stronger RSSI puts a planet closer to the center and makes it larger and
  brighter. Use a small palette of lime, cyan, amber, and violet. Assign hue,
  angle, and any tiny moon or Saturn-like ring from a stable hash of the radio
  address so each planet keeps its appearance between redraws. Brightness can
  respond to strength and fade with age. Hue and ornaments are decorative, not
  a device classification. Constellation angle is not a measured bearing or
  physical distance.
- Use a small neutral receiver mark at the center, with no cat head there.
- Rank visible signals by RSSI, strongest first. Highlight the selected planet and
  show its type, measured RSSI, and available details (Wi-Fi channel or when a
  BLE advertisement was last seen). Show the selected position as `n / total`.
- An upward touch swipe selects the next signal; a downward swipe selects the
  previous one, wrapping at the ends. Advance once per gesture. Joystick Down
  and Up provide the same navigation. A tap on a planet opens its signal details;
  A opens details for the currently selected planet. A short B press requests a
  rescan; holding B exits through the launcher.
- Make the touch target for even a small planet at least 28 pixels across.
  Resolve overlapping hit targets by choosing the closest visible planet to
  the tap. A tap must not also count as a swipe.
- The detail screen shows only measured or advertised information. For Wi-Fi,
  show SSID, BSSID suffix, RSSI, channel, and last-seen age. For BLE, show the
  advertised name when available, address suffix, RSSI, and last-seen age. Use
  `Hidden Wi-Fi network` or `Unnamed BLE device` when a name is unavailable.
  A starts body-shadow bearing for that signal; B returns to the sky.
- Keep a visible `Positions are visual` notice on the constellation screen.
  Do not display GPS position, physical distance, device movement, vendor
  links, or MAC-rotation claims unless those values have a real data source.

## Body-shadow bearing

On the bearing screen, hold the device in a consistent position against the
chest and turn slowly through one full circle. Plot the selected signal's RSSI
against the device's heading during that turn. If a clear attenuation dip is
observed at 210°, the **estimated** signal direction is the opposite heading:
`(210 + 180) mod 360 = 030°`. B returns to signal details; A restarts the
measurement. The screen should show progress and withhold the arrow until it
has enough angular coverage and a clear dip. Multipath and changing transmit
power can make the estimate unreliable, so do not label a single dip a fix.

The firmware exposes a BMI270 gyroscope and can read a BMM150 magnetometer
through the BMI270 auxiliary interface when the sensor is detected. Its current
app code does not implement a calibrated compass heading. Label angles
**relative to the start of the turn** until magnetic calibration, tilt
compensation, and hardware validation support a north-referenced result.

## Firmware fit

The app lives in `src/app/app_11/` and draws directly with LovyanGFX while
the launcher pauses LVGL. Native apps can read the FT6336 touch panel through
`_device->ctp.isTouched()` and `_device->ctp.getPos(x, y)`. Keep ranking, radius
and size mapping, selection, swipe decisions, angle binning, and opposite-dip
calculation in plain functions in the app model. Host tests should cover
strongest-first order, signal expiry, gesture boundaries, wraparound, and
`210° → 030°`.

Wi-Fi observations need an access-point identity (BSSID), RSSI, and channel;
the current channel-count summary alone cannot provide one planet per signal.
BLE observations already keep address, RSSI, and last-seen time. Preserve the
selected signal by identity when scans update the ranking, or choose the nearest
remaining rank if it disappears. Coordinate Wi-Fi scanning with the existing
`src/ui/ui_wifi_bridge.cpp` scan task before sharing its result buffer.

The current eight-second full-channel Wi-Fi scan cannot produce a useful RSSI
profile during one turn. Bearing mode needs repeated observations of the
selected access point on its channel; BLE mode needs repeated advertisements
from the selected address. Record RSSI with a heading and timestamp, then
smooth within angular bins. If a signal does not produce enough observations,
show an incomplete scan rather than an arrow.

The app registry and launcher menu both include the eleventh entry.

## Technical references

- [Bosch BMM150 datasheet](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmm150-ds001.pdf) describes magnetic heading use.
- [Borealis body-shadow direction-finding paper](https://www.cs.columbia.edu/~xia/publication/mobicom11_borealis/mobicom11_borealis.pdf) investigates the RSSI dip during a user's rotation.

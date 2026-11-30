# Use this project from another Mac

This fork contains the current source for the MeowKit's 12-app build, including
Constellation and IR TinyML Lab. Cloning the original `mingolucky` repository
would give you the upstream firmware without these local apps.

## 1. Get the source and tools

Install [Visual Studio Code](https://code.visualstudio.com/) and the
[PlatformIO IDE extension](https://docs.platformio.org/en/latest/integration/ide/vscode.html).
The extension includes PlatformIO Core. Clone this repository on the second Mac,
then open the directory containing `platformio.ini` in VS Code. Use the
PlatformIO terminal for the commands below, or install
[PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html)
for a normal Terminal.

```sh
git clone https://github.com/trent-alex/meowkit-s3-firmware.git
cd meowkit-s3-firmware
pio run -e esp32s3box
```

The first build downloads the ESP32 toolchain and framework. The project keeps
its private libraries under `lib/`; no submodules are needed. Asset paths are
generated relative to this project, so it can live anywhere on the Mac.

## 2. Connect and upload

Use a USB-C **data** cable directly to the Mac. Power on the MeowKit, close any
serial monitor, and check that macOS sees its USB serial port:

```sh
pio device list
pio run -e esp32s3box -t upload
```

The upload script recognizes the app's `303A:0002` USB interface and performs
the handoff to the ESP32-S3 ROM downloader (`303A:1001`). It writes the
bootloader, partition table, OTA selector, and app image. It does not request a
whole-chip erase. Files on the microSD card are separate from those images.

If the running firmware does not expose a serial port, follow the
[official Download Mode procedure](https://docs.meowkit.cc/firmware-update):
power off and disconnect USB; hold the recessed BOOT control through the rear
opening; hold Power for 1–2 seconds; release Power and BOOT; reconnect USB.
The screen stays off in Download Mode. Then rerun the upload command.

On this MeowKit, macOS detached the ROM USB port during PlatformIO's final reset
command after every written image had passed its flash hash check. The board
then restarted normally. If that happens again, check the `Hash of data
verified` lines and power-cycle the device before retrying a flash.

## 3. Confirm the build

Open **Apps** and scroll to the fourth row. You should see **Constellation** and
**IR TinyML Lab**. The lab's [guide](src/app/app_12/README.md) explains its
controls and why its simulated score is not a real-world accuracy claim.

For later updates, pull the fork, rebuild, and upload from this same directory:

```sh
git pull --ff-only
pio run -e esp32s3box -t upload
```

The stock browser firmware updater installs an official image and would replace
these custom apps. Use this project for custom firmware updates.

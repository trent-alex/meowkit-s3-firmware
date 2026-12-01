![The lime-green MeowKit mascot wired into a cyberpunk console and watching neon bit rain](assets/cyborg-meow-banner-v2.png)

# MeowKit Lab Firmware

A hands-on firmware workspace for learning embedded systems on the MeowKit-S3. It builds on the [official MeowKit-S3 firmware](https://github.com/mingolucky/meowkit-s3-firmware) and adds two native apps:

| App | What it explores |
| --- | --- |
| [Constellation](CONSTELLATION.md) | A sky display and sensor-based bearing experiment. |
| [IR TinyML Lab](src/app/app_12/README.md) | IR pulse timings, a 16-value input tensor, and an inspectable 16 → 8 → 3 neural network. |

The IR model is trained on **simulated** NEC-like, Sony-like, and unrelated pulse timings. Its live predictions are an experiment, not a validated remote decoder. The existing Infrared app remains the practical decoder for known protocols.

## Build and flash

The project targets a MeowKit-S3 with an ESP32-S3-WROOM-1-N16R8, 16 MB flash, and 8 MB PSRAM. Install [PlatformIO IDE](https://docs.platformio.org/en/latest/integration/ide/vscode.html) or [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html), then run from this directory:

```sh
pio run -e esp32s3box
pio run -e esp32s3box -t upload
```

The upload script detects the running firmware's USB serial port and switches it to the ESP32-S3 downloader. A USB **data** cable is required. For a new Mac, follow [Second Mac setup](SECOND_MAC_SETUP.md). Do not use the stock web updater for this custom build; it installs the official release instead.

## Project map

- `src/app/app_11/` — Constellation native app.
- `src/app/app_12/` — IR TinyML Lab and its inference functions.
- `tools/train_ir_lab.py` — reproducible, standard-library-only simulated-data training.
- `host_tests/` — direct tests for the plain calculation functions.
- `build_scripts/` — asset embedding and USB upload handoff.

## Credit

The base firmware and hardware integration are maintained by **Mingo and the MeowKit community**. Product documentation is at [docs.meowkit.cc](https://docs.meowkit.cc/). This repository records additional experiments on top of that source. Third-party components in `lib/` retain their own notices and terms.

# ZX Spectrum for Lilka

[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](./LICENSE)
[![Build Firmware](https://github.com/atomic14/esp32-zxspectrum/actions/workflows/build_firmware.yml/badge.svg)](https://github.com/atomic14/esp32-zxspectrum/actions/workflows/build_firmware.yml) [![Build Emscripten Apps](https://github.com/atomic14/esp32-zxspectrum/actions/workflows/build_emscripten.yml/badge.svg)](https://github.com/atomic14/esp32-zxspectrum/actions/workflows/build_emscripten.yml) [![Build Desktop App](https://github.com/atomic14/esp32-zxspectrum/actions/workflows/build_desktop.yml/badge.svg)](https://github.com/atomic14/esp32-zxspectrum/actions/workflows/build_desktop.yml)

This repository contains a ZX Spectrum emulator firmware configured for the [Lilka](https://lilka.dev/) handheld.

This is currently a work in progress and is under active development. So, I can't guarantee that the code will be stable.

## Building the firmware

You will need to install [Visual Studio Code](https://code.visualstudio.com/download) and [PlatformIO](https://platformio.org/install) to build the code.

The firmware lives in the `firmware` directory. Open this folder in [Visual Studio Code](https://code.visualstudio.com/download) and PlatformIO will take care of the rest.

The firmware build targets Lilka only. Its display, controls, I2S audio, shared-SPI SD card, and LittleFS storage are configured in [`firmware/platformio.ini`](firmware/platformio.ini).

## Input

Use Lilka's built-in controls and the emulator's virtual keyboard.

## SD Card/Flash Storage

For the separate native launch, place `lilka-zxspectrum.bin` at `/sd/lilka-zxspectrum/lilka-zxspectrum.bin` and `.z80` games in `/sd/lilka-zxspectrum/z80`. The firmware's **SD Card** menu browses that games folder. The [standalone Lua launcher](lilka/lilka-zxspectrum-launcher.lua) lists the `.z80` files and asks which to play; it records that selection, then boots the firmware without a ROM argument. The firmware consumes the one-shot selection and starts that snapshot. The `/sd/...` paths are Retro Launcher's mount paths; on the physical card, the matching folders are `lilka-zxspectrum/lilka-zxspectrum.bin` and `lilka-zxspectrum/z80/`. This firmware mounts that card internally at `/sdcard`. The firmware also provides LittleFS storage for settings and bundled files.

## Help Support Development

If you find this project useful and want to help support further development then please consider buying a board from my [Crowd Supply](https://www.crowdsupply.com/atomic14) page.

Or you can back me on [Patreon](https://www.patreon.com/atomic14).

# M5Stack Windows 11 Setup

This workspace is prepared for M5Stack development on Windows 11 with VS Code and PlatformIO.

## What is already ready

- VS Code is installed on this PC.
- The VS Code extension `platformio.platformio-ide` is installed.
- Python is available on this PC.

## Recommended workflow

Use `VS Code + PlatformIO` as the main environment.

- Better project management than Arduino IDE
- Easy library and board package handling
- Good fit for M5Stack Core series, Atom series, and Stamp series

## First start

1. Open this folder in VS Code.
2. Open the `M5Stack` folder.
3. Edit the active board in `platformio.ini`.
4. Connect the device with USB.
5. Build from the PlatformIO menu.
6. Upload after the correct COM port is detected.

## Board selection

Pick one environment in `platformio.ini` by changing `default_envs`.

- `m5stack-core2`
- `m5stack-gray`
- `m5stack-cores3`
- `m5stack-atom`
- `m5stack-atoms3`

If your device is different, use the PlatformIO board ID that matches your model.

For your current devices:

- `Core2`: use `default_envs = m5stack-core2`
- `GRAY`: use `default_envs = m5stack-gray`

Official references:

- M5Stack Arduino environment guide: <https://docs.m5stack.com/en/arduino/arduino_ide>
- PlatformIO Core2 board page: <https://docs.platformio.org/en/latest/boards/espressif32/m5stack-core2.html>
- PlatformIO GRAY board page: <https://docs.platformio.org/en/latest/boards/espressif32/m5stack-grey.html>
- PlatformIO CoreS3 board page: <https://docs.platformio.org/en/latest/boards/espressif32/m5stack-cores3.html>
- PlatformIO Atom board page: <https://docs.platformio.org/en/latest/boards/espressif32/m5stack-atom.html>

## USB driver note

M5Stack devices commonly use one of these USB serial chips.

- `CP210x`
- `CH9102`

If Windows does not show a COM port after connecting the device, install the matching driver for your model from the official M5Stack product page or the USB driver section on the product docs page.

## Git note

Git is available on this PC, so you can initialize and manage M5Stack projects with Git when you are ready.

## Next step

After the board is selected, build and upload the sample app in `src/main.cpp`.

## LAN API sample

This workspace now includes:

- a Core2 app that connects to Wi-Fi and calls a LAN HTTP API
- a Windows 11 PowerShell API server for local testing

Files:

- `src/network_config.h`
  Wi-Fi and API host settings
- `src/main.cpp`
  Wi-Fi connection and HTTP request flow
- `../LANWebApi/server.ps1`
  Local Windows API server

### Setup

1. Edit `src/network_config.h`
2. Set your Wi-Fi SSID and password
3. Set the Windows PC IP address in `kWifiApiHost`
4. Start the API server from the `LANWebApi` folder
5. Build and upload the Core2 app

### Behavior

- startup: connect to Wi-Fi and fetch `GET /api/status`
- `BtnA`: fetch again manually
- every 10 seconds: auto-fetch

## Project structure

The app is split so feature logic is easier to review on a PC before writing device-specific drawing code.

- `src/app_types.h`
  Shared data structures for playback state and screen model
- `src/app_logic.h`
- `src/app_logic.cpp`
  Feature logic and screen model generation
- `src/display_renderer.h`
- `src/display_renderer.cpp`
  M5Stack-only rendering code
- `src/main.cpp`
  Hardware event loop and hardware wiring

## How to extend safely

When adding a feature:

1. Put state and behavior changes in `app_logic.cpp`
2. Put only display drawing in `display_renderer.cpp`
3. Keep `main.cpp` limited to hardware input, timing, and output wiring

This makes it easier to:

- reason about behavior without touching hardware code
- reuse the same screen model for future desktop preview tools
- ask for targeted changes without rewriting the whole app

## Prompt guide

Use `M5Stack/PROMPT_TEMPLATE.md` when requesting new features.

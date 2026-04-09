# M5Stack LAN Sensor Dashboard

M5Stack `Core2` and `GRAY` firmware plus a Windows-hosted WebSocket dashboard.

## Repository layout

- `M5Stack/`
  - PlatformIO firmware for `Core2` and `GRAY`
- `LANWebApi/`
  - Node.js WebSocket server and browser dashboard

## Features

- Real-time sensor streaming over LAN
- Dashboard tabs for `Core2` and `GRAY`
- IMU visualization with 3D orientation view
- Device-specific sensor handling
  - `Core2`: touch, microphone
  - `GRAY`: magnetometer

## Setup

1. Install `VS Code` and `PlatformIO`
2. Install `Node.js`
3. In `M5Stack/src/`, copy `network_config.example.h` to `network_config.h`
4. Edit Wi-Fi and server IP in `network_config.h`
5. In `LANWebApi/`, run `npm install`
6. Start the dashboard server with `npm start`
7. Build and upload firmware from `M5Stack/`

## Notes

- `network_config.h` is intentionally ignored from Git because it contains local Wi-Fi credentials.
- `LANWebApi/node_modules/` and `M5Stack/.pio/` are not tracked.


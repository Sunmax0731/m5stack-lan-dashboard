# LAN Web API

Simple Windows 11 WebSocket server for M5Stack Core2 IMU streaming and a browser dashboard.

## Start

```powershell
npm install
npm start
```

Default port is `8080`.

Dashboard:

- `GET /`

## API endpoints

- `GET /api/status`
- `GET /api/health`
- `GET /api/metrics`
- `GET /api/imu/latest`
- `WS /ws`

Example response:

```json
{"ok":true,"counter":1,"message":"hello from windows api","deviceTime":"2026-03-29 18:00:00"}
```

Metrics example:

```json
{"ok":true,"totalRequests":5,"statusRequests":2,"startedAt":"2026-03-29 18:00:00","lastAccessAt":"2026-03-29 18:05:10","lastClientIp":"192.168.0.55"}
```

## Dashboard features

- API health status
- total request count
- last access timestamp
- last client IP
- button to manually call `/api/status`
- live IMU values from Core2
- 3D orientation block driven by IMU data
- low-latency WebSocket streaming

## Use from Core2

Edit `M5Stack/src/network_config.h`:

- `kWifiSsid`
- `kWifiPassword`
- `kWifiApiHost`
- `kWifiApiPort`

Set `kWifiApiHost` to the IP address of the Windows PC running this API.

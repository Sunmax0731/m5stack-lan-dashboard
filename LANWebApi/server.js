const fs = require("fs");
const http = require("http");
const path = require("path");
const { WebSocketServer } = require("ws");

const port = Number(process.env.PORT || 8080);
const dashboardHtml = fs.readFileSync(
  path.join(__dirname, "dashboard.html"),
  "utf8"
);

function makeEmptyImuState(device = "-") {
  return {
    ok: false,
    device,
    calibrated: false,
    features: { touch: false, mic: false, mag: false },
    accel: { x: 0, y: 0, z: 0 },
    gyro: { x: 0, y: 0, z: 0 },
    mag: { x: 0, y: 0, z: 0, available: false },
    battery: { level: -1, voltageMv: -1, charging: false, status: "unknown" },
    touch: { available: false, pressed: false, count: 0, x: -1, y: -1, gesture: "idle" },
    buttons: { aCount: 0, bCount: 0, cCount: 0, pwrCount: 0, lastEvent: "none" },
    mic: { available: false, level: 0, peak: 0, enabled: false },
    updatedAt: "-",
    lastClientIp: "-"
  };
}

function normalizeDeviceKey(deviceName) {
  const name = String(deviceName || "").toLowerCase();
  if (name.includes("gray") || name.includes("grey")) return "gray";
  if (name.includes("core2")) return "core2";
  return "other";
}

const state = {
  startedAt: new Date().toISOString(),
  totalRequests: 0,
  statusRequests: 0,
  lastAccessAt: null,
  lastClientIp: "-",
  latestImu: makeEmptyImuState(),
  devices: {
    core2: makeEmptyImuState("M5Stack Core2"),
    gray: makeEmptyImuState("M5Stack Gray")
  }
};

function json(res, statusCode, payload) {
  const body = JSON.stringify(payload);
  res.writeHead(statusCode, {
    "Content-Type": "application/json; charset=utf-8",
    "Cache-Control": "no-store",
    "Content-Length": Buffer.byteLength(body)
  });
  res.end(body);
}

function html(res, body) {
  res.writeHead(200, {
    "Content-Type": "text/html; charset=utf-8",
    "Cache-Control": "no-store",
    "Content-Length": Buffer.byteLength(body)
  });
  res.end(body);
}

function touchRequest(req) {
  state.totalRequests += 1;
  state.lastAccessAt = new Date().toISOString();
  state.lastClientIp = req.socket.remoteAddress || "-";
}

const server = http.createServer((req, res) => {
  touchRequest(req);

  if (req.method === "GET" && req.url === "/") {
    html(res, dashboardHtml);
    return;
  }

  if (req.method === "GET" && req.url === "/api/health") {
    json(res, 200, {
      ok: true,
      status: "running",
      startedAt: state.startedAt
    });
    return;
  }

  if (req.method === "GET" && req.url === "/api/metrics") {
    json(res, 200, {
      ok: true,
      totalRequests: state.totalRequests,
      statusRequests: state.statusRequests,
      startedAt: state.startedAt,
      lastAccessAt: state.lastAccessAt,
      lastClientIp: state.lastClientIp
    });
    return;
  }

  if (req.method === "GET" && req.url === "/api/status") {
    state.statusRequests += 1;
    json(res, 200, {
      ok: true,
      counter: state.statusRequests,
      message: "hello from websocket api",
      deviceTime: new Date().toISOString(),
      lastClientIp: state.lastClientIp
    });
    return;
  }

  if (req.method === "GET" && req.url === "/api/imu/latest") {
    json(res, 200, state.latestImu);
    return;
  }

  if (req.method === "GET" && req.url === "/api/imu/devices") {
    json(res, 200, {
      ok: true,
      devices: state.devices,
      latest: state.latestImu
    });
    return;
  }

  json(res, 404, { ok: false, error: "not found" });
});

const wss = new WebSocketServer({ server, path: "/ws" });

function broadcast(payload) {
  const message = JSON.stringify(payload);
  for (const client of wss.clients) {
    if (client.readyState === 1) {
      client.send(message);
    }
  }
}

wss.on("connection", (socket, req) => {
  const ip = req.socket.remoteAddress || "-";
  socket.send(
    JSON.stringify({
      type: "snapshot",
      metrics: {
        ok: true,
        totalRequests: state.totalRequests,
        statusRequests: state.statusRequests,
        startedAt: state.startedAt,
        lastAccessAt: state.lastAccessAt,
        lastClientIp: state.lastClientIp
      },
      imu: state.latestImu,
      devices: state.devices
    })
  );

  socket.on("message", (raw) => {
    let incoming;
    try {
      incoming = JSON.parse(String(raw));
    } catch {
      socket.send(JSON.stringify({ type: "error", error: "invalid json" }));
      return;
    }

    if (incoming?.type === "imu") {
      const nextImu = {
        ok: true,
        device: incoming.device || "M5Stack Core2",
        calibrated: Boolean(incoming.calibrated),
        features: {
          touch: Boolean(incoming.features?.touch),
          mic: Boolean(incoming.features?.mic),
          mag: Boolean(incoming.features?.mag)
        },
        accel: {
          x: Number(incoming.accel?.x || 0),
          y: Number(incoming.accel?.y || 0),
          z: Number(incoming.accel?.z || 0)
        },
        gyro: {
          x: Number(incoming.gyro?.x || 0),
          y: Number(incoming.gyro?.y || 0),
          z: Number(incoming.gyro?.z || 0)
        },
        mag: {
          x: Number(incoming.mag?.x || 0),
          y: Number(incoming.mag?.y || 0),
          z: Number(incoming.mag?.z || 0),
          available: Boolean(incoming.mag?.available)
        },
        battery: {
          level: Number(incoming.battery?.level ?? -1),
          voltageMv: Number(incoming.battery?.voltageMv ?? -1),
          charging: Boolean(incoming.battery?.charging),
          status: incoming.battery?.status || "unknown"
        },
        touch: {
          available: Boolean(incoming.touch?.available),
          pressed: Boolean(incoming.touch?.pressed),
          count: Number(incoming.touch?.count ?? 0),
          x: Number(incoming.touch?.x ?? -1),
          y: Number(incoming.touch?.y ?? -1),
          gesture: incoming.touch?.gesture || "idle"
        },
        buttons: {
          aCount: Number(incoming.buttons?.aCount ?? 0),
          bCount: Number(incoming.buttons?.bCount ?? 0),
          cCount: Number(incoming.buttons?.cCount ?? 0),
          pwrCount: Number(incoming.buttons?.pwrCount ?? 0),
          lastEvent: incoming.buttons?.lastEvent || "none"
        },
        mic: {
          available: Boolean(incoming.mic?.available),
          level: Number(incoming.mic?.level ?? 0),
          peak: Number(incoming.mic?.peak ?? 0),
          enabled: Boolean(incoming.mic?.enabled)
        },
        updatedAt: new Date().toISOString(),
        lastClientIp: ip
      };
      const deviceKey = normalizeDeviceKey(nextImu.device);
      state.latestImu = nextImu;
      if (deviceKey === "core2" || deviceKey === "gray") {
        state.devices[deviceKey] = nextImu;
      }

      broadcast({
        type: "imu",
        imu: state.latestImu,
        devices: state.devices,
        metrics: {
          ok: true,
          totalRequests: state.totalRequests,
          statusRequests: state.statusRequests,
          startedAt: state.startedAt,
          lastAccessAt: state.lastAccessAt,
          lastClientIp: state.lastClientIp
        }
      });
      return;
    }

    if (incoming?.type === "request-status") {
      state.statusRequests += 1;
      const payload = {
        type: "status",
        status: {
          ok: true,
          counter: state.statusRequests,
          message: "hello from websocket api",
          deviceTime: new Date().toISOString(),
          lastClientIp: state.lastClientIp
        }
      };
      socket.send(JSON.stringify(payload));
      return;
    }

    if (incoming?.type === "request-metrics") {
      socket.send(
        JSON.stringify({
          type: "metrics",
          metrics: {
            ok: true,
            totalRequests: state.totalRequests,
            statusRequests: state.statusRequests,
            startedAt: state.startedAt,
            lastAccessAt: state.lastAccessAt,
            lastClientIp: state.lastClientIp
          }
        })
      );
    }
  });
});

server.listen(port, "0.0.0.0", () => {
  console.log(`LAN WebSocket server listening on http://localhost:${port}/`);
  console.log(`WebSocket endpoint: ws://localhost:${port}/ws`);
});

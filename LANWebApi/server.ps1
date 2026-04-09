param(
  [int]$Port = 8080
)

$listener = [System.Net.Sockets.TcpListener]::new([System.Net.IPAddress]::Any, $Port)
$statusCounter = 0
$totalRequests = 0
$startedAt = Get-Date
$lastAccessAt = $null
$lastClientIp = "-"
$latestImu = @{
  ok = $false
  device = "-"
  calibrated = $false
  accel = @{ x = 0; y = 0; z = 0 }
  gyro = @{ x = 0; y = 0; z = 0 }
  updatedAt = "-"
} | ConvertTo-Json | ConvertFrom-Json

function Write-Response {
  param(
    [System.Net.Sockets.NetworkStream]$Stream,
    [int]$StatusCode,
    [string]$ReasonPhrase,
    [string]$ContentType,
    [string]$Body
  )

  $bodyBytes = [System.Text.Encoding]::UTF8.GetBytes($Body)
  $header = @(
    "HTTP/1.1 $StatusCode $ReasonPhrase",
    "Content-Type: $ContentType; charset=utf-8",
    "Content-Length: $($bodyBytes.Length)",
    "Cache-Control: no-store",
    "Connection: close",
    ""
    ""
  ) -join "`r`n"

  $headerBytes = [System.Text.Encoding]::ASCII.GetBytes($header)
  $Stream.Write($headerBytes, 0, $headerBytes.Length)
  $Stream.Write($bodyBytes, 0, $bodyBytes.Length)
}

function Get-Timestamp {
  param([datetime]$Value)
  if ($null -eq $Value) { return "-" }
  return $Value.ToString("yyyy-MM-dd HH:mm:ss")
}

function Read-RequestBody {
  param(
    [System.IO.StreamReader]$Reader,
    [int]$ContentLength
  )

  if ($ContentLength -le 0) {
    return ""
  }

  $buffer = New-Object char[] $ContentLength
  $offset = 0
  while ($offset -lt $ContentLength) {
    $read = $Reader.Read($buffer, $offset, $ContentLength - $offset)
    if ($read -le 0) { break }
    $offset += $read
  }
  if ($offset -le 0) {
    return ""
  }
  return -join $buffer[0..($offset - 1)]
}

function Get-DashboardHtml {
@'
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>IMU Live Dashboard</title>
  <style>
    :root {
      --panel: #fffdf7;
      --ink: #1c2b2d;
      --accent: #0f766e;
      --accent-2: #d97706;
      --line: #d9d1bf;
      --bg: #efe9db;
    }
    body {
      margin: 0;
      font-family: "Segoe UI", sans-serif;
      background: radial-gradient(circle at top left, #f9f4e9, #e7efe8 45%, #edf0f4);
      color: var(--ink);
    }
    .wrap {
      max-width: 1180px;
      margin: 0 auto;
      padding: 28px 20px 40px;
    }
    h1 {
      margin: 0 0 6px;
      font-size: 34px;
    }
    p {
      margin: 0 0 18px;
    }
    .grid {
      display: grid;
      grid-template-columns: 1.2fr 1fr;
      gap: 18px;
    }
    .stack {
      display: grid;
      gap: 16px;
    }
    .card {
      background: var(--panel);
      border: 1px solid var(--line);
      border-radius: 20px;
      padding: 18px;
      box-shadow: 0 12px 32px rgba(28, 43, 45, 0.08);
    }
    .mini-grid {
      display: grid;
      grid-template-columns: repeat(2, minmax(180px, 1fr));
      gap: 14px;
    }
    .label {
      font-size: 12px;
      letter-spacing: 0.04em;
      opacity: 0.68;
      margin-bottom: 6px;
      text-transform: uppercase;
    }
    .value {
      font-size: 24px;
      font-weight: 700;
    }
    .row {
      display: flex;
      gap: 12px;
      flex-wrap: wrap;
      margin-bottom: 18px;
    }
    button {
      border: 0;
      border-radius: 999px;
      padding: 12px 18px;
      background: var(--accent);
      color: white;
      font-weight: 600;
      cursor: pointer;
    }
    button.secondary {
      background: var(--accent-2);
    }
    pre {
      margin: 0;
      white-space: pre-wrap;
      word-break: break-word;
      font-size: 14px;
    }
    .scene {
      perspective: 900px;
      min-height: 360px;
      display: grid;
      place-items: center;
      background:
        radial-gradient(circle at center, rgba(15, 118, 110, 0.08), transparent 48%),
        linear-gradient(180deg, #fbfaf5, #eef3f0);
      border-radius: 18px;
      overflow: hidden;
    }
    .cube {
      position: relative;
      width: 130px;
      height: 130px;
      transform-style: preserve-3d;
      transition: transform 0.04s linear;
    }
    .face {
      position: absolute;
      inset: 0;
      border: 2px solid rgba(28, 43, 45, 0.28);
      display: grid;
      place-items: center;
      font-weight: 700;
      color: #113134;
      background: rgba(255,255,255,0.84);
      backdrop-filter: blur(4px);
    }
    .front  { transform: translateZ(65px); background: rgba(15, 118, 110, 0.28); }
    .back   { transform: rotateY(180deg) translateZ(65px); }
    .right  { transform: rotateY(90deg) translateZ(65px); }
    .left   { transform: rotateY(-90deg) translateZ(65px); }
    .top    { transform: rotateX(90deg) translateZ(65px); background: rgba(217, 119, 6, 0.22); }
    .bottom { transform: rotateX(-90deg) translateZ(65px); }
    @media (max-width: 920px) {
      .grid {
        grid-template-columns: 1fr;
      }
    }
  </style>
</head>
<body>
  <div class="wrap">
    <h1>Core2 IMU Live Dashboard</h1>
    <p>Live values arrive from M5Stack Core2 over LAN. The 3D block shows approximate pitch and roll from calibrated acceleration.</p>

    <div class="row">
      <button id="refreshMetrics">Refresh server status</button>
      <button id="requestStatus" class="secondary">Run /api/status</button>
    </div>

    <div class="grid">
      <div class="stack">
        <div class="card scene">
          <div class="cube" id="cube">
            <div class="face front">TOP</div>
            <div class="face back">BACK</div>
            <div class="face right">R</div>
            <div class="face left">L</div>
            <div class="face top">UP</div>
            <div class="face bottom">DOWN</div>
          </div>
        </div>

        <div class="card mini-grid">
          <div>
            <div class="label">Accel X</div>
            <div class="value" id="accX">0.00</div>
          </div>
          <div>
            <div class="label">Accel Y</div>
            <div class="value" id="accY">0.00</div>
          </div>
          <div>
            <div class="label">Accel Z</div>
            <div class="value" id="accZ">0.00</div>
          </div>
          <div>
            <div class="label">Calibrated</div>
            <div class="value" id="calibratedValue">false</div>
          </div>
          <div>
            <div class="label">Gyro X</div>
            <div class="value" id="gyroX">0.00</div>
          </div>
          <div>
            <div class="label">Gyro Y</div>
            <div class="value" id="gyroY">0.00</div>
          </div>
          <div>
            <div class="label">Gyro Z</div>
            <div class="value" id="gyroZ">0.00</div>
          </div>
          <div>
            <div class="label">Updated</div>
            <div class="value" id="imuUpdatedAt" style="font-size:18px;">-</div>
          </div>
        </div>

        <div class="card">
          <div class="label">Latest IMU JSON</div>
          <pre id="imuJson">loading...</pre>
        </div>
      </div>

      <div class="stack">
        <div class="card mini-grid">
          <div>
            <div class="label">API health</div>
            <div class="value" id="healthValue">-</div>
          </div>
          <div>
            <div class="label">Total requests</div>
            <div class="value" id="totalRequestsValue">-</div>
          </div>
          <div>
            <div class="label">Last access time</div>
            <div class="value" id="lastAccessValue" style="font-size:18px;">-</div>
          </div>
          <div>
            <div class="label">Last client IP</div>
            <div class="value" id="lastClientValue" style="font-size:18px;">-</div>
          </div>
        </div>

        <div class="card">
          <div class="label">Metrics JSON</div>
          <pre id="metricsJson">loading...</pre>
        </div>

        <div class="card">
          <div class="label">Manual request result</div>
          <pre id="statusJson">not requested yet</pre>
        </div>
      </div>
    </div>
  </div>

  <script>
    const orientationState = {
      pitch: 0,
      roll: 0,
      yaw: 0
    };

    function setText(id, value) {
      document.getElementById(id).textContent = value;
    }

    function clamp(value, min, max) {
      return Math.max(min, Math.min(max, value));
    }

    function applyDeadzone(value, threshold) {
      return Math.abs(value) < threshold ? 0 : value;
    }

    function updateCube(imu) {
      const ax = applyDeadzone(imu.accel?.x ?? 0, 0.03);
      const ay = applyDeadzone(imu.accel?.y ?? 0, 0.03);
      const az = (imu.accel?.z ?? 1.0);
      const pitchTarget = Math.atan2(ax, Math.sqrt((ay * ay) + (az * az))) * 180 / Math.PI;
      const rollTarget = Math.atan2(ay, az) * 180 / Math.PI;

      // Gyro drift accumulates easily, so keep yaw heavily damped near zero.
      const gyroZ = applyDeadzone(imu.gyro?.z ?? 0, 3.0);
      const yawTarget = clamp(gyroZ * 0.15, -12, 12);

      orientationState.pitch = (orientationState.pitch * 0.82) + (pitchTarget * 0.18);
      orientationState.roll = (orientationState.roll * 0.82) + (rollTarget * 0.18);
      orientationState.yaw = (orientationState.yaw * 0.9) + (yawTarget * 0.1);

      document.getElementById('cube').style.transform =
        `rotateX(${-orientationState.pitch}deg) rotateY(${orientationState.yaw}deg) rotateZ(${orientationState.roll}deg)`;
    }

    async function fetchJson(url) {
      try {
        const res = await fetch(url, { cache: 'no-store' });
        if (!res.ok) {
          return { ok: false, error: `HTTP ${res.status} ${url}` };
        }
        const data = await res.json();
        return { ok: true, data };
      } catch (error) {
        return { ok: false, error: String(error) };
      }
    }

    async function refreshDashboard() {
      const [healthRes, metricsRes, imuRes] = await Promise.all([
        fetchJson('/api/health'),
        fetchJson('/api/metrics'),
        fetchJson('/api/imu/latest')
      ]);

      if (healthRes.ok) {
        setText('healthValue', healthRes.data.ok ? 'RUNNING' : 'DOWN');
      } else {
        setText('healthValue', 'ERROR');
      }

      if (metricsRes.ok) {
        const metrics = metricsRes.data;
        setText('totalRequestsValue', metrics.totalRequests);
        setText('lastAccessValue', metrics.lastAccessAt);
        setText('lastClientValue', metrics.lastClientIp);
        document.getElementById('metricsJson').textContent = JSON.stringify(metrics, null, 2);
      } else {
        document.getElementById('metricsJson').textContent = metricsRes.error;
      }

      if (imuRes.ok) {
        const imu = imuRes.data;
        setText('accX', (imu.accel?.x ?? 0).toFixed(2));
        setText('accY', (imu.accel?.y ?? 0).toFixed(2));
        setText('accZ', (imu.accel?.z ?? 0).toFixed(2));
        setText('gyroX', (imu.gyro?.x ?? 0).toFixed(2));
        setText('gyroY', (imu.gyro?.y ?? 0).toFixed(2));
        setText('gyroZ', (imu.gyro?.z ?? 0).toFixed(2));
        setText('calibratedValue', String(imu.calibrated ?? false));
        setText('imuUpdatedAt', imu.updatedAt ?? '-');
        document.getElementById('imuJson').textContent = JSON.stringify(imu, null, 2);
        updateCube(imu);
      } else {
        document.getElementById('imuJson').textContent = imuRes.error;
      }
    }

    async function runManualRequest() {
      const result = await fetchJson('/api/status');
      document.getElementById('statusJson').textContent = result.ok
        ? JSON.stringify(result.data, null, 2)
        : result.error;
      await refreshDashboard();
    }

    document.getElementById('refreshMetrics').addEventListener('click', refreshDashboard);
    document.getElementById('requestStatus').addEventListener('click', runManualRequest);
    refreshDashboard();
    setInterval(refreshDashboard, 100);
  </script>
</body>
</html>
'@
}

$listener.Start()
Write-Host "LAN Web API listening on port $Port"
Write-Host "Dashboard: http://localhost:$Port/"
Write-Host "GET /api/status"
Write-Host "GET /api/health"
Write-Host "GET /api/metrics"
Write-Host "GET /api/imu/latest"
Write-Host "POST /api/imu"
Write-Host "Press Ctrl+C to stop."

try {
  while ($true) {
    $client = $listener.AcceptTcpClient()
    $reader = $null
    $stream = $null
    try {
      $client.ReceiveTimeout = 500
      $client.SendTimeout = 1000
      $stream = $client.GetStream()
      $reader = New-Object System.IO.StreamReader($stream, [System.Text.Encoding]::ASCII, $false, 1024, $true)

      try {
        $requestLine = $reader.ReadLine()
      }
      catch [System.IO.IOException] {
        continue
      }

      if ([string]::IsNullOrWhiteSpace($requestLine)) {
        continue
      }

      $headers = @{}
      while ($true) {
        $line = $reader.ReadLine()
        if ([string]::IsNullOrEmpty($line)) {
          break
        }
        $pair = $line.Split(':', 2)
        if ($pair.Length -eq 2) {
          $headers[$pair[0].Trim().ToLowerInvariant()] = $pair[1].Trim()
        }
      }

      $parts = $requestLine.Split(' ')
      $method = if ($parts.Length -ge 1) { $parts[0] } else { "" }
      $path = if ($parts.Length -ge 2) { $parts[1] } else { "" }
      $remoteIp = $client.Client.RemoteEndPoint.Address.ToString()

      $contentLength = 0
      if ($headers.ContainsKey("content-length")) {
        [void][int]::TryParse($headers["content-length"], [ref]$contentLength)
      }
      $requestBody = Read-RequestBody -Reader $reader -ContentLength $contentLength

      $totalRequests += 1
      $lastAccessAt = Get-Date
      $lastClientIp = $remoteIp

      if ($method -eq "GET" -and $path -eq "/") {
        Write-Response -Stream $stream -StatusCode 200 -ReasonPhrase "OK" -ContentType "text/html" -Body (Get-DashboardHtml)
        continue
      }

      if ($method -eq "GET" -and $path -eq "/api/status") {
        $statusCounter += 1
        $payload = @{
          ok = $true
          counter = $statusCounter
          message = "hello from windows api"
          deviceTime = (Get-Date).ToString("yyyy-MM-dd HH:mm:ss")
          lastClientIp = $lastClientIp
        } | ConvertTo-Json -Compress

        Write-Response -Stream $stream -StatusCode 200 -ReasonPhrase "OK" -ContentType "application/json" -Body $payload
        continue
      }

      if ($method -eq "GET" -and $path -eq "/api/health") {
        $payload = @{
          ok = $true
          status = "running"
          startedAt = (Get-Timestamp $startedAt)
        } | ConvertTo-Json -Compress

        Write-Response -Stream $stream -StatusCode 200 -ReasonPhrase "OK" -ContentType "application/json" -Body $payload
        continue
      }

      if ($method -eq "GET" -and $path -eq "/api/metrics") {
        $payload = @{
          ok = $true
          totalRequests = $totalRequests
          statusRequests = $statusCounter
          startedAt = (Get-Timestamp $startedAt)
          lastAccessAt = (Get-Timestamp $lastAccessAt)
          lastClientIp = $lastClientIp
        } | ConvertTo-Json -Compress

        Write-Response -Stream $stream -StatusCode 200 -ReasonPhrase "OK" -ContentType "application/json" -Body $payload
        continue
      }

      if ($method -eq "GET" -and $path -eq "/api/imu/latest") {
        $payload = $latestImu | ConvertTo-Json -Compress -Depth 5
        Write-Response -Stream $stream -StatusCode 200 -ReasonPhrase "OK" -ContentType "application/json" -Body $payload
        continue
      }

      if ($method -eq "POST" -and $path -eq "/api/imu") {
        try {
          $incoming = $requestBody | ConvertFrom-Json
          $latestImu = [PSCustomObject]@{
            ok = $true
            device = $incoming.device
            calibrated = [bool]$incoming.calibrated
            accel = [PSCustomObject]@{
              x = [double]$incoming.accel.x
              y = [double]$incoming.accel.y
              z = [double]$incoming.accel.z
            }
            gyro = [PSCustomObject]@{
              x = [double]$incoming.gyro.x
              y = [double]$incoming.gyro.y
              z = [double]$incoming.gyro.z
            }
            updatedAt = (Get-Timestamp (Get-Date))
            lastClientIp = $lastClientIp
          }
          Write-Response -Stream $stream -StatusCode 200 -ReasonPhrase "OK" -ContentType "application/json" -Body '{"ok":true}'
        }
        catch {
          Write-Response -Stream $stream -StatusCode 400 -ReasonPhrase "Bad Request" -ContentType "application/json" -Body '{"ok":false,"error":"invalid json"}'
        }
        continue
      }

      Write-Response -Stream $stream -StatusCode 404 -ReasonPhrase "Not Found" -ContentType "application/json" -Body '{"ok":false,"error":"not found"}'
    }
    finally {
      if ($reader) {
        $reader.Dispose()
      }
      if ($stream) {
        $stream.Dispose()
      }
      $client.Dispose()
    }
  }
}
finally {
  $listener.Stop()
}

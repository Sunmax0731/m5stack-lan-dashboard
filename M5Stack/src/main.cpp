#include <math.h>

#include <HTTPClient.h>
#include <M5Unified.h>
#include <WiFi.h>

#include <ArduinoJson.h>
#include <WebSocketsClient.h>

#include "app_logic.h"
#include "display_renderer.h"
#include "network_config.h"

namespace {

#ifndef APP_DEVICE_KIND
#define APP_DEVICE_KIND 0
#endif

#ifndef APP_HAS_TOUCH
#define APP_HAS_TOUCH 0
#endif

#ifndef APP_HAS_MIC
#define APP_HAS_MIC 0
#endif

#ifndef APP_HAS_MAG
#define APP_HAS_MAG 0
#endif

RuntimeState runtime_state = AppLogic::makeInitialState();
uint32_t lastDrawAtMs = 0;
uint32_t lastWifiRetryAtMs = 0;
constexpr uint32_t kDrawIntervalMs = 80;
constexpr uint32_t kWsSendIntervalMs = 20;
constexpr uint32_t kWifiRetryIntervalMs = 5000;
constexpr uint32_t kMicSampleIntervalMs = 80;
constexpr int kCalibrationSamples = 32;
constexpr float kAccelDeadzone = 0.015f;
constexpr float kGyroDeadzone = 0.8f;
bool wifiSoundPlayed = false;
WebSocketsClient webSocket;
uint32_t lastWsSendAtMs = 0;
uint32_t lastMicSampleAtMs = 0;
bool wsConnected = false;

struct BatteryState {
  int32_t level = -1;
  int16_t voltage_mv = -1;
  bool charging = false;
};

struct TouchState {
  bool available = APP_HAS_TOUCH;
  bool pressed = false;
  uint8_t count = 0;
  int16_t x = -1;
  int16_t y = -1;
  String gesture = "idle";
};

struct ButtonState {
  uint32_t a_count = 0;
  uint32_t b_count = 0;
  uint32_t c_count = 0;
  uint32_t pwr_count = 0;
  String last_event = "none";
};

struct MicState {
  bool available = APP_HAS_MIC;
  float level = 0.0f;
  float peak = 0.0f;
  bool enabled = false;
};

struct MagState {
  bool available = APP_HAS_MAG;
  Vec3 raw = {0.0f, 0.0f, 0.0f};
};

BatteryState battery_state;
TouchState touch_state;
ButtonState button_state;
MicState mic_state;
MagState mag_state;

const char* getDeviceLabel() {
#if APP_DEVICE_KIND == 1
  return "M5Stack Core2";
#elif APP_DEVICE_KIND == 2
  return "M5Stack Gray";
#else
  return "M5Stack";
#endif
}

Vec3 subtractVec3(const Vec3& value, const Vec3& offset) {
  return {value.x - offset.x, value.y - offset.y, value.z - offset.z};
}

float applyDeadzone(float value, float threshold) {
  return (fabsf(value) < threshold) ? 0.0f : value;
}

Vec3 applyDeadzone(const Vec3& value, float threshold) {
  return {applyDeadzone(value.x, threshold), applyDeadzone(value.y, threshold),
          applyDeadzone(value.z, threshold)};
}

const char* chargingToString(m5::Power_Class::is_charging_t value) {
  switch (value) {
    case m5::Power_Class::is_charging:
      return "charging";
    case m5::Power_Class::is_discharging:
      return "discharging";
    default:
      return "unknown";
  }
}

const char* touchStateToString(const m5::Touch_Class::touch_detail_t& detail) {
  if (detail.wasPressed()) {
    return "touch_begin";
  }
  if (detail.wasReleased()) {
    return "touch_end";
  }
  if (detail.wasHold()) {
    return "hold_begin";
  }
  if (detail.isHolding()) {
    return "hold";
  }
  if (detail.wasDragStart()) {
    return "drag_begin";
  }
  if (detail.isDragging()) {
    return "drag";
  }
  if (detail.wasFlickStart()) {
    return "flick_begin";
  }
  if (detail.isFlicking()) {
    return "flick";
  }
  if (detail.wasFlicked()) {
    return "flick_end";
  }
  if (detail.wasClicked()) {
    return "touch_click";
  }
  return detail.isPressed() ? "touch" : "idle";
}

void noteButtonEvent(const char* name, uint32_t* counter) {
  *counter += 1;
  button_state.last_event = name;
}

void updateAuxState() {
  battery_state.level = M5.Power.getBatteryLevel();
  battery_state.voltage_mv = M5.Power.getBatteryVoltage();
  battery_state.charging =
      M5.Power.isCharging() == m5::Power_Class::is_charging;

  touch_state.available = APP_HAS_TOUCH && M5.Touch.isEnabled();
  if (!touch_state.available) {
    touch_state.pressed = false;
    touch_state.count = 0;
    touch_state.x = -1;
    touch_state.y = -1;
    touch_state.gesture = "idle";
    return;
  }

  touch_state.count = M5.Touch.getCount();
  if (touch_state.count > 0) {
    const auto detail = M5.Touch.getDetail();
    touch_state.pressed = detail.isPressed();
    touch_state.x = detail.x;
    touch_state.y = detail.y;
    touch_state.gesture = touchStateToString(detail);
  } else {
    touch_state.pressed = false;
    touch_state.x = -1;
    touch_state.y = -1;
    touch_state.gesture = "idle";
  }
}

void updateMicState() {
  mic_state.available = APP_HAS_MIC && M5.Mic.isEnabled();
  if (!mic_state.available || !mic_state.enabled) {
    mic_state.level = 0.0f;
    mic_state.peak = 0.0f;
    return;
  }
  if (millis() - lastMicSampleAtMs < kMicSampleIntervalMs) {
    return;
  }
  lastMicSampleAtMs = millis();

  static int16_t samples[128];
  if (!M5.Mic.record(samples, 128, 16000, false)) {
    return;
  }

  uint32_t sum = 0;
  int16_t peak = 0;
  for (const int16_t sample : samples) {
    int32_t absValue = abs(sample);
    sum += absValue;
    if (absValue > peak) {
      peak = static_cast<int16_t>(absValue);
    }
  }

  constexpr float kSampleMax = 32768.0f;
  const float avg = static_cast<float>(sum) / 128.0f;
  const float level = avg / kSampleMax;
  const float peakLevel = static_cast<float>(peak) / kSampleMax;
  mic_state.level = (mic_state.level * 0.65f) + (level * 0.35f);
  mic_state.peak = peakLevel;
}

void redraw() {
  DisplayRenderer::drawScreen(AppLogic::buildScreenModel(runtime_state));
}

template <typename Func>
void withSpeaker(Func func) {
  const bool micWasEnabled = mic_state.enabled && M5.Mic.isEnabled();
  if (micWasEnabled) {
    while (M5.Mic.isRecording()) {
      delay(1);
    }
    M5.Mic.end();
    mic_state.enabled = false;
  }

  M5.Speaker.begin();
  func();

  if (micWasEnabled) {
    M5.Speaker.end();
    M5.Mic.begin();
    mic_state.enabled = true;
  }
}

void playWifiConnectedSound() {
  withSpeaker([]() {
    M5.Speaker.tone(784, 50);
    delay(65);
    M5.Speaker.tone(988, 50);
    delay(65);
    M5.Speaker.tone(1319, 90);
  });
}

void playCalibrationStartSound() {
  withSpeaker([]() {
    M5.Speaker.tone(392, 45);
    delay(60);
    M5.Speaker.tone(494, 45);
    delay(60);
    M5.Speaker.tone(587, 60);
  });
}

void playCalibrationDoneSound() {
  withSpeaker([]() {
    M5.Speaker.tone(523, 45);
    delay(60);
    M5.Speaker.tone(659, 45);
    delay(60);
    M5.Speaker.tone(784, 45);
    delay(60);
    M5.Speaker.tone(1047, 110);
  });
}

void updateImuState() {
  if (!M5.Imu.update()) {
    runtime_state.imu_ready = false;
    runtime_state.status = "IMU read failed";
    return;
  }

  const auto imu = M5.Imu.getImuData();
  runtime_state.imu_ready = true;
  runtime_state.sample.accel_raw = {imu.accel.x, imu.accel.y, imu.accel.z};
  runtime_state.sample.gyro_raw = {imu.gyro.x, imu.gyro.y, imu.gyro.z};
  runtime_state.sample.accel_calibrated =
      applyDeadzone(subtractVec3(runtime_state.sample.accel_raw,
                                 runtime_state.accel_offset),
                    kAccelDeadzone);
  runtime_state.sample.gyro_calibrated =
      applyDeadzone(subtractVec3(runtime_state.sample.gyro_raw,
                                 runtime_state.gyro_offset),
                    kGyroDeadzone);
  if (APP_HAS_MAG) {
    mag_state.raw = {imu.mag.x, imu.mag.y, imu.mag.z};
  } else {
    mag_state.raw = {0.0f, 0.0f, 0.0f};
  }
  runtime_state.status = "Streaming IMU";
}

void calibrateImu() {
  Vec3 accel_sum = {0.0f, 0.0f, 0.0f};
  Vec3 gyro_sum = {0.0f, 0.0f, 0.0f};

  runtime_state.status = "Calibrating...";
  playCalibrationStartSound();
  redraw();

  for (int i = 0; i < kCalibrationSamples; ++i) {
    if (!M5.Imu.update()) {
      runtime_state.status = "Calibration failed";
      return;
    }

    const auto imu = M5.Imu.getImuData();
    accel_sum.x += imu.accel.x;
    accel_sum.y += imu.accel.y;
    accel_sum.z += imu.accel.z;
    gyro_sum.x += imu.gyro.x;
    gyro_sum.y += imu.gyro.y;
    gyro_sum.z += imu.gyro.z;
    delay(5);
  }

  runtime_state.accel_offset = {accel_sum.x / kCalibrationSamples,
                                accel_sum.y / kCalibrationSamples,
                                accel_sum.z / kCalibrationSamples};
  runtime_state.gyro_offset = {gyro_sum.x / kCalibrationSamples,
                               gyro_sum.y / kCalibrationSamples,
                               gyro_sum.z / kCalibrationSamples};
  runtime_state.calibrated = true;
  runtime_state.status = "Calibrated";
  runtime_state.sample.accel_calibrated = {0.0f, 0.0f, 0.0f};
  runtime_state.sample.gyro_calibrated = {0.0f, 0.0f, 0.0f};
  playCalibrationDoneSound();
  Serial.println("IMU calibrated");
}

bool ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) {
    runtime_state.wifi_connected = true;
    runtime_state.wifi_status = "WiFi: connected";
    if (!wifiSoundPlayed) {
      playWifiConnectedSound();
      wifiSoundPlayed = true;
    }
    return true;
  }

  runtime_state.wifi_connected = false;
  runtime_state.wifi_status = "WiFi: disconnected";
  wifiSoundPlayed = false;

  if (millis() - lastWifiRetryAtMs < kWifiRetryIntervalMs) {
    return false;
  }

  lastWifiRetryAtMs = millis();
  runtime_state.wifi_status = "WiFi: connecting";
  WiFi.mode(WIFI_STA);
  WiFi.begin(kWifiSsid, kWifiPassword);

  const uint32_t startMs = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startMs < 8000) {
    delay(250);
  }

  runtime_state.wifi_connected = WiFi.status() == WL_CONNECTED;
  runtime_state.wifi_status =
      runtime_state.wifi_connected ? "WiFi: connected" : "WiFi: failed";

  if (runtime_state.wifi_connected) {
    webSocket.begin(kWifiApiHost, kWifiApiPort, "/ws");
    webSocket.setReconnectInterval(1000);
  }
  return runtime_state.wifi_connected;
}

void sendImuSample() {
  if (!runtime_state.wifi_connected || !runtime_state.imu_ready || !wsConnected) {
    runtime_state.imu_post_ok = false;
    return;
  }

  JsonDocument doc;
  doc["type"] = "imu";
  doc["device"] = getDeviceLabel();
  doc["calibrated"] = runtime_state.calibrated;

  JsonObject features = doc["features"].to<JsonObject>();
  features["touch"] = touch_state.available;
  features["mic"] = mic_state.available;
  features["mag"] = mag_state.available;

  JsonObject accel = doc["accel"].to<JsonObject>();
  accel["x"] = runtime_state.sample.accel_calibrated.x;
  accel["y"] = runtime_state.sample.accel_calibrated.y;
  accel["z"] = runtime_state.sample.accel_calibrated.z;

  JsonObject gyro = doc["gyro"].to<JsonObject>();
  gyro["x"] = runtime_state.sample.gyro_calibrated.x;
  gyro["y"] = runtime_state.sample.gyro_calibrated.y;
  gyro["z"] = runtime_state.sample.gyro_calibrated.z;

  JsonObject mag = doc["mag"].to<JsonObject>();
  mag["x"] = mag_state.raw.x;
  mag["y"] = mag_state.raw.y;
  mag["z"] = mag_state.raw.z;
  mag["available"] = mag_state.available;

  JsonObject battery = doc["battery"].to<JsonObject>();
  battery["level"] = battery_state.level;
  battery["voltageMv"] = battery_state.voltage_mv;
  battery["charging"] = battery_state.charging;
  battery["status"] = chargingToString(M5.Power.isCharging());

  JsonObject touch = doc["touch"].to<JsonObject>();
  touch["available"] = touch_state.available;
  touch["pressed"] = touch_state.pressed;
  touch["count"] = touch_state.count;
  touch["x"] = touch_state.x;
  touch["y"] = touch_state.y;
  touch["gesture"] = touch_state.gesture;

  JsonObject buttons = doc["buttons"].to<JsonObject>();
  buttons["aCount"] = button_state.a_count;
  buttons["bCount"] = button_state.b_count;
  buttons["cCount"] = button_state.c_count;
  buttons["pwrCount"] = button_state.pwr_count;
  buttons["lastEvent"] = button_state.last_event;

  JsonObject mic = doc["mic"].to<JsonObject>();
  mic["available"] = mic_state.available;
  mic["level"] = mic_state.level;
  mic["peak"] = mic_state.peak;
  mic["enabled"] = mic_state.enabled;

  String body;
  serializeJson(doc, body);
  webSocket.sendTXT(body);
  runtime_state.imu_post_ok = true;
}

void onWebSocketEvent(WStype_t type, uint8_t* payload, size_t length) {
  (void)payload;
  (void)length;
  if (type == WStype_CONNECTED) {
    wsConnected = true;
    runtime_state.status = "Streaming IMU";
    return;
  }
  if (type == WStype_DISCONNECTED) {
    wsConnected = false;
    runtime_state.imu_post_ok = false;
    runtime_state.status = "WebSocket disconnected";
  }
}

}  // namespace

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(1);
  M5.Speaker.setVolume(96);

  Serial.begin(115200);
  webSocket.onEvent(onWebSocketEvent);
  updateImuState();
  ensureWifi();
  M5.Speaker.end();
  if (APP_HAS_MIC) {
    M5.Mic.begin();
  }
  mic_state.enabled = APP_HAS_MIC && M5.Mic.isEnabled();
  mic_state.available = mic_state.enabled;
  touch_state.available = APP_HAS_TOUCH && M5.Touch.isEnabled();
  mag_state.available = APP_HAS_MAG;
  redraw();
}

void loop() {
  M5.update();
  updateImuState();
  updateAuxState();
  updateMicState();
  ensureWifi();
  webSocket.loop();

  const bool btnAPressed = M5.BtnA.wasPressed();
  const bool btnBPressed = M5.BtnB.wasPressed();
  const bool btnCPressed = M5.BtnC.wasPressed();
  const bool btnPwrPressed = M5.BtnPWR.wasPressed();

  if (btnAPressed) {
    noteButtonEvent("BtnA pressed", &button_state.a_count);
  }
  if (btnBPressed) {
    noteButtonEvent("BtnB pressed", &button_state.b_count);
  }
  if (btnCPressed) {
    noteButtonEvent("BtnC pressed", &button_state.c_count);
  }
  if (btnPwrPressed) {
    noteButtonEvent("BtnPWR pressed", &button_state.pwr_count);
  }

  if (btnAPressed && runtime_state.imu_ready) {
    calibrateImu();
  }

  if (millis() - lastWsSendAtMs >= kWsSendIntervalMs) {
    lastWsSendAtMs = millis();
    sendImuSample();
  }

  if (millis() - lastDrawAtMs >= kDrawIntervalMs) {
    lastDrawAtMs = millis();
    redraw();
    Serial.printf(
        "dev=%s acc(%.2f, %.2f, %.2f) gyro(%.2f, %.2f, %.2f) mag(%.2f, %.2f, %.2f) mic=%.3f bat=%d%% touch=%u(%d,%d,%s) btn=%s wifi=%s post=%s\n",
        getDeviceLabel(),
        runtime_state.sample.accel_calibrated.x,
        runtime_state.sample.accel_calibrated.y,
        runtime_state.sample.accel_calibrated.z,
        runtime_state.sample.gyro_calibrated.x,
        runtime_state.sample.gyro_calibrated.y,
        runtime_state.sample.gyro_calibrated.z,
        mag_state.raw.x,
        mag_state.raw.y,
        mag_state.raw.z,
        mic_state.level,
        battery_state.level,
        touch_state.count,
        touch_state.x,
        touch_state.y,
        touch_state.gesture.c_str(),
        button_state.last_event.c_str(),
        runtime_state.wifi_connected ? "true" : "false",
        runtime_state.imu_post_ok ? "true" : "false");
  }
}

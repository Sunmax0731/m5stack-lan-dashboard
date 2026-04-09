#include "app_logic.h"

namespace AppLogic {

RuntimeState makeInitialState() {
  return {false,
          false,
          false,
          false,
          "Booting...",
          "WiFi: disconnected",
          {0.0f, 0.0f, 0.0f},
          {0.0f, 0.0f, 0.0f},
          {{0.0f, 0.0f, 0.0f},
           {0.0f, 0.0f, 0.0f},
           {0.0f, 0.0f, 0.0f},
           {0.0f, 0.0f, 0.0f}}};
}

ScreenModel buildScreenModel(const RuntimeState& state) {
  ScreenModel model;
  model.title = "Core2 IMU Stream";
  model.status_line = state.wifi_status + " / " + state.status;
  model.calibration_line = String("Calib: ") + (state.calibrated ? "done" : "not yet") +
                           " / POST: " + (state.imu_post_ok ? "ok" : "pending");
  model.accel_line_1 = String("Acc X: ") + String(state.sample.accel_calibrated.x, 2) +
                       "  Y: " + String(state.sample.accel_calibrated.y, 2);
  model.accel_line_2 =
      String("Acc Z: ") + String(state.sample.accel_calibrated.z, 2);
  model.gyro_line_1 = String("Gyr X: ") + String(state.sample.gyro_calibrated.x, 2) +
                      "  Y: " + String(state.sample.gyro_calibrated.y, 2);
  model.gyro_line_2 =
      String("Gyr Z: ") + String(state.sample.gyro_calibrated.z, 2);
  model.footer_line = "BtnA: calibrate";
  return model;
}

}  // namespace AppLogic

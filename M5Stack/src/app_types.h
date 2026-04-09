#pragma once

#include <Arduino.h>

struct Vec3 {
  float x;
  float y;
  float z;
};

struct ImuSample {
  Vec3 accel_raw;
  Vec3 gyro_raw;
  Vec3 accel_calibrated;
  Vec3 gyro_calibrated;
};

struct RuntimeState {
  bool imu_ready;
  bool calibrated;
  bool wifi_connected;
  bool imu_post_ok;
  String status;
  String wifi_status;
  Vec3 accel_offset;
  Vec3 gyro_offset;
  ImuSample sample;
};

struct ScreenModel {
  String title;
  String status_line;
  String calibration_line;
  String accel_line_1;
  String accel_line_2;
  String gyro_line_1;
  String gyro_line_2;
  String footer_line;
};

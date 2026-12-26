#pragma once

#include "async_delay.h"

#include <MPU6886.h>
#include <Arduino_BMI270_BMM150.h>  // BMM150 only: the Fire has no BMI270

static async_delay_t measure_delay = async_delay_t::from_freq(25); // Hrz
static async_delay_t init_delay = async_delay_t::from_sec(1); // Sec

MPU6886 mpu;
static bool mpu_ready = false;
static bool mag_ready = false;

// Hard-iron calibration: min/max seen per axis, rotate the device in all directions after boot
static float mag_min[3] = { 1e6f, 1e6f, 1e6f };
static float mag_max[3] = { -1e6f, -1e6f, -1e6f };

static bool imu_init()
{
  mpu_ready = mpu.Init() == 0;
  mag_ready = IMU.begin(BOSCH_MAGNETOMETER_ONLY);

  log_i("MPU6886: %s", mpu_ready ? "OK" : "not found");
  log_i("BMM150: %s", mag_ready ? "OK" : "not found");

  return mpu_ready && mag_ready;
}

// Tilt-compensated heading of the device X axis, 0..360 deg clockwise from magnetic north
static bool imu_get_heading(float& heading)
{
  float m[3];
  if (!mag_ready || !IMU.readMagneticField(m[0], m[1], m[2])) {
    return false;
  }

  // Invalid sample (e.g. before the first measurement after power-up): the library
  // returns -32768 on overflow, which would wreck the min/max calibration
  for (int i = 0; i < 3; i++) {
    if (m[i] <= -32768.0f || fabsf(m[i]) > 2500.0f) {  // BMM150 range: +-1300 uT XY, +-2500 uT Z
      return false;
    }
  }
  if (m[0] == 0.0f && m[1] == 0.0f && m[2] == 0.0f) {
    return false;
  }

  bool calibrated = true;
  for (int i = 0; i < 3; i++) {
    mag_min[i] = min(mag_min[i], m[i]);
    mag_max[i] = max(mag_max[i], m[i]);
    calibrated &= (mag_max[i] - mag_min[i]) >= 20.0f;  // uT: rotated enough on this axis
    m[i] -= (mag_max[i] + mag_min[i]) / 2;
  }

  if (!calibrated) {
    return false;
  }

  // BMM150 -> MPU6886 axes on M5Stack (as in M5Unified): X and Z inverted
  const float mx = -m[0], my = m[1], mz = -m[2];

  float ax, ay, az;
  mpu.getAccelData(&ax, &ay, &az);
  const float n = sqrtf(ax * ax + ay * ay + az * az);
  ax /= n; ay /= n; az /= n;  // up vector

  // East = mag x up, North = up x East; heading = angle of the X axis
  const float ex = my * az - mz * ay;
  const float ey = mz * ax - mx * az;
  const float ez = mx * ay - my * ax;
  const float nx = ay * ez - az * ey;

  heading = atan2f(ex, nx) * RAD_TO_DEG;
  if (heading < 0) heading += 360.0f;
  return true;
}

static bool imu_get_ahrs(float& pitch, float& roll, float& yaw, float& temp)
{
  if (!mpu_ready && init_delay.ready()) {
    mpu_ready = imu_init();
    init_delay.reset();
    measure_delay.reset();
    return false;
  }

  // Not initialized yet (waiting for the next init retry): don't touch the sensor
  if (!mpu_ready) {
    return false;
  }

  if (!measure_delay.ready()) {
    return false;
  }

  mpu.getAhrsData(&pitch, &roll, &yaw);
  mpu.getTempData(&temp);

  imu_get_heading(yaw);  // replaces the drifting gyro yaw once the magnetometer is calibrated

  measure_delay.reset();

  return true;
}

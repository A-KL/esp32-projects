#pragma once

// MPU6050 on the shared I2C bus (Wire, GPIO7/GPIO8; opened in camera.h).
// Pitch and roll come from a complementary filter of gyro and accelerometer.
// Yaw is integrated gyro only: the MPU6050 has no magnetometer, so it drifts over time.

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>

#define MPU_I2C_ADDR          0x68   // 0x69 if AD0 is tied high
#define MPU_RETRY_MS          1000
#define MPU_SAMPLE_MS         10     // gyro is integrated at 100 Hz
#define MPU_LOG_MS            200
#define MPU_FILTER_ALPHA      0.98f  // share of gyro in pitch/roll
#define MPU_CALIBRATION_COUNT 100    // gyro bias samples at start, keep the sensor still

struct mpu_state_t
{
  bool ready = false;
  uint32_t nextTryMs = 0;
  uint32_t nextSampleMs = 0;
  uint32_t nextLogMs = 0;
  uint32_t lastSampleUs = 0;
  float gyroBias[3] = {};   // rad/s
  float roll = 0, pitch = 0, yaw = 0;   // degrees
};

static Adafruit_MPU6050 mpu;
static mpu_state_t mpu_state;

static inline void accelAngles(const sensors_event_t &a, float &roll, float &pitch)
{
  roll = atan2f(a.acceleration.y, a.acceleration.z) * RAD_TO_DEG;
  pitch = atan2f(-a.acceleration.x, sqrtf(a.acceleration.y * a.acceleration.y + a.acceleration.z * a.acceleration.z)) * RAD_TO_DEG;
}

static bool setupMpu(Adafruit_MPU6050 &mpu)
{
  if (!mpu.begin(MPU_I2C_ADDR, &Wire))
  {
    return false;
  }

  mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

  return true;
}

static bool readMpu(Adafruit_MPU6050 &mpu, mpu_state_t &s)
{
  // Gyro bias: average a short burst of readings (about 0.2 s)
  sensors_event_t a, g, t;
  float sum[3] = {};

  for (auto i = 0; i < MPU_CALIBRATION_COUNT; i++)
  {
    mpu.getEvent(&a, &g, &t);
    sum[0] += g.gyro.x;
    sum[1] += g.gyro.y;
    sum[2] += g.gyro.z;
    delay(2);
  }

  for (int i = 0; i < 3; i++)
  {
    s.gyroBias[i] = sum[i] / MPU_CALIBRATION_COUNT;
  }

  // Start from the accelerometer angles so the filter doesn't have to converge
  mpu.getEvent(&a, &g, &t);

  accelAngles(a, s.roll, s.pitch);

  s.yaw = 0;
  s.lastSampleUs = micros();
  
  return true;
}

static void updateMpu(Adafruit_MPU6050 &mpu, mpu_state_t &s)
{
  sensors_event_t a, g, t;
  mpu.getEvent(&a, &g, &t);

  uint32_t nowUs = micros();
  float dt = (nowUs - s.lastSampleUs) * 1e-6f;
  s.lastSampleUs = nowUs;

  float gx = (g.gyro.x - s.gyroBias[0]) * RAD_TO_DEG;
  float gy = (g.gyro.y - s.gyroBias[1]) * RAD_TO_DEG;
  float gz = (g.gyro.z - s.gyroBias[2]) * RAD_TO_DEG;

  float accRoll, accPitch;
  accelAngles(a, accRoll, accPitch);

  s.roll = MPU_FILTER_ALPHA * (s.roll + gx * dt) + (1 - MPU_FILTER_ALPHA) * accRoll;
  s.pitch = MPU_FILTER_ALPHA * (s.pitch + gy * dt) + (1 - MPU_FILTER_ALPHA) * accPitch;
  s.yaw += gz * dt;
  if (s.yaw > 180) s.yaw -= 360;
  if (s.yaw < -180) s.yaw += 360;
}

// Non-blocking: called from loop() next to the web server, so it never waits with delay()
static void loopMpu()
{
  uint32_t now = millis();

  if (!mpu_state.ready)
  {
    if ((int32_t)(now - mpu_state.nextTryMs) < 0)
    {
      return;
    }
    if (!setupMpu(mpu))
    {
      log_w("MPU6050 not found at 0x%02X, retrying in %d ms", MPU_I2C_ADDR, MPU_RETRY_MS);
      mpu_state.nextTryMs = now + MPU_RETRY_MS;
      return;
    }
    readMpu(mpu, mpu_state);
    log_i("MPU6050 initialized");
    mpu_state.ready = true;
    mpu_state.nextSampleMs = mpu_state.nextLogMs = millis();
    return;
  }

  if ((int32_t)(now - mpu_state.nextSampleMs) >= 0)
  {
    mpu_state.nextSampleMs = now + MPU_SAMPLE_MS;
    updateMpu(mpu, mpu_state);
  }

  if ((int32_t)(now - mpu_state.nextLogMs) >= 0)
  {
    mpu_state.nextLogMs = now + MPU_LOG_MS;
    log_i("yaw %7.2f  pitch %7.2f  roll %7.2f", mpu_state.yaw, mpu_state.pitch, mpu_state.roll);
  }
}

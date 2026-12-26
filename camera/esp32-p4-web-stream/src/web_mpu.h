#pragma once

#include <Adafruit_MPU6050.h>
#include <async_delay.h>
#include <mpu.h>

#include "web.h"

#define MPU_RETRY_MS          5000
#define MPU_SAMPLE_HZ         100     // gyro is integrated at 100 Hz
#define MPU_LOG_MS            200

static Adafruit_MPU6050 mpu;
static mpu_result_t mpu_data;

static async_delay_t send_delay = async_delay_t::from_msec(MPU_LOG_MS);
static async_delay_t measure_delay = async_delay_t::from_freq(MPU_SAMPLE_HZ);
static async_delay_t init_delay = async_delay_t::from_msec(MPU_RETRY_MS);

static bool mpu_ready = false;

// Pushes the MPU state to every page over the WebSocket:
//   {"mpu":{"online":true,"yaw":12.3,"pitch":-1.2,"roll":0.5}}   every MPU_LOG_MS while running
//   {"mpu":{"online":false}}                                     every MPU_RETRY_MS while not found
static bool sendMpuData(const bool active, const float yaw = 0, const float pitch = 0, const float roll = 0)
{
  char msg[96];

  if (active) 
  {
    snprintf(msg, sizeof(msg), 
      "{\"mpu\":{\"online\":true,\"yaw\":%.1f,\"pitch\":%.1f,\"roll\":%.1f}}", yaw, pitch, roll);
  } 
  else 
  {
    snprintf(msg, sizeof(msg), "{\"mpu\":{\"online\":false}}");
  }

  return webSocket.broadcastTXT(msg);
}

static void loopMpu()
{
  if (!mpu_ready) 
  {
    if (!init_delay.ready())
    {
      return; // wait more
    }


    mpu_ready = mpu_init(mpu) && mpu_prepare_result(mpu, mpu_data);

    init_delay.reset();

    if (!mpu_ready)
    {
      log_w("MPU6050 not found at 0x%02X, retrying in %d ms", MPU_I2C_ADDR, MPU_RETRY_MS);
      sendMpuData(false);
      return;
    }
    log_i("MPU6050 initialized");
  }

  if (measure_delay.ready())
  {
    if (!mpu_update(mpu, mpu_data)) // always true
    {
      log_w("MPU6050 read failed, reinitializing");
      mpu_ready = false;
      return;
    }
    measure_delay.reset();
  }
  
  if (send_delay.ready())
  {
    log_i("yaw %7.2f  pitch %7.2f  roll %7.2f", mpu_data.yaw, mpu_data.pitch, mpu_data.roll);
    sendMpuData(true, mpu_data.yaw, mpu_data.pitch, mpu_data.roll);
    send_delay.reset();
  }
}

static void loopWebMpu()
{

}

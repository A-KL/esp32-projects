#pragma once

#include <Adafruit_MPU6050.h>
#include <mpu.h>
#include "web.h"

static Adafruit_MPU6050 mpu;
static mpu_state_t mpu_state;
static mpu_result_t mpu_result;

// Pushes the MPU state to every page over the WebSocket:
//   {"mpu":{"online":true,"yaw":12.3,"pitch":-1.2,"roll":0.5}}   every MPU_LOG_MS while running
//   {"mpu":{"online":false}}                                     every MPU_RETRY_MS while not found
static bool sendMpuData(const mpu_result_t& data)
{
  char msg[96];

  snprintf(msg, 
    sizeof(msg), 
    "{\"mpu\":{\"online\":true,\"yaw\":%.1f,\"pitch\":%.1f,\"roll\":%.1f}}",
    data.yaw,
    data.pitch, 
    data.roll);

  return webSocket.broadcastTXT(msg);
}

static bool sendMpuOffline() {
  char msg[96];
  snprintf(msg, sizeof(msg), "{\"mpu\":{\"online\":false}}");
  return webSocket.broadcastTXT(msg);
}

static void loopMpu()
{
  if (!mpu_state.ready) 
  {
    sendMpuOffline();

    if (!mpu_state.retry()) 
    {
      return;
    }

    mpu_state.ready = mpu_init(mpu) && mpu_prepare_result(mpu, mpu_result);

    if (!mpu_state.ready)
    {
      log_w("MPU6050 not found at 0x%02X, retrying in %d ms", MPU_I2C_ADDR, MPU_RETRY_MS);
      mpu_state.retry_rest();
      return;
    }
    log_i("MPU6050 initialized");
  }

  if (mpu_result.update())
  {
    if (!mpu_update(mpu, mpu_result))
    {
      log_w("MPU6050 read failed, reinitializing");
      mpu_state.ready = false;
      mpu_state.retry_rest();
      return;
    }
    mpu_result.update_reset();
  }
  
  if (mpu_result.available())
  {
    log_i("yaw %7.2f  pitch %7.2f  roll %7.2f", mpu_result.yaw, mpu_result.pitch, mpu_result.roll);
    sendMpuData(mpu_result);
    mpu_result.available_reset();
  }
}

static void loopWebMpu()
{

}

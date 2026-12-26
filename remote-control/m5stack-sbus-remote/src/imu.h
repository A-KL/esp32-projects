#pragma once

#include <MPU6886.h>
#include "async_delay.h"

static async_delay_t measure_delay = async_delay_t::from_freq(25); // Hrz
static async_delay_t init_delay = async_delay_t::from_sec(1); // Sec

MPU6886 imu;
static bool imu_ready = false;

static bool imu_init()
{
   return imu.Init() == 0;
}

static bool imu_get_ahrs(float& pitch, float& roll, float& yaw, float& temp)
{
  if (!imu_ready && init_delay.ready()) {
    imu_ready = imu_init();
    init_delay.reset();
    measure_delay.reset();
    return false;
  }

  // Not initialized yet (waiting for the next init retry): don't touch the sensor
  if (!imu_ready) {
    return false;
  }

  if (!measure_delay.ready()) {
    return false;
  }

  imu.getAhrsData(&pitch, &roll, &yaw);
  imu.getTempData(&temp);

  measure_delay.reset();

  return true;
}
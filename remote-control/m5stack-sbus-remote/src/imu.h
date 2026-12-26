#pragma once

#include <stdint.h>
#include <esp_timer.h>

// Non-blocking periodic timer: ready() turns true once the period has elapsed,
// reset() starts the next period. Uses the 64-bit esp_timer clock (µs), so it never wraps.
class async_delay_t {
  public:
    bool ready() const {
      return (now_us() - start_us) >= period_us;
    }

    void reset() {
      const int64_t now = now_us();

      // Keep a steady cadence (next period starts where the last one ended),
      // but resync if called early or after missing more than one period
      if (now - start_us >= period_us && now - start_us < 2 * period_us) {
        start_us += period_us;
      } else {
        start_us = now;
      }
    }

    static async_delay_t from_freq(uint16_t freq_herz) {
      return async_delay_t(1000000LL / (freq_herz ? freq_herz : 1));
    }

    static async_delay_t from_msec(uint16_t period_msec) {
      return async_delay_t(int64_t(period_msec) * 1000LL);
    }

    static async_delay_t from_sec(uint16_t period_sec) {
      return async_delay_t(int64_t(period_sec) * 1000000LL);
    }

  private:
    explicit async_delay_t(int64_t period) : period_us(period), start_us(now_us()) {
    }

    static int64_t now_us() {
      return esp_timer_get_time();
    }

    int64_t period_us;
    int64_t start_us;
};

static async_delay_t measure_delay = async_delay_t::from_freq(25); // Hrz
static async_delay_t init_delay = async_delay_t::from_sec(1); // Sec

#include <MPU6886.h>

MPU6886 imu;
static bool imu_ready = false;

static bool imu_init()
{
   return imu.Init() == 0;
}

static bool imu_get_ahrs(float& pitch, float& roll, float& yaw)
{
  if (!imu_ready && init_delay.ready()) {
    imu_ready = imu_init();
    init_delay.reset();
    measure_delay.reset();
    return false;
  }

  if (!measure_delay.ready()) {
    return false;
  }

  imu.getAhrsData(&pitch, &roll, &yaw);

  measure_delay.reset();

  return imu_ready;
}
#pragma once

#include <Arduino.h>
#include <stdexcept>
#include "soc/soc_caps.h"

#ifndef ESP32_PWN_FREQ
# define ESP32_PWN_FREQ   5000
#endif

#ifndef ESP32_PWN_RES
# define ESP32_PWN_RES    8
#endif

class pwm_channel_t {

  public:
    static pwm_channel_t acquire(const uint8_t pin)
    {
      for (uint8_t i = 0; i < SOC_LEDC_CHANNEL_NUM; i++) {
        if (!_channels[i]) {
          _channels[i] = true;
          return pwm_channel_t(i, pin);
        }
      }

      throw std::overflow_error("Unable to find free PWM channel.");
    }

    bool init(
              uint32_t frequency = ESP32_PWN_FREQ,
              uint8_t resolution = ESP32_PWN_RES)
    {
        _frequency = frequency;
        _resolution = resolution;
        _max_duty = (1<<_resolution) - 1;

        return attach(true);
    }

    bool attach(bool attach = true)
    {
        if (attach && !_attached) {
            if (!ledcAttachChannel(_pin, _frequency, _resolution, _channel)) {
                return false;
            }
        }
        if (!attach && _attached) {
            ledcDetach(_pin);
        }

        _attached = attach;
        return true;
    }

    void release()
    {
      attach(false);
      _channels[_channel] = false;
    }

    bool write(uint32_t duty) const
    {
      if (!_attached) {
        return false;
      }
      return ledcWrite(_pin, duty);
    }

    // virtual ~pwm_channel_t() {
    //   release();
    // }
  protected:
    inline long max_duty() const {
      return _max_duty;
    }

  private:
    pwm_channel_t(const uint8_t channel, const uint8_t pin)
    : _channel(channel), _pin(pin)
    { }

    bool _attached = false;

    uint32_t _frequency;
    uint8_t _resolution;
    uint32_t _max_duty;

    const uint8_t _channel = 0;
    const uint8_t _pin = 0;

    inline static bool _channels[SOC_LEDC_CHANNEL_NUM] = {};
};

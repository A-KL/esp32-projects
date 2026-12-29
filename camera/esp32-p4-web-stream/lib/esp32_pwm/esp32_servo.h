#pragma once

#include <Arduino.h>

#include <esp32_pwm.h>

#define OUTPUT_SERVO_FREQ     50
#define OUTPUT_SERVO_RES      10

class servo_driver_t
{
public:
    servo_driver_t(pwm_channel_t& channel, const bool reversed = false) : _channel(&channel), _reverse(reversed)
    {
    }

    inline bool init(uint32_t frequency = OUTPUT_SERVO_FREQ,
            uint8_t resolution = OUTPUT_SERVO_RES)
    {
        return _channel->init(frequency, resolution);
    }

    bool attach(bool attach = true) {
        return _channel->attach(attach);
    }

    template<uint8_t TMaxAngle>
    inline bool write_angle(uint16_t value) const {
        return write_angle(value, TMaxAngle);
    }

    bool write_angle(uint16_t value, uint16_t max_angle = 180) const
    {
        value = constrain(value, 0, max_angle);
        auto min_angle = 0;

        auto min = max_angle == 180 ? servo_low : servo_low_360;
        auto max = max_angle == 180 ? servo_high : servo_high_360;
        auto mid = (min_angle + max_angle) / 2;

        auto value_mapped = servo_mid;

         if (value != mid)  {
            value_mapped = map(value, 
                _reverse ? max_angle : min_angle,
                _reverse ? min_angle : max_angle,
                min,
                max);
        }

        return _channel->write(value_mapped);
    }

private:
    pwm_channel_t* _channel;
    bool _reverse = false;

    const uint8_t servo_frequency = OUTPUT_SERVO_FREQ;
    const uint8_t servo_resolution = OUTPUT_SERVO_RES;
    const uint32_t servo_duty_cycle = ((1<<servo_resolution) - 1);

    // 0.5ms pulse width (360 degree) 0.5/20 = 0.025
    // 1.0ms pulse width (180 degree) 1.0/20 = 0.05
    const uint32_t servo_low = (servo_duty_cycle * 0.050);
    const uint32_t servo_low_360 = (servo_duty_cycle * 0.025);

    const uint32_t servo_mid = (servo_duty_cycle * 0.076);

    // 2.5ms pulse width (360 degree) 2.5/20 = 0.125
    // 2.0ms pulse width (180 degree) 2.0/20 = 0.1
    const uint32_t servo_high = (servo_duty_cycle * 0.1);
    const uint32_t servo_high_360 = (servo_duty_cycle * 0.125);
};

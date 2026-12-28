#pragma once

#include "esp32_pwm.h"
#include "esp32_servo.h"

static pwm_channel_t led = pwm_channel_t::acquire(3);

static pwm_channel_t camera_ch = pwm_channel_t::acquire(52);
static pwm_channel_t left_ch = pwm_channel_t::acquire(4);
static pwm_channel_t right_ch = pwm_channel_t::acquire(5);

static servo_driver_t camera_servo(camera_ch);

static servo_driver_t left_servo(left_ch, false);
static servo_driver_t right_servo(right_ch, true);

static void setupServo()
{
  led.init();
  led.attach();
  led.write(5);

  camera_servo.init();
  camera_servo.attach();

  // delay(1000);
  // camera_servo.write_angle(0, 180);
  // delay(1000);
  // camera_servo.write_angle(60, 180);
  // delay(1000);
  // camera_servo.write_angle(120, 180);
  // delay(1000);
  // camera_servo.write_angle(180);
}

static void loopServo() {


}
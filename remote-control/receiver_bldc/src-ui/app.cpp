#include <Arduino.h>
#include <Ramp.h>
#include <Lcd.h>
#include <Color.h>
#include <LcdCanvas.h>
#include "ui.hpp"

#ifdef ARDUINO
#include <sbus.h>
#include <motor_output.h>
#include <ps_input.h>
#endif

#define INPUT_SBUS_MIN  200
#define INPUT_SBUS_MAX  1800

#define INPUT_PWM_MIN   1000
#define INPUT_PWM_MAX   2000

#define INPUT_ESP_NOW_MIN   0
#define INPUT_ESP_NOW_MAX   4095

#ifndef MOTOR_INPUT_DEAD_ZONE
#define MOTOR_INPUT_DEAD_ZONE 10
#endif

#ifndef MOTOR_PWM_FQC
#define MOTOR_PWM_FQC         15000UL // Hz 1-20kHz
#endif

#ifndef MOTOR_PWM_RESOLUTION
#define MOTOR_PWM_RESOLUTION  8 // Bit
#endif

#ifndef INPUT_MOTOR_MAX_LIMIT
#define INPUT_MOTOR_MAX_LIMIT 1
#endif

// config

#define MOTOR0_ROT   02 // FG

#define MOTOR0_DIR   15 // CW
#define MOTOR0_EN    04 // VSP
#define MOTOR0_BRAKE -1
#define MOTOR0_STOP  -1

#define MOTOR0_PWM_FQ 15000UL

#define MOTOR1_ROT   13 // FG

#define MOTOR1_DIR   12 // CW
#define MOTOR1_EN    14 // VSP
#define MOTOR1_BRAKE -1
#define MOTOR1_STOP  -1

static const int Power_Min = -255 * INPUT_MOTOR_MAX_LIMIT;
static const int Power_Max = 255 * INPUT_MOTOR_MAX_LIMIT;
static const int Dead_Zone = 20;

static rampInt left_value;
static rampInt right_value;

static LcdCanvas<Color> canvas(tft);

#ifdef ARDUINO
static motor_driver_t motor_left(MOTOR0_DIR, MOTOR0_EN, MOTOR0_BRAKE, MOTOR0_STOP, MOTOR_PWM_FQC, MOTOR_PWM_RESOLUTION);
static motor_driver_t motor_right(MOTOR1_DIR, MOTOR1_EN, MOTOR1_BRAKE, MOTOR1_STOP, MOTOR_PWM_FQC, MOTOR_PWM_RESOLUTION);

bfs::SbusTx sbus_tx(&Serial1, 16, 17, true);
bfs::SbusData sbus_data;
#endif

static inline int filter_dead_zone(const int value)
{
  return (abs(value) < Dead_Zone) ? 0 : value;
}

static inline void write(const int power, const int steer)
{
  auto left_speed = constrain(power - steer, Power_Min, Power_Max);
  auto right_speed = constrain(power + steer, Power_Min, Power_Max);

  left_value.go(left_speed);
  right_value.go(right_speed);

  // log_i("Left: %d\tRight: %d", left_speed, right_speed);
}

#ifdef ARDUINO
static void on_ps3_lost()
{
  write(0, 0);
}

static void on_ps3_input(int16_t lx, int16_t ly, int16_t rx, int16_t ry, int16_t l2, int16_t r2, int16_t triangle, int16_t cross) 
{
  auto power = r2 - l2;
  auto steer = - lx;

  power = filter_dead_zone(power);
  steer = filter_dead_zone(steer);

  write(power, steer);
}
#endif

void setup() 
{
#if ARDUINO
  Serial.begin(115200);

  motor_left.init().invert(true);
  motor_right.init();
#endif

  delay(1000);

  canvas.Init();
  canvas.Clear();

  ui_draw_background(tft);

#ifdef ARDUINO
  ps_attach(on_ps3_input, on_ps3_lost);
  ps_init();
#else
  write(100, 100);
#endif
  // wifi_init();
  // now_init();
}

void loop() 
{
  auto left = left_value.update();
  auto right = right_value.update();

  log_i("Speed:\t%d\t%d", left, right);

  ui_draw_values(tft, left, right);

#ifdef ARDUINO
  motor_left.write(left);
  motor_right.write(right);
#endif

  canvas.Update();
}
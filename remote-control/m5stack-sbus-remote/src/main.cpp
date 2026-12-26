#include <Arduino.h>
#include <sbus.h>

#include <lv_tft_espi.h>
#include <lv_driver.h>
#include <lv_ui.h>

#include "ui/lv_screen.h"

#include "rf24_radio.h"
#include "enow.h"
#include "controller.h"
#include "motor.h"
#include "imu.h"
#include "buttons.h"
#include "power.h"

#ifdef INPUT_SBUS
bfs::SbusRx sbus_rx(&Serial1, 16, 17, true);
bfs::SbusData sbus_data;
#endif

const int ch_count = 8;
const int ch_min_value = 200;
const int ch_max_value = 1800;
const int ch_max_count = 8;

inline int16_t percentage(int16_t value, int16_t min = ch_min_value, int16_t max = ch_max_value) {
  return map(value, min, max, 0, 100);
}

inline int16_t speed(int16_t value, int16_t min = ch_min_value, int16_t max = ch_max_value) {
  return map(value, min, max, -255, 255);
}

void hal_buttons_click(int8_t i)
{
  lv_ui_change_tab(i);
}

void setup()
{
  //Wire.begin();
  Serial.begin(115200);

  hal_buttons_init();

  lv_init();
  lv_driver_init();
  lv_ui_init();

  enow_init();
  setupRadio();
  controller_init();

  // I2C
  motor_init();
}

void loop()
{
  static int16_t left_speed = 0;
  static int16_t right_speed = 0;
  static int16_t inputs[8] = { 0 };

  hal_buttons_loop();
  lv_lcd_loop();

  // Game controller
  if (controller_loop(inputs))
  {
    auto power = inputs[0] - inputs[1];
    auto steer = - inputs[3];

    if (abs(power) < dead_zone) {
      power = 0;
    }

    if (abs(steer) < dead_zone) {
      steer = 0;
    }

    left_speed = constrain(power - steer, -255, 255);
    right_speed = constrain(power + steer, -255, 255);
  }

  // ESP-NOW
  if (enow_receive(inputs))
  {
    
  }

  // SBUS 
#ifdef INPUT_SBUS
  if (sbus_rx.Read())
  {
    sbus_data = sbus_rx.data();

    for (uint8_t i = 0; i < ch_max_count; i++)
    {
      sbus_values.setValue(i, percentage(sbus_data.ch[i]));
      //inputs[i] = sbus_data[i];
    }

    left_speed = map(sbus_data.ch[2], ch_min_value, ch_max_value, -255, 255);
    right_speed = map(sbus_data.ch[1], ch_min_value, ch_max_value, 255, -255);
  }
  else
  {
    sbus_values.clearValues();
  }
#endif

  if (RF24_IsReceived())
  {
    for (uint8_t i=0; i<ch_count; i++)
    {
      nrf42_values.setValue(i, received.channels[i].value);
    }

    auto ch_left = received.channels[5].value;
    auto ch_right = received.channels[3].value;

    left_speed = map(ch_left, ch_min_value, ch_max_value, 255, -255);
    right_speed = map(ch_right, ch_min_value, ch_max_value, 255, -255);
  }
  else
  {
    nrf42_values.clearValues();
  }

  // Power
  if (ina219_output_connected && ina219_input_connected)
  {
    //auto shunt_voltage = ina219_output.getShuntVoltage_mV();
    auto bus_voltage = ina219_output.getBusVoltage_V();
    auto current_mA = ina219_output.getCurrent_mA();
    auto power_mW = ina219_output.getPower_mW();
    //auto load_voltage = bus_voltage + (shunt_voltage / 1000);

    power_values.setValue(0, bus_voltage);
    power_values.setValue(1, current_mA);
    power_values.setValue(2, power_mW);

    // power_values.setText(0, "%.2f v", bus_voltage);
    // power_values.setText(1, "%.2f mA", current_mA);
    // power_values.setText(2, "%.2f mW", power_mW);
  }
  else
  {
    power_values.clearValues();
  }

  // Encoder
  for (int8_t i = 0; i < 4; i++) {
    if (motor_driver_connected) {  
      encoder_values.setValue(i, motor_read_encoder(i));
    } else {
      encoder_values.clearValue(i);
    }
  }

  // Motor
  motor_loop(left_speed, right_speed);

  // Acc
  float temp = 0;
  float pitch = 0;
  float roll = 0;
  float yaw = 0;

  if (imu_get_ahrs(pitch, roll, yaw, temp)) 
  {
    acc_values.setValue(0, yaw);
    acc_values.setValue(1, pitch);
    acc_values.setValue(2, roll);
  }
}
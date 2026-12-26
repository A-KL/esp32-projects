#pragma once

#include <Adafruit_INA219.h>

static bool ina219_output_connected = false;
static bool ina219_input_connected = false;

static Adafruit_INA219 ina219_output(INA219_ADDRESS);
static Adafruit_INA219 ina219_input(INA219_ADDRESS + 1);

void power_init()
{
  ina219_output_connected = ina219_output.begin();
  ina219_input_connected = ina219_input.begin();

  if (!ina219_output_connected) {
    log_i("Failed to find output INA219 chip");
  }

  if (!ina219_input_connected) {
    log_i("Failed to find input INA219 chip");
  }
}

void power_loop()
{

}
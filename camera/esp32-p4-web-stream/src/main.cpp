#include <Arduino.h>

#include "storage.h"
#include "wifi_setup.h"
#include "web.h"
#include "web_stream.h"
#include "mpu.h"

void setup()
{
  Serial.begin(115200);

  while (!Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ))
  {
    log_e("I2C bus init failed");
    delay(1000);
  }
  log_i("I2C bus started on SDA %d, SCL %d", I2C_SDA_PIN, I2C_SCL_PIN);

  setupStorage();
  setupVideo();
  setupWiFi();
  setupDns();
  setupWebStreaming();
  setupWebServer();
}

void loop()
{
  loopWebServer();
  loopMpu();
}

#include <Arduino.h>

#include "storage.h"
#include "wifi_setup.h"
#include "web.h"
#include "web_stream.h"
#include "web_mpu.h"

void setup()
{
  Serial.begin(115200);

  while (!Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ))
  {
    log_e("I2C bus init failed");
    delay(1000);
  }

  setupStorage();   // web files -> PSRAM; no flash reads once the camera runs (storage.h)
  setupWiFi();
  setupDns();
  setupVideo();
  setupWebStreaming();
  setupWebServer();
}

void loop()
{
  loopMpu();
  loopWebServer();
  // loopWebMpu();
}

#include <Arduino.h>

#include "heap_hack.h"
#include "storage.h"
#include "motion.h"

#include "wifi_setup.h"
#include "web.h"
#include "web_socket.h"
#include "web_video.h"
#include "web_mpu.h"

void setup()
{
  Serial.begin(115200);

  while (!Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ))
  {
    log_e("I2C bus init failed");
    delay(1000);
  }

  setupServo();
  setupStorage();
  setupWiFi();
  setupDns();
  setupVideo();
  setupWebStreaming();
  setupWebServer();
  setupWebSocket();
}

void loop()
{
  loopMpu();
  loopWebServer();
  loopWebSocket();
  // loopWebMpu();
  delay(1);
}

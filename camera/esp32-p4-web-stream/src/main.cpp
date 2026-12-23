#include <Arduino.h>

#include "storage.h"
#include "wifi_setup.h"
#include "web.h"
#include "camera.h"

void setup()
{
  Serial.begin(115200);

  setupStorage();
  setupWiFi();
  setupDns();
  setupVideo();       // registers /mjpeg, must come before the static file handler
  setupWebServer();
}

void loop()
{
  loopWebServer();
  loopVideo();
}

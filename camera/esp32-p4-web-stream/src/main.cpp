#include <Arduino.h>

#include "storage.h"
#include "wifi_setup.h"
#include "camera.h"
#include "web.h"

void setup()
{
  Serial.begin(115200);

  setupStorage();
  setupWiFi();
  setupDns();
  setupWebServer();
  setupVideo();
}

void loop()
{
  loopWebServer();
  loopVideo();
}

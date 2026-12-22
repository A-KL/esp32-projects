#include <Arduino.h>

#include "web.h"
#include "storage.h"
#include "wifi_setup.h"

void setup()
{
  Serial.begin(115200);

  setupStorage();
  setupWiFi();
  setupDns();
  setupWebServer();
}

void loop()
{
  loopWebServer();
}

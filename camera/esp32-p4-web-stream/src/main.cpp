#include <Arduino.h>

#include "storage.h"
#include "wifi_setup.h"
#include "web.h"
#include "web_stream.h"

void setup()
{
  Serial.begin(115200);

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
}

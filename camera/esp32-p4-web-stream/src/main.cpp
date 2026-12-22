#include <Arduino.h>

#include "web.h"
#include "storage.h"

void setup()
{
  Serial.begin(115200);

  setupStorage();
  setupWiFi();
  setupWebServer();
}

void loop()
{
  loopWebServer();
}

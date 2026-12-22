#pragma once

#include <WiFi.h>
#include <ESPmDNS.h>

static void setupWiFi()
{
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  log_i("WiFi [Connecting '%s']", WIFI_SSID);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED)
  {
    delay(500);
    if (++attempts > 40)
    {
      log_e("WiFi [Failed. Reboot in 1s]");
      delay(1000);
      ESP.restart();
    }
  }

  log_i("WiFi [OK] http://%s", WiFi.localIP().toString().c_str());
}

static void setupDns(const char* name = "esp-video-driver")
{
  if (!MDNS.begin(name)) {
    log_e("Error setting up MDNS responder!");
    while(1) {
      delay(1000);
    }
  }

  // Add service to MDNS-SD
  MDNS.addService("_http", "_tcp", 80);
  log_i("mDNS responder started. Access your ESP32 at http://%s.local", name);
}
#pragma once

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>

// Contents of data/ are uploaded to the flash filesystem ("Upload Filesystem Image"),
// so data/wwwroot/index.html ends up at /wwwroot/index.html on LittleFS.
static const char *WWW_ROOT = "/wwwroot/";

WebServer server(80);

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

static void setupWebServer()
{
  // Serves files from LittleFS /wwwroot; directory requests fall back to index.html
  server.serveStatic("/", LittleFS, WWW_ROOT, "no-cache");

  server.onNotFound([]() {
    server.send(404, "text/plain", "Not found: " + server.uri());
  });

  server.begin();
  log_i("HTTP server started");
}

static void loopWebServer()
{
  server.handleClient();
  delay(1);
}
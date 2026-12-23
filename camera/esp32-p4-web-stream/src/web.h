#pragma once

#include <WebServer.h>
#include <WebSocketsServer.h>
#include <LittleFS.h>

// Contents of data/ are uploaded to the flash filesystem ("Upload Filesystem Image"),
// so data/wwwroot/index.html ends up at /wwwroot/index.html on LittleFS.
static const char *WWW_ROOT = "/wwwroot/";

WebServer server(80);
WebSocketsServer webSocket(81);

static void onWebSocketEvent(uint8_t client, WStype_t type, uint8_t *payload, size_t length)
{
  switch (type)
  {
    case WStype_CONNECTED:
      log_i("WebSocket #%u connected from %s", client, webSocket.remoteIP(client).toString().c_str());
      break;
    case WStype_DISCONNECTED:
      log_i("WebSocket #%u disconnected", client);
      break;
    case WStype_TEXT:
      // Joystick state as JSON: {"axes":[...],"buttons":[...],"dpad":[x,y]} (dpad only for hat-switch gamepads, -1/0/1)
      log_i("Joystick #%u: %.*s", client, (int)length, (const char *)payload);
      break;
    default:
      break;
  }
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

  webSocket.begin();
  webSocket.onEvent(onWebSocketEvent);
  log_i("WebSocket server started on port 81");
}

static void loopWebServer()
{
  server.handleClient();
  webSocket.loop();
  delay(1);
}
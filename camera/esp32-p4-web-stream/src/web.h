#pragma once

#include <WebServer.h>
#include <WebSocketsServer.h>

#include "storage.h"

#define WEB_ROOT "/wwwroot"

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
      // JSON from the page:
      //   gamepad:         {"axes":[...],"buttons":[...],"dpad":[x,y]} (dpad only for hat-switch gamepads, -1/0/1)
      //   on-screen sticks: {"axes":[lx,ly,rx,ry]} (-1..1, right positive, up negative, a stick's pair is 0,0 on release)
      log_i("Control #%u: %.*s", client, (int)length, (const char *)payload);
      break;
    default:
      break;
  }
}

static void setupWebServer()
{
  // Routes are matched in registration order and the catch-all static handler below matches
  // every path, so endpoints like /mjpeg must be registered (setupVideo) before this is called.
  server.serveStatic("/", WebFS, WEB_ROOT "/index.html", "no-cache");   // exact "/" (the default would be index.htm)

  // WebServer's MIME table has no .wasm; the right type lets the browser compile it while downloading
  server.on("/broadway/avc.wasm", HTTP_GET, []() {
    File f = WebFS.open(WEB_ROOT "/broadway/avc.wasm", "r");
    if (!f)
    {
      server.send(404, "text/plain", "Not found");
      return;
    }
    server.sendHeader("Cache-Control", "max-age=86400");
    server.streamFile(f, "application/wasm");
    f.close();
  });

  server.serveStatic("/", WebFS, WEB_ROOT "/", "no-cache");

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
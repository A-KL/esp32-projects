#pragma once

#include <WebServer.h>
#include "storage.h"

#define WEB_ROOT "/wwwroot"

WebServer server(80);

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
}

static void loopWebServer()
{
  server.handleClient();
}
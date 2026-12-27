#pragma once

#include <map>

#include <WebServer.h>
#include <WebSocketsServer.h>

#include "storage.h"

WebServer server(80);
WebSocketsServer webSocket(81);

static std::map<const char*, const char*> types = { 
  { ".html", "text/html" },
  { ".js", "application/javascript" },
  { ".css", "text/css" },
  { ".wasm", "application/wasm" },    // lets the browser compile it while downloading
  { ".woff2", "font/woff2" },
  { ".txt", "text/plain" },
};

static const char *findContentType(const String &uri)
{
  for (auto &t : types)
  {
    if (uri.endsWith(t.first))
    {
      return t.second;
    }
  }
  return "application/octet-stream";
}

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

// avc.wasm is big and never changes; the rest is revalidated so edits show up
static void sendCacheHeader(const String &uri)
{
  server.sendHeader("Cache-Control", uri.endsWith(".wasm") ? "max-age=86400" : "no-cache");
}

static void sendNotFound()
{
  server.send(404, "text/plain", "Not found: " + server.uri());
}

static void sendFile(const String& uri)
{
  // Web files never come from the internal flash once the camera runs (see storage.h).
  // Routes registered with server.on() (/mjpeg, /h264) are matched before onNotFound.
  if (sdWebRoot)
  {
    File f = SD_MMC.open(WEB_ROOT + uri, FILE_READ);
    if (!f || f.isDirectory())
    {
      sendNotFound();
      return;
    }
    sendCacheHeader(uri);
    server.streamFile(f, findContentType(uri));
    f.close();
  }
  else
  {
    for (const file_t &file : files)
    {
      if (file.path.compareTo(uri) == 0) {
        sendCacheHeader(file.path);
        server.send_P(200, findContentType(file.path), (PGM_P)file.data, file.size);
      }
    }
    sendNotFound();
    return;
  }
}

static void handleFiles()
{
  String uri = server.uri();
  if (uri.endsWith("/"))
  {
    uri += "index.html";
  }
  if (server.method() != HTTP_GET || uri.indexOf("..") >= 0)
  {
    sendNotFound();
    return;
  }

  sendFile(uri);
}

static void setupWebServer()
{
  // Routes are matched in registration order and the catch-all static handler below matches
  // every path, so endpoints like /mjpeg must be registered (setupVideo) before this is called.
  server.serveStatic("/", WebFS, "/index.html", "no-cache");   // exact "/" (the default would be index.htm)

  // WebServer's MIME table has no .wasm; the right type lets the browser compile it while downloading
  server.on("/broadway/avc.wasm", HTTP_GET, []() {
    File f = WebFS.open("/broadway/avc.wasm", "r");
    if (!f)
    {
      server.send(404, "text/plain", "Not found");
      return;
    }
    server.sendHeader("Cache-Control", "max-age=86400");
    server.streamFile(f, "application/wasm");
    f.close();
  });

  server.serveStatic("/", WebFS, "/", "no-cache");

  server.onNotFound([]() {
    server.send(404, "text/plain", "Not found: " + server.uri());
  });

  server.begin();
  log_i("HTTP server started");

  webSocket.begin();
  webSocket.onEvent(onWebSocketEvent);
  log_i("WebSocket server started on port 81");

  // server.onNotFound(handleFiles);
  // server.begin();
  // log_i("HTTP server started");

  // webSocket.begin();
  // webSocket.onEvent(onWebSocketEvent);
  // log_i("WebSocket server started on port 81");
}

static void loopWebServer()
{
  server.handleClient();
  webSocket.loop();
  delay(1);
}
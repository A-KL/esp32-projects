#pragma once

#include <WebSocketsServer.h>
#include <ArduinoJson.h>

WebSocketsServer webSocket(81);

// WebSocket client #0 is the admin: its page enables the on-screen sticks and the board
// forwards its control messages to every other page. All other clients are guests.
#define WS_ADMIN 0

// Sends a text frame to every connected client except one
static void broadcastEvent(uint8_t except, const char *msg, size_t length)
{
  for (uint8_t i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++)
  {
    if (i != except && webSocket.clientIsConnected(i))
    {
      webSocket.sendTXT(i, msg, length);
    }
  }
}

static long fmap(float x, float in_min, float in_max, long out_min, long out_max) {
  const float run = in_max - in_min;
  if (run == 0) {
    log_e("fmap(): Invalid input range, min == max");
    return -1;  // AVR returns -1, SAM returns 0
  }
  const long rise = out_max - out_min;
  const float delta = x - in_min;
  return (delta * rise) / run + out_min;
}

static void onWebInputEvent(JsonDocument& doc)
{
    // Missing values become 0; extra gamepad axes are ignored
    JsonArrayConst axes = doc["axes"];
    if (axes)
    {
      float axis_lx = axes[0] | 0.0f;
      float axis_ly = axes[1] | 0.0f;
      float axis_rx = axes[2] | 0.0f;
      float axis_ry = axes[3] | 0.0f;
      log_d("Axes: %.2f %.2f %.2f %.2f", axis_lx, axis_ly, axis_rx, axis_ry);

      camera_servo.write_angle(fmap(axis_ly, -1, 1, 0, 180), 180);
    }
}

static void onWebSocketEvent(uint8_t client, WStype_t type, uint8_t *payload, size_t length)
{
  const bool admin = client == WS_ADMIN;

  switch (type)
  {
    case WStype_CONNECTED:
    {
      log_i("WebSocket #%u connected from %s (%s)", 
        client, 
        webSocket.remoteIP(client).toString().c_str(),
        admin ? "admin" : "guest");

      // Enable some controls
      webSocket.sendTXT(client, admin ? "{\"role\":\"admin\"}" : "{\"role\":\"guest\"}");
      break;
    }
    case WStype_DISCONNECTED:
      log_i("WebSocket #%u disconnected", client);
      if (admin)
      {
        // Centre the sticks on the guests' pages
        static const char axes[] = "{\"axes\":[0,0,0,0]}";
        broadcastEvent(WS_ADMIN, axes, sizeof(axes) - 1);
      }
      break;
    case WStype_TEXT:
      // JSON from the page:
      //   gamepad:          {"axes":[...],"buttons":[...],"dpad":[x,y]} (dpad only for hat-switch gamepads, -1/0/1)
      //   on-screen sticks: {"axes":[lx,ly,rx,ry]} (-1..1, right positive, up negative, a stick's pair is 0,0 on release)
      if (!admin) { // guests can't control  
        break;   
      }

      {
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, payload, length);
        if (err) {
          log_w("Bad control JSON: %s", err.c_str());
          break;
        }

        onWebInputEvent(doc);
      }
      broadcastEvent(WS_ADMIN, (const char *)payload, length);
      break;

    default:
      break;
  }
}

static void setupWebSocket()
{
  webSocket.begin();
  webSocket.onEvent(onWebSocketEvent);
  
  log_i("WebSocket server started on port 81");
}

static void loopWebSocket()
{
  webSocket.loop();
}
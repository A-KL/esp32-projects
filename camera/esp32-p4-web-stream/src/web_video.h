#pragma once

// Camera -> hardware encoders -> HTTP streams:
//   JPEG  -> MJPEG stream on http://<board>/mjpeg
//   H.264 -> raw Annex-B byte stream on http://<board>/h264 (decoded in the browser by Broadway)

#include <Arduino.h>
#include <WiFi.h>
#include <atomic>

#include "esp_heap_caps.h"

#if defined(VIDEO_ENABLED) and (VIDEO_ENABLED==1)

#include "camera.h"
#include "mjpeg_enc.h"
#include "h264_enc.h"

#define CAMERA_MAX_CLIENTS    3   // per stream type

static const char *MJPEG_BOUNDARY = "mjpegframe";

static camera_t camera;
static mjpeg_enc_t mjpeg_context;
static h264_enc_t h264_context;

static std::atomic<int> mjpegClients{0};
static std::atomic<int> h264Clients{0};

static void captureTask(void *)
{
  uint32_t frameCounter = 0;

  while (true)
  {
    camera_frame_t frame;
    if (!getCameraFrame(camera, frame))
    {
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }

    frameCounter++;

    // Frames are always dequeued; each encoder only runs while its stream has viewers
    if (frame.complete && h264_context.encoder && h264Clients.load() > 0 && frameCounter % h264_context.frameSkip == 0)
    {
      encodeH264(frame.data, frame.size, h264_context);
    }

    if (frame.complete && mjpegClients.load() > 0)
    {
      encodeMJpeg(frame.data, frame.size, mjpeg_context);
    }

    releaseCameraFrame(camera, frame);
  }
}

// One task per /mjpeg client: sends each new frame as a multipart part
static void mjpegStreamTask(void *arg)
{
  WiFiClient *client = (WiFiClient *)arg;
  uint8_t *local = (uint8_t *)heap_caps_malloc(mjpeg_context.frameCapacity, MALLOC_CAP_SPIRAM);
  uint32_t lastSeq = 0;
  char header[128];

  if (local)
  {
    client->printf("HTTP/1.1 200 OK\r\n"
                   "Content-Type: multipart/x-mixed-replace; boundary=%s\r\n"
                   "Cache-Control: no-cache, no-store\r\n"
                   "Access-Control-Allow-Origin: *\r\n"
                   "Connection: close\r\n\r\n", MJPEG_BOUNDARY);

    while (client->connected())
    {
      size_t size = copyLatestMJpeg(mjpeg_context, local, lastSeq);

      if (size == 0)
      {
        vTaskDelay(pdMS_TO_TICKS(5));
        continue;
      }

      int len = snprintf(header, sizeof(header),
                         "--%s\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
                         MJPEG_BOUNDARY, (unsigned)size);
      if (client->write((const uint8_t *)header, len) != (size_t)len ||
          client->write(local, size) != size ||
          client->write((const uint8_t *)"\r\n", 2) != 2)
      {
        break;
      }
    }
  }
  else
  {
    log_e("Out of memory for MJPEG client");
  }

  log_i("MJPEG client %s disconnected", client->remoteIP().toString().c_str());
  client->stop();
  delete client;
  free(local);
  mjpegClients--;
  vTaskDelete(NULL);
}

// One task per /h264 client: sends the encoded access units in order as a raw Annex-B stream.
// A client starts at an IDR frame; if it falls behind the ring, it skips ahead to the next IDR.
static void h264StreamTask(void *arg)
{
  auto *client = (WiFiClient*) arg;
  uint8_t *local = (uint8_t *)heap_caps_malloc(H264_SLOT_SIZE + H264_HEADER_MAX, MALLOC_CAP_SPIRAM);
  uint32_t next = 0;        // next sequence number to send, 0 = waiting for an IDR

  if (local)
  {
    client->print("HTTP/1.1 200 OK\r\n"
                  "Content-Type: video/h264\r\n"
                  "Cache-Control: no-cache, no-store\r\n"
                  "Access-Control-Allow-Origin: *\r\n"
                  "Connection: close\r\n\r\n");

    h264_context.idrRequested = true;   // start the new client without waiting for the next GOP

    while (client->connected())
    {
      bool resynced;
      uint32_t size = readNextH264(h264_context, local, next, resynced);
      if (resynced)
      {
        log_w("H.264 client %s fell behind, resyncing", client->remoteIP().toString().c_str());
      }

      if (size == 0)
      {
        vTaskDelay(pdMS_TO_TICKS(5));
        continue;
      }
      if (client->write(local, size) != size)
      {
        break;
      }
    }
  }
  else
  {
    log_e("Out of memory for H.264 client");
  }

  log_i("H.264 client %s disconnected", client->remoteIP().toString().c_str());
  client->stop();
  delete client;
  free(local);
  h264Clients--;
  vTaskDelete(NULL);
}



// 
// Hands the current connection over to a dedicated task so the web server loop is not blocked
//
static void startStreamClient(const char *name, std::atomic<int> &clients, TaskFunction_t task, bool available)
{
  if (!available)
  {
    server.send(503, "text/plain", "Camera not available");
    return;
  }

  #if defined(VIDEO_ENABLED) and (VIDEO_ENABLED==1)

  if (clients.load() >= CAMERA_MAX_CLIENTS)
  {
    server.send(503, "text/plain", "Too many stream clients");
    return;
  }

  auto *client = new WiFiClient(server.client());

  log_i("%s client %s connected", name, client->remoteIP().toString().c_str());

  clients++;

  if (xTaskCreate(task, name, 4096, client, 2, NULL) != pdPASS)
  {
    clients--;
    delete client;
    server.send(500, "text/plain", "Failed to start stream");
  }
  #endif
}

static void handleMjpeg()
{
  startStreamClient("MJPEG", mjpegClients, mjpegStreamTask, camera.fd >= 0);
}

static void handleH264()
{
  startStreamClient("H.264", h264Clients, h264StreamTask, camera.fd >= 0 && h264_context.encoder);
}

static void setupWebStreaming()
{
  server.on("/mjpeg", HTTP_GET, handleMjpeg);
  server.on("/h264", HTTP_GET, handleH264);
}


static void setupVideo()
{
  if (!initVideoSubsystem())
  {
    log_e("Video init failed");
    return;
  }

  if (!openCamera(ESP_VIDEO_MIPI_CSI_DEVICE_NAME, camera))
  {
    log_e("Camera init failed");
    return;
  }

  if (!initMJpegEncoder(camera.config, mjpeg_context))
  {
    closeCamera(camera);
    return;
  }

  if (!initH264Encoder(camera.config, h264_context))
  {
    h264_context.encoder = nullptr;       // /h264 disabled, /mjpeg keeps working
  }

  // Start capturing now and keep it running (frames are only encoded while someone watches).
  if (!startCamera(camera))
  {
    log_e("Camera start failed, streams disabled");
    closeCamera(camera);
    return;
  }

  xTaskCreate(captureTask, "camera", 4096, NULL, 5, NULL);

  log_i("Camera streaming: MJPEG at /mjpeg%s", h264_context.encoder ? ", H.264 at /h264" : "");
}

#else

static void handleCameraDisabled()
{
    server.send(503, "text/plain", "Camera disabled");
}

static void setupWebStreaming()
{
  server.on("/mjpeg", HTTP_GET, handleCameraDisabled);
  server.on("/h264", HTTP_GET, handleCameraDisabled);
}

static void setupVideo()
{
}

#endif
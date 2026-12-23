#pragma once

// MIPI-CSI camera -> hardware JPEG encoder -> MJPEG stream on http://<board>/mjpeg
// Ported from waveshareteam/ESP32-P4-Platform examples/esp-idf/17_simple_video_server.
// Sensor support (OV5647, SC2336, ...) and the ISP pipeline come from the esp_video
// component that is prebuilt into the Arduino core for ESP32-P4.

#include <Arduino.h>
#include <WiFi.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <atomic>

#include "linux/videodev2.h"
#include "esp_video_init.h"
#include "esp_video_device.h"
#include "driver/jpeg_encode.h"
#include "esp_heap_caps.h"

// Camera connector pins (Waveshare ESP32-P4-WIFI6-DB: SCCB on the shared I2C bus GPIO7/GPIO8, RESET/PWDN/XCLK not connected)
#define CAMERA_SCCB_I2C_PORT  0
#define CAMERA_SCCB_SCL_PIN   GPIO_NUM_8
#define CAMERA_SCCB_SDA_PIN   GPIO_NUM_7
#define CAMERA_SCCB_FREQ      100000
#define CAMERA_RESET_PIN      GPIO_NUM_NC
#define CAMERA_PWDN_PIN       GPIO_NUM_NC

#define CAMERA_BUFFER_COUNT   2
#define CAMERA_JPEG_QUALITY   80
#define CAMERA_QUIET_DETECT   1   // hide errors from drivers of sensors that are not connected
#define CAMERA_MAX_CLIENTS    3

static const char *MJPEG_BOUNDARY = "mjpegframe";

struct video_state_t
{
  int fd = -1;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t pixelFormat = 0;
  uint32_t frameRate = 0;
  uint8_t *buffers[CAMERA_BUFFER_COUNT] = {};

  jpeg_encoder_handle_t encoder = nullptr;
  jpeg_encode_cfg_t encodeConfig = {};
  uint8_t *encodeBuf = nullptr;     // hardware encoder output
  size_t encodeBufSize = 0;

  // Latest encoded frame, shared with the streaming tasks
  SemaphoreHandle_t frameMutex = nullptr;
  uint8_t *frame = nullptr;
  size_t frameSize = 0;
  size_t frameCapacity = 0;
  uint32_t frameSeq = 0;

  std::atomic<int> clients{0};
};

static video_state_t video;

// STREAMON creates the MIPI-CSI controller with heap_caps_calloc(MALLOC_CAP_DEFAULT), and its
// DMA callback context must be in internal RAM. The Arduino core adds PSRAM to the heap at
// runtime, which puts it first in the allocator's search order, so MALLOC_CAP_DEFAULT
// allocations land in PSRAM and the CSI driver refuses to start ("user context not in internal RAM").
// heap_caps_calloc is wrapped (-Wl,--wrap=heap_caps_calloc in platformio.ini) so that while
// the camera starts, MALLOC_CAP_DEFAULT requests try internal RAM first.
static volatile bool s_preferInternalDefaultAlloc = false;

extern "C" void *__real_heap_caps_calloc(size_t n, size_t size, uint32_t caps);

extern "C" void *__wrap_heap_caps_calloc(size_t n, size_t size, uint32_t caps)
{
  if (s_preferInternalDefaultAlloc && caps == MALLOC_CAP_DEFAULT)
  {
    void *p = __real_heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (p)
    {
      return p;
    }
  }
  return __real_heap_caps_calloc(n, size, caps);
}

static const char* fourccToStr(uint32_t f, char *out)
{
  out[0] = f & 0xff; out[1] = (f >> 8) & 0xff; out[2] = (f >> 16) & 0xff; out[3] = (f >> 24) & 0xff; out[4] = 0;
  return out;
}

static bool initVideoSubsystem()
{
  static esp_video_init_csi_config_t csiConfig = {};
  csiConfig.sccb_config.init_sccb = true;
  csiConfig.sccb_config.i2c_config.port = CAMERA_SCCB_I2C_PORT;
  csiConfig.sccb_config.i2c_config.scl_pin = CAMERA_SCCB_SCL_PIN;
  csiConfig.sccb_config.i2c_config.sda_pin = CAMERA_SCCB_SDA_PIN;
  csiConfig.sccb_config.freq = CAMERA_SCCB_FREQ;
  csiConfig.reset_pin = CAMERA_RESET_PIN;
  csiConfig.pwdn_pin = CAMERA_PWDN_PIN;

  static esp_video_init_config_t camConfig = {};
  camConfig.csi = &csiConfig;

#if CAMERA_QUIET_DETECT
  // esp_video_init() probes every sensor driver built into the core until one answers,
  // and each non-matching driver logs errors. Mute them while probing.
  static const char *probeTags[] = {
    "sccb", "sccb_i2c", "esp_video_init", "imx500", "gc2145", "mira220", "os02n10", "os04c10",
    "ov2710", "ov5640", "ov5645", "ov9281", "sc035hgs", "sc202cs", "sc2336", "sti2250",
    "pivariety", "imx219", "imx708",
  };
  esp_log_level_t savedLevels[sizeof(probeTags) / sizeof(probeTags[0])];
  for (size_t i = 0; i < sizeof(probeTags) / sizeof(probeTags[0]); i++)
  {
    savedLevels[i] = esp_log_level_get(probeTags[i]);
    esp_log_level_set(probeTags[i], ESP_LOG_NONE);
  }
#endif

  esp_err_t err = esp_video_init(&camConfig);

#if CAMERA_QUIET_DETECT
  for (size_t i = 0; i < sizeof(probeTags) / sizeof(probeTags[0]); i++)
  {
    esp_log_level_set(probeTags[i], savedLevels[i]);
  }
#endif

  if (err != ESP_OK)
  {
    log_e("esp_video_init failed: %s (set CAMERA_QUIET_DETECT to 0 to see sensor probe errors)", esp_err_to_name(err));
    return false;
  }
  log_i("Camera sensor detected");
  return true;
}

static bool initEncoder()
{
  jpeg_encode_cfg_t &cfg = video.encodeConfig;
  cfg.width = video.width;
  cfg.height = video.height;
  cfg.image_quality = CAMERA_JPEG_QUALITY;

  size_t srcSize;
  switch (video.pixelFormat)
  {
    case V4L2_PIX_FMT_SBGGR8:   // raw8 treated as grayscale
    case V4L2_PIX_FMT_GREY:
      cfg.src_type = JPEG_ENCODE_IN_FORMAT_GRAY;
      cfg.sub_sample = JPEG_DOWN_SAMPLING_GRAY;
      srcSize = video.width * video.height;
      break;
    case V4L2_PIX_FMT_RGB565:
      cfg.src_type = JPEG_ENCODE_IN_FORMAT_RGB565;
      cfg.sub_sample = JPEG_DOWN_SAMPLING_YUV422;
      srcSize = video.width * video.height * 2;
      break;
    case V4L2_PIX_FMT_RGB24:
      cfg.src_type = JPEG_ENCODE_IN_FORMAT_RGB888;
      cfg.sub_sample = JPEG_DOWN_SAMPLING_YUV444;
      srcSize = video.width * video.height * 3;
      break;
    case V4L2_PIX_FMT_UYVY:
      cfg.src_type = JPEG_ENCODE_IN_FORMAT_YUV422;
      cfg.sub_sample = JPEG_DOWN_SAMPLING_YUV422;
      srcSize = video.width * video.height * 2;
      break;
#if CONFIG_ESP32P4_REV_MIN_FULL >= 300
    case V4L2_PIX_FMT_YUV420:
      cfg.src_type = JPEG_ENCODE_IN_FORMAT_YUV420;
      cfg.sub_sample = JPEG_DOWN_SAMPLING_YUV420;
      srcSize = video.width * video.height * 3 / 2;
      break;
#endif
    default:
    {
      char s[5];
      log_e("Unsupported pixel format for JPEG encoder: %s", fourccToStr(video.pixelFormat, s));
      return false;
    }
  }

  jpeg_encode_engine_cfg_t engineConfig = {};
  engineConfig.timeout_ms = 5000;
  esp_err_t err = jpeg_new_encoder_engine(&engineConfig, &video.encoder);
  if (err != ESP_OK)
  {
    log_e("jpeg_new_encoder_engine failed: %s", esp_err_to_name(err));
    return false;
  }

  jpeg_encode_memory_alloc_cfg_t memConfig = {};
  memConfig.buffer_direction = JPEG_ENC_ALLOC_OUTPUT_BUFFER;
  video.encodeBuf = (uint8_t *)jpeg_alloc_encoder_mem(srcSize * 3 / 4, &memConfig, &video.encodeBufSize);
  if (!video.encodeBuf)
  {
    log_e("Failed to allocate JPEG output buffer");
    return false;
  }
  return true;
}

static bool openCamera(const char *device)
{
  int fd = open(device, O_RDWR);
  if (fd < 0)
  {
    log_e("Failed to open %s", device);
    return false;
  }

  v4l2_format format = {};
  format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  if (ioctl(fd, VIDIOC_G_FMT, &format) != 0)
  {
    log_e("VIDIOC_G_FMT failed");
    close(fd);
    return false;
  }

  // The hardware JPEG encoder needs little-endian RGB565
  if (format.fmt.pix.pixelformat == V4L2_PIX_FMT_RGB565X)
  {
    format.fmt.pix.pixelformat = V4L2_PIX_FMT_RGB565;
    if (ioctl(fd, VIDIOC_S_FMT, &format) != 0)
    {
      log_e("VIDIOC_S_FMT (RGB565) failed");
      close(fd);
      return false;
    }
  }

  v4l2_streamparm sparm = {};
  sparm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  if (ioctl(fd, VIDIOC_G_PARM, &sparm) == 0 && sparm.parm.capture.timeperframe.numerator)
  {
    video.frameRate = sparm.parm.capture.timeperframe.denominator / sparm.parm.capture.timeperframe.numerator;
  }

  v4l2_requestbuffers req = {};
  req.count = CAMERA_BUFFER_COUNT;
  req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  req.memory = V4L2_MEMORY_MMAP;
  if (ioctl(fd, VIDIOC_REQBUFS, &req) != 0)
  {
    log_e("VIDIOC_REQBUFS failed");
    close(fd);
    return false;
  }

  for (int i = 0; i < CAMERA_BUFFER_COUNT; i++)
  {
    v4l2_buffer buf = {};
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    buf.index = i;
    if (ioctl(fd, VIDIOC_QUERYBUF, &buf) != 0)
    {
      log_e("VIDIOC_QUERYBUF failed");
      close(fd);
      return false;
    }

    video.buffers[i] = (uint8_t *)mmap(NULL, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, buf.m.offset);
    if (video.buffers[i] == MAP_FAILED)
    {
      log_e("mmap failed");
      close(fd);
      return false;
    }

    if (ioctl(fd, VIDIOC_QBUF, &buf) != 0)
    {
      log_e("VIDIOC_QBUF failed");
      close(fd);
      return false;
    }
  }

  video.fd = fd;
  video.width = format.fmt.pix.width;
  video.height = format.fmt.pix.height;
  video.pixelFormat = format.fmt.pix.pixelformat;

  char s[5];
  log_i("Camera %s: %ux%u %s @ %u fps", device, video.width, video.height,
        fourccToStr(video.pixelFormat, s), video.frameRate);
  return true;
}

// Captures frames, JPEG-encodes them and publishes the latest one while anyone is watching
static void captureTask(void *)
{
  while (true)
  {
    v4l2_buffer buf = {};
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    if (ioctl(video.fd, VIDIOC_DQBUF, &buf) != 0)
    {
      log_e("VIDIOC_DQBUF failed");
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }

    // Frames are always dequeued; they are only encoded while someone is watching
    if ((buf.flags & V4L2_BUF_FLAG_DONE) && video.clients.load() > 0)
    {
      const uint8_t *jpeg = nullptr;
      uint32_t jpegSize = 0;

      if (video.pixelFormat == V4L2_PIX_FMT_JPEG)
      {
        jpeg = video.buffers[buf.index];
        jpegSize = buf.bytesused;
      }
      else
      {
        esp_err_t err = jpeg_encoder_process(video.encoder, &video.encodeConfig,
                                             video.buffers[buf.index], buf.bytesused,
                                             video.encodeBuf, video.encodeBufSize, &jpegSize);
        if (err == ESP_OK)
        {
          jpeg = video.encodeBuf;
        }
        else
        {
          log_e("JPEG encode failed: %s", esp_err_to_name(err));
        }
      }

      if (jpeg && jpegSize <= video.frameCapacity)
      {
        xSemaphoreTake(video.frameMutex, portMAX_DELAY);
        memcpy(video.frame, jpeg, jpegSize);
        video.frameSize = jpegSize;
        video.frameSeq++;
        xSemaphoreGive(video.frameMutex);
      }
    }

    ioctl(video.fd, VIDIOC_QBUF, &buf);
  }
}

// One task per /mjpeg client: sends each new frame as a multipart part
static void streamTask(void *arg)
{
  WiFiClient *client = (WiFiClient *)arg;
  uint8_t *local = (uint8_t *)heap_caps_malloc(video.frameCapacity, MALLOC_CAP_SPIRAM);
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
      size_t size = 0;
      xSemaphoreTake(video.frameMutex, portMAX_DELAY);
      if (video.frameSeq != lastSeq && video.frameSize > 0)
      {
        memcpy(local, video.frame, video.frameSize);
        size = video.frameSize;
        lastSeq = video.frameSeq;
      }
      xSemaphoreGive(video.frameMutex);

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
  video.clients--;
  vTaskDelete(NULL);
}

static void handleMjpeg()
{
  if (video.fd < 0)
  {
    server.send(503, "text/plain", "Camera not available");
    return;
  }
  if (video.clients.load() >= CAMERA_MAX_CLIENTS)
  {
    server.send(503, "text/plain", "Too many stream clients");
    return;
  }

  // Hand the connection over to a dedicated task so the web server loop is not blocked
  WiFiClient *client = new WiFiClient(server.client());
  log_i("MJPEG client %s connected", client->remoteIP().toString().c_str());

  video.clients++;
  if (xTaskCreate(streamTask, "mjpeg", 4096, client, 2, NULL) != pdPASS)
  {
    video.clients--;
    delete client;
    server.send(500, "text/plain", "Failed to start stream");
  }
}

static void setupVideo()
{
  server.on("/mjpeg", HTTP_GET, handleMjpeg);

  if (!initVideoSubsystem() || !openCamera(ESP_VIDEO_MIPI_CSI_DEVICE_NAME))
  {
    log_e("Camera init failed, /mjpeg disabled");
    return;
  }

  if (video.pixelFormat != V4L2_PIX_FMT_JPEG && !initEncoder())
  {
    close(video.fd);
    video.fd = -1;
    return;
  }

  video.frameCapacity = video.pixelFormat == V4L2_PIX_FMT_JPEG
                            ? video.width * video.height * 2
                            : video.encodeBufSize;
  video.frame = (uint8_t *)heap_caps_malloc(video.frameCapacity, MALLOC_CAP_SPIRAM);
  video.frameMutex = xSemaphoreCreateMutex();
  if (!video.frame || !video.frameMutex)
  {
    log_e("Out of memory for frame buffer");
    close(video.fd);
    video.fd = -1;
    return;
  }

  // Start streaming now and keep it running (frames are only encoded while someone watches).
  int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  s_preferInternalDefaultAlloc = true;
  int ret = ioctl(video.fd, VIDIOC_STREAMON, &type);
  s_preferInternalDefaultAlloc = false;
  if (ret != 0)
  {
    log_e("VIDIOC_STREAMON failed, /mjpeg disabled");
    close(video.fd);
    video.fd = -1;
    return;
  }

  xTaskCreate(captureTask, "camera", 4096, NULL, 5, NULL);
  log_i("Camera streaming, MJPEG available at /mjpeg");
}

static void loopVideo()
{
}

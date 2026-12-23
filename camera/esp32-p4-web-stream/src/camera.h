#pragma once

// MIPI-CSI camera -> hardware encoders:
//   JPEG  -> MJPEG stream on http://<board>/mjpeg
//   H.264 -> raw Annex-B byte stream on http://<board>/h264 (decoded in the browser by Broadway)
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
#include "esp_h264_enc_single_hw.h"
extern "C" {
#include "esp_h264_alloc.h"    // header has no extern "C" guard
}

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
#define CAMERA_MAX_CLIENTS    3   // per stream type

// H.264 (Baseline profile from the P4 hardware encoder, which is what Broadway can decode)
#define H264_FPS              25        // camera frames are dropped down to about this rate
#define H264_BITRATE          3000000   // bits per second
#define H264_QP_MIN           25
#define H264_QP_MAX           35
#define H264_RING_SLOTS       8         // encoded frames kept for slow clients
#define H264_SLOT_SIZE        (256 * 1024)
#define H264_HEADER_MAX       256       // cached SPS + PPS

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

  std::atomic<int> clients{0};     // MJPEG clients
};

struct h264_state_t
{
  esp_h264_enc_handle_t encoder = nullptr;
  esp_h264_enc_param_hw_handle_t param = nullptr;
  uint8_t *outBuf = nullptr;
  uint32_t outBufSize = 0;
  uint32_t frameSkip = 1;           // encode every Nth camera frame

  // Ring of encoded access units; frame with sequence number n lives in slot n % H264_RING_SLOTS
  SemaphoreHandle_t mutex = nullptr;
  uint8_t *slots[H264_RING_SLOTS] = {};
  uint32_t slotSize[H264_RING_SLOTS] = {};
  uint32_t slotSeq[H264_RING_SLOTS] = {};
  bool slotIdr[H264_RING_SLOTS] = {};
  uint32_t seq = 0;                 // last written frame, 0 = none yet

  // Latest SPS + PPS, sent before the first IDR to clients joining mid-stream
  uint8_t header[H264_HEADER_MAX] = {};
  uint32_t headerSize = 0;

  std::atomic<int> clients{0};
  std::atomic<bool> idrRequested{false};
};

static video_state_t video;
static h264_state_t h264;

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

static bool initH264Encoder()
{
  esp_h264_raw_format_t picType;
  switch (video.pixelFormat)
  {
    case V4L2_PIX_FMT_RGB565: picType = ESP_H264_RAW_FMT_RGB565_LE; break;
    case V4L2_PIX_FMT_UYVY:   picType = ESP_H264_RAW_FMT_UYVY; break;
    default:
    {
      char s[5];
      log_e("Unsupported pixel format for H.264 encoder: %s", fourccToStr(video.pixelFormat, s));
      return false;
    }
  }

  uint32_t cameraFps = video.frameRate ? video.frameRate : H264_FPS;
  h264.frameSkip = (cameraFps + H264_FPS / 2) / H264_FPS;
  if (h264.frameSkip < 1)
  {
    h264.frameSkip = 1;
  }
  uint32_t fps = cameraFps / h264.frameSkip;

  esp_h264_enc_cfg_hw_t cfg = {};
  cfg.pic_type = picType;
  cfg.gop = fps;                    // one IDR per second
  cfg.fps = fps;
  cfg.res.width = video.width;
  cfg.res.height = video.height;
  cfg.rc.bitrate = H264_BITRATE;
  cfg.rc.qp_min = H264_QP_MIN;
  cfg.rc.qp_max = H264_QP_MAX;

  if (esp_h264_enc_hw_new(&cfg, &h264.encoder) != ESP_H264_ERR_OK ||
      esp_h264_enc_open(h264.encoder) != ESP_H264_ERR_OK ||
      esp_h264_enc_hw_get_param_hd(h264.encoder, &h264.param) != ESP_H264_ERR_OK)
  {
    log_e("H.264 encoder init failed");
    return false;
  }

  h264.outBuf = (uint8_t *)esp_h264_aligned_calloc(128, 1, video.width * video.height, &h264.outBufSize,
                                                   MALLOC_CAP_SPIRAM | MALLOC_CAP_CACHE_ALIGNED);
  h264.mutex = xSemaphoreCreateMutex();
  for (int i = 0; i < H264_RING_SLOTS; i++)
  {
    h264.slots[i] = (uint8_t *)heap_caps_malloc(H264_SLOT_SIZE, MALLOC_CAP_SPIRAM);
    if (!h264.slots[i])
    {
      h264.outBuf = nullptr;
      break;
    }
  }
  if (!h264.outBuf || !h264.mutex)
  {
    log_e("Out of memory for H.264 buffers");
    return false;
  }

  log_i("H.264 encoder: %ux%u @ %u fps, %u kbit/s", video.width, video.height, fps, H264_BITRATE / 1000);
  return true;
}

// Finds the next Annex-B start code (00 00 01) at or after pos; returns len if none
static uint32_t findStartCode(const uint8_t *data, uint32_t len, uint32_t pos)
{
  for (; pos + 3 <= len; pos++)
  {
    if (data[pos] == 0 && data[pos + 1] == 0 && data[pos + 2] == 1)
    {
      return pos;
    }
  }
  return len;
}

// Copies the SPS and PPS NAL units (with start codes) of an access unit into h264.header
static void cacheParameterSets(const uint8_t *data, uint32_t len)
{
  uint8_t header[H264_HEADER_MAX];
  uint32_t headerSize = 0;

  uint32_t sc = findStartCode(data, len, 0);
  while (sc < len)
  {
    uint32_t next = findStartCode(data, len, sc + 3);
    uint32_t nalStart = (sc > 0 && data[sc - 1] == 0) ? sc - 1 : sc;     // include 4-byte start code
    uint32_t nalEnd = (next < len && data[next - 1] == 0) ? next - 1 : next;
    uint8_t type = data[sc + 3] & 0x1f;
    if ((type == 7 || type == 8) && headerSize + (nalEnd - nalStart) <= sizeof(header))
    {
      memcpy(header + headerSize, data + nalStart, nalEnd - nalStart);
      headerSize += nalEnd - nalStart;
    }
    sc = next;
  }

  if (headerSize > 0)
  {
    memcpy(h264.header, header, headerSize);
    h264.headerSize = headerSize;
  }
}

static bool startsWithParameterSet(const uint8_t *data, uint32_t len)
{
  uint32_t sc = findStartCode(data, len, 0);
  return sc + 3 < len && (data[sc + 3] & 0x1f) == 7;
}

static void encodeH264(const uint8_t *frame, uint32_t size)
{
  if (h264.idrRequested.exchange(false))
  {
    esp_h264_enc_force_idr(&h264.param->base);
  }

  esp_h264_enc_in_frame_t in = {};
  in.raw_data.buffer = (uint8_t *)frame;
  in.raw_data.len = size;
  esp_h264_enc_out_frame_t out = {};
  out.raw_data.buffer = h264.outBuf;
  out.raw_data.len = h264.outBufSize;

  esp_h264_err_t err = esp_h264_enc_process(h264.encoder, &in, &out);
  if (err != ESP_H264_ERR_OK)
  {
    log_e("H.264 encode failed: %d", err);
    return;
  }
  if (out.length > H264_SLOT_SIZE)
  {
    log_w("H.264 frame of %u bytes does not fit a ring slot, dropped", (unsigned)out.length);
    h264.idrRequested = true;     // the stream is broken until the next IDR
    return;
  }

  bool idr = out.frame_type == ESP_H264_FRAME_TYPE_IDR || out.frame_type == ESP_H264_FRAME_TYPE_I;

  xSemaphoreTake(h264.mutex, portMAX_DELAY);
  if (idr)
  {
    cacheParameterSets(h264.outBuf, out.length);
  }
  uint32_t seq = h264.seq + 1;
  uint32_t slot = seq % H264_RING_SLOTS;
  memcpy(h264.slots[slot], h264.outBuf, out.length);
  h264.slotSize[slot] = out.length;
  h264.slotSeq[slot] = seq;
  h264.slotIdr[slot] = idr;
  h264.seq = seq;
  xSemaphoreGive(h264.mutex);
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
  uint32_t frameCounter = 0;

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

    bool done = buf.flags & V4L2_BUF_FLAG_DONE;
    frameCounter++;

    // Frames are always dequeued; each encoder only runs while its stream has viewers
    if (done && h264.encoder && h264.clients.load() > 0 && frameCounter % h264.frameSkip == 0)
    {
      encodeH264(video.buffers[buf.index], buf.bytesused);
    }

    if (done && video.clients.load() > 0)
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

// One task per /h264 client: sends the encoded access units in order as a raw Annex-B stream.
// A client starts at an IDR frame; if it falls behind the ring, it skips ahead to the next IDR.
static void h264StreamTask(void *arg)
{
  WiFiClient *client = (WiFiClient *)arg;
  uint8_t *local = (uint8_t *)heap_caps_malloc(H264_SLOT_SIZE + H264_HEADER_MAX, MALLOC_CAP_SPIRAM);
  uint32_t next = 0;        // next sequence number to send, 0 = waiting for an IDR

  if (local)
  {
    client->print("HTTP/1.1 200 OK\r\n"
                  "Content-Type: video/h264\r\n"
                  "Cache-Control: no-cache, no-store\r\n"
                  "Access-Control-Allow-Origin: *\r\n"
                  "Connection: close\r\n\r\n");
    h264.idrRequested = true;   // start the new client without waiting for the next GOP

    while (client->connected())
    {
      uint32_t size = 0;

      xSemaphoreTake(h264.mutex, portMAX_DELAY);
      uint32_t latest = h264.seq;
      if (next != 0 && latest >= next && latest - next >= H264_RING_SLOTS - 1)
      {
        log_w("H.264 client %s fell behind, resyncing", client->remoteIP().toString().c_str());
        next = 0;
        h264.idrRequested = true;
      }

      if (next == 0)
      {
        uint32_t slot = latest % H264_RING_SLOTS;
        if (latest != 0 && h264.slotIdr[slot])
        {
          // Make sure the decoder gets SPS/PPS before the first frame
          if (!startsWithParameterSet(h264.slots[slot], h264.slotSize[slot]))
          {
            memcpy(local, h264.header, h264.headerSize);
            size = h264.headerSize;
          }
          memcpy(local + size, h264.slots[slot], h264.slotSize[slot]);
          size += h264.slotSize[slot];
          next = latest + 1;
        }
      }
      else if (latest >= next)
      {
        uint32_t slot = next % H264_RING_SLOTS;
        memcpy(local, h264.slots[slot], h264.slotSize[slot]);
        size = h264.slotSize[slot];
        next++;
      }
      xSemaphoreGive(h264.mutex);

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
  h264.clients--;
  vTaskDelete(NULL);
}

// Hands the current connection over to a dedicated task so the web server loop is not blocked
static void startStreamClient(const char *name, std::atomic<int> &clients, TaskFunction_t task, bool available)
{
  if (!available)
  {
    server.send(503, "text/plain", "Camera not available");
    return;
  }
  if (clients.load() >= CAMERA_MAX_CLIENTS)
  {
    server.send(503, "text/plain", "Too many stream clients");
    return;
  }

  WiFiClient *client = new WiFiClient(server.client());
  log_i("%s client %s connected", name, client->remoteIP().toString().c_str());

  clients++;
  if (xTaskCreate(task, name, 4096, client, 2, NULL) != pdPASS)
  {
    clients--;
    delete client;
    server.send(500, "text/plain", "Failed to start stream");
  }
}

static void handleMjpeg()
{
  startStreamClient("MJPEG", video.clients, streamTask, video.fd >= 0);
}

static void handleH264()
{
  startStreamClient("H.264", h264.clients, h264StreamTask, video.fd >= 0 && h264.encoder);
}

static void setupVideo()
{
  server.on("/mjpeg", HTTP_GET, handleMjpeg);
  server.on("/h264", HTTP_GET, handleH264);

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

  if (!initH264Encoder())
  {
    h264.encoder = nullptr;       // /h264 disabled, /mjpeg keeps working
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
  log_i("Camera streaming: MJPEG at /mjpeg%s", h264.encoder ? ", H.264 at /h264" : "");
}

static void loopVideo()
{
}

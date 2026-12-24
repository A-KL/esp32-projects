#pragma once

// MIPI-CSI camera through the esp_video (V4L2) driver.
// Ported from waveshareteam/ESP32-P4-Platform examples/esp-idf/17_simple_video_server.
// Sensor support (OV5647, SC2336, ...) and the ISP pipeline come from the esp_video
// component that is prebuilt into the Arduino core for ESP32-P4.

#include <Arduino.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>

#include "linux/videodev2.h"
#include "esp_video_init.h"
#include "esp_video_device.h"
#include "esp_heap_caps.h"

#include "video_format.h"

// Camera connector pins (Waveshare ESP32-P4-WIFI6-DB: SCCB on the shared I2C bus GPIO7/GPIO8, RESET/PWDN/XCLK not connected)
#define CAMERA_SCCB_I2C_PORT  0
#define CAMERA_SCCB_SCL_PIN   GPIO_NUM_8
#define CAMERA_SCCB_SDA_PIN   GPIO_NUM_7
#define CAMERA_SCCB_FREQ      100000
#define CAMERA_RESET_PIN      GPIO_NUM_NC
#define CAMERA_PWDN_PIN       GPIO_NUM_NC

#define CAMERA_BUFFER_COUNT   2

// Camera device, its mmap'ed capture buffers and output format
struct camera_t
{
  int fd = -1;
  uint8_t *buffers[CAMERA_BUFFER_COUNT] = {};
  video_config_t config;
};

// A captured frame, valid until it is given back with releaseCameraFrame()
struct camera_frame_t
{
  v4l2_buffer buf = {};
  const uint8_t *data = nullptr;
  uint32_t size = 0;
  bool complete = false;      // false: the driver flagged the frame as not filled, skip it
};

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

//
// Detects the sensor on the camera connector and creates the video devices
//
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

  esp_err_t err = esp_video_init(&camConfig);

  for (size_t i = 0; i < sizeof(probeTags) / sizeof(probeTags[0]); i++)
  {
    esp_log_level_set(probeTags[i], savedLevels[i]);
  }

  if (err != ESP_OK)
  {
    log_e("esp_video_init failed: %s", esp_err_to_name(err));
    return false;
  }
  log_i("Camera sensor detected");
  return true;
}

// Opens the video device, reads its format and sets up the capture buffers
static bool openCamera(const char *device, camera_t& camera)
{
  auto fd = open(device, O_RDWR);
  if (fd < 0) {
    log_e("Failed to open %s", device);
    return false;
  }

  v4l2_format format = {};
  format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

  if (ioctl(fd, VIDIOC_G_FMT, &format) != 0) {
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
    camera.config.frameRate = sparm.parm.capture.timeperframe.denominator / sparm.parm.capture.timeperframe.numerator;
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

    camera.buffers[i] = (uint8_t *)mmap(NULL, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, buf.m.offset);
    if (camera.buffers[i] == MAP_FAILED)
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

  camera.fd = fd;

  camera.config.width = format.fmt.pix.width;
  camera.config.height = format.fmt.pix.height;
  camera.config.pixelFormat = format.fmt.pix.pixelformat;

  char s[5];

  log_i("Camera %s: %ux%u %s @ %u fps", device, camera.config.width, camera.config.height,
        fourccToStr(camera.config.pixelFormat, s), camera.config.frameRate);

  return true;
}

static void closeCamera(camera_t& camera)
{
  if (camera.fd >= 0)
  {
    close(camera.fd);
    camera.fd = -1;
  }
}

// Starts capturing; the capture buffers then fill continuously
static bool startCamera(camera_t& camera)
{
  int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

  s_preferInternalDefaultAlloc = true;
  int ret = ioctl(camera.fd, VIDIOC_STREAMON, &type);
  s_preferInternalDefaultAlloc = false;

  if (ret != 0)
  {
    log_e("VIDIOC_STREAMON failed");
    return false;
  }
  return true;
}

// Waits for the next captured frame. Returns false if the driver reported an error.
static bool getCameraFrame(camera_t& camera, camera_frame_t& frame)
{
  frame = camera_frame_t();
  frame.buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  frame.buf.memory = V4L2_MEMORY_MMAP;

  if (ioctl(camera.fd, VIDIOC_DQBUF, &frame.buf) != 0)
  {
    log_e("VIDIOC_DQBUF failed");
    return false;
  }

  frame.data = camera.buffers[frame.buf.index];
  frame.size = frame.buf.bytesused;
  frame.complete = frame.buf.flags & V4L2_BUF_FLAG_DONE;
  return true;
}

// Gives the frame's buffer back to the driver for capturing
static void releaseCameraFrame(camera_t& camera, camera_frame_t& frame)
{
  ioctl(camera.fd, VIDIOC_QBUF, &frame.buf);
}


// static bool setupVideo()
// {

// }
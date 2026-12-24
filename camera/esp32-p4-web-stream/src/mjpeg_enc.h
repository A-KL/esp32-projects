#pragma once

// Hardware JPEG encoder: encodes camera frames and publishes the latest JPEG for MJPEG streaming

#include <Arduino.h>
#include "linux/videodev2.h"
#include "driver/jpeg_encode.h"
#include "esp_heap_caps.h"

#include "video_format.h"

#define CAMERA_JPEG_QUALITY   80

struct mjpeg_enc_t
{
  jpeg_encoder_handle_t encoder = nullptr;  // null when the camera already outputs JPEG
  jpeg_encode_cfg_t encodeConfig = {};
  uint8_t *encodeBuf = nullptr;     // hardware encoder output
  size_t encodeBufSize = 0;

  // Latest encoded frame, shared with the streaming tasks
  SemaphoreHandle_t frameMutex = nullptr;
  uint8_t *frame = nullptr;
  size_t frameSize = 0;
  size_t frameCapacity = 0;
  uint32_t frameSeq = 0;
};

static bool initMJpegEncoder(const video_config_t& video_cfg,  mjpeg_enc_t& enc_cfg)
{
  if (video_cfg.pixelFormat == V4L2_PIX_FMT_JPEG)
  {
    // Frames are already JPEG: no encoder, just the shared frame buffer
    enc_cfg.frameCapacity = video_cfg.width * video_cfg.height * 2;
  }
  else
  {
    jpeg_encode_cfg_t &cfg = enc_cfg.encodeConfig;
    cfg.width = video_cfg.width;
    cfg.height = video_cfg.height;
    cfg.image_quality = CAMERA_JPEG_QUALITY;

    size_t srcSize;
    switch (video_cfg.pixelFormat)
    {
      case V4L2_PIX_FMT_SBGGR8:   // raw8 treated as grayscale
      case V4L2_PIX_FMT_GREY:
        cfg.src_type = JPEG_ENCODE_IN_FORMAT_GRAY;
        cfg.sub_sample = JPEG_DOWN_SAMPLING_GRAY;
        srcSize = video_cfg.width * video_cfg.height;
        break;
      case V4L2_PIX_FMT_RGB565:
        cfg.src_type = JPEG_ENCODE_IN_FORMAT_RGB565;
        cfg.sub_sample = JPEG_DOWN_SAMPLING_YUV422;
        srcSize = video_cfg.width * video_cfg.height * 2;
        break;
      case V4L2_PIX_FMT_RGB24:
        cfg.src_type = JPEG_ENCODE_IN_FORMAT_RGB888;
        cfg.sub_sample = JPEG_DOWN_SAMPLING_YUV444;
        srcSize = video_cfg.width * video_cfg.height * 3;
        break;
      case V4L2_PIX_FMT_UYVY:
        cfg.src_type = JPEG_ENCODE_IN_FORMAT_YUV422;
        cfg.sub_sample = JPEG_DOWN_SAMPLING_YUV422;
        srcSize = video_cfg.width * video_cfg.height * 2;
        break;
#if CONFIG_ESP32P4_REV_MIN_FULL >= 300
      case V4L2_PIX_FMT_YUV420:
        cfg.src_type = JPEG_ENCODE_IN_FORMAT_YUV420;
        cfg.sub_sample = JPEG_DOWN_SAMPLING_YUV420;
        srcSize = video_cfg.width * video_cfg.height * 3 / 2;
        break;
#endif
      default:
      {
        char s[5];
        log_e("Unsupported pixel format for JPEG encoder: %s", fourccToStr(video_cfg.pixelFormat, s));
        return false;
      }
    }

    jpeg_encode_engine_cfg_t engineConfig = {};
    engineConfig.timeout_ms = 5000;

    esp_err_t err = jpeg_new_encoder_engine(&engineConfig, &enc_cfg.encoder);
    if (err != ESP_OK) {
      log_e("jpeg_new_encoder_engine failed: %s", esp_err_to_name(err));
      return false;
    }

    jpeg_encode_memory_alloc_cfg_t memConfig = {};
    memConfig.buffer_direction = JPEG_ENC_ALLOC_OUTPUT_BUFFER;

    enc_cfg.encodeBuf = (uint8_t *)jpeg_alloc_encoder_mem(srcSize * 3 / 4, &memConfig, &enc_cfg.encodeBufSize);
    if (!enc_cfg.encodeBuf) {
      log_e("Failed to allocate JPEG output buffer");
      return false;
    }

    enc_cfg.frameCapacity = enc_cfg.encodeBufSize;
  }

  enc_cfg.frame = (uint8_t *)heap_caps_malloc(enc_cfg.frameCapacity, MALLOC_CAP_SPIRAM);
  enc_cfg.frameMutex = xSemaphoreCreateMutex();

  if (!enc_cfg.frame || !enc_cfg.frameMutex)
  {
    log_e("Out of memory for frame buffer");
    return false;
  }

  return true;
}

// Encodes one camera frame (or takes it as is when it is already JPEG) and publishes it
static void encodeMJpeg(const uint8_t *frame, uint32_t size, mjpeg_enc_t& enc)
{
  const uint8_t *jpeg = nullptr;
  uint32_t jpegSize = 0;

  if (!enc.encoder)
  {
    jpeg = frame;
    jpegSize = size;
  }
  else
  {
    esp_err_t err = jpeg_encoder_process(enc.encoder, &enc.encodeConfig,
                                         frame, size,
                                         enc.encodeBuf, enc.encodeBufSize,
                                         &jpegSize);
    if (err == ESP_OK)
    {
      jpeg = enc.encodeBuf;
    }
    else
    {
      log_e("JPEG encode failed: %s", esp_err_to_name(err));
    }
  }

  if (jpeg && jpegSize <= enc.frameCapacity)
  {
    xSemaphoreTake(enc.frameMutex, portMAX_DELAY);
    memcpy(enc.frame, jpeg, jpegSize);
    enc.frameSize = jpegSize;
    enc.frameSeq++;
    xSemaphoreGive(enc.frameMutex);
  }
}

// Copies the latest frame into dst (frameCapacity bytes) if it is newer than lastSeq.
// Returns its size, or 0 when there is no new frame yet.
static size_t copyLatestMJpeg(mjpeg_enc_t& enc, uint8_t *dst, uint32_t& lastSeq)
{
  size_t size = 0;

  xSemaphoreTake(enc.frameMutex, portMAX_DELAY);
  if (enc.frameSeq != lastSeq && enc.frameSize > 0)
  {
    memcpy(dst, enc.frame, enc.frameSize);
    size = enc.frameSize;
    lastSeq = enc.frameSeq;
  }
  xSemaphoreGive(enc.frameMutex);

  return size;
}

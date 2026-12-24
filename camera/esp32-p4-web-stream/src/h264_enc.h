#pragma once

// Hardware H.264 encoder (Baseline profile, which is what Broadway can decode).
// Encoded access units go into a ring so each streaming client can send them in order.

#include <Arduino.h>
#include <atomic>
#include "linux/videodev2.h"
#include "esp_heap_caps.h"
#include "esp_h264_enc_single_hw.h"
extern "C" {
#include "esp_h264_alloc.h"    // header has no extern "C" guard
}

#include "video_format.h"

#define H264_FPS              25        // camera frames are dropped down to about this rate
#define H264_BITRATE          3000000   // bits per second
#define H264_QP_MIN           25
#define H264_QP_MAX           35
#define H264_RING_SLOTS       8         // encoded frames kept for slow clients
#define H264_SLOT_SIZE        (256 * 1024)
#define H264_HEADER_MAX       256       // cached SPS + PPS

struct h264_enc_t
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

  std::atomic<bool> idrRequested{false};
};

static bool initH264Encoder(const video_config_t& video_cfg, h264_enc_t& enc_cfg)
{
  esp_h264_raw_format_t picType;
  switch (video_cfg.pixelFormat)
  {
    case V4L2_PIX_FMT_RGB565: picType = ESP_H264_RAW_FMT_RGB565_LE; break;
    case V4L2_PIX_FMT_UYVY:   picType = ESP_H264_RAW_FMT_UYVY; break;
    default:
    {
      char s[5];
      log_e("Unsupported pixel format for H.264 encoder: %s", fourccToStr(video_cfg.pixelFormat, s));
      return false;
    }
  }

  uint32_t cameraFps = video_cfg.frameRate ? video_cfg.frameRate : H264_FPS;
  enc_cfg.frameSkip = (cameraFps + H264_FPS / 2) / H264_FPS;
  enc_cfg.frameSkip = enc_cfg.frameSkip < 1 ? 1 : enc_cfg.frameSkip;
  uint32_t fps = cameraFps / enc_cfg.frameSkip;

  esp_h264_enc_cfg_hw_t cfg = {};
  cfg.pic_type = picType;
  cfg.gop = fps;                    // one IDR per second
  cfg.fps = fps;
  cfg.res.width = video_cfg.width;
  cfg.res.height = video_cfg.height;
  cfg.rc.bitrate = H264_BITRATE;
  cfg.rc.qp_min = H264_QP_MIN;
  cfg.rc.qp_max = H264_QP_MAX;

  if (esp_h264_enc_hw_new(&cfg, &enc_cfg.encoder) != ESP_H264_ERR_OK ||
      esp_h264_enc_open(enc_cfg.encoder) != ESP_H264_ERR_OK ||
      esp_h264_enc_hw_get_param_hd(enc_cfg.encoder, &enc_cfg.param) != ESP_H264_ERR_OK)
  {
    log_e("H.264 encoder init failed");
    return false;
  }

  enc_cfg.outBuf = (uint8_t *)esp_h264_aligned_calloc(
    128,
    1,
    video_cfg.width * video_cfg.height,
    &enc_cfg.outBufSize,
    MALLOC_CAP_SPIRAM | MALLOC_CAP_CACHE_ALIGNED);

  enc_cfg.mutex = xSemaphoreCreateMutex();

  for (auto i = 0; i < H264_RING_SLOTS; i++)
  {
    enc_cfg.slots[i] = (uint8_t *)heap_caps_malloc(H264_SLOT_SIZE, MALLOC_CAP_SPIRAM);
    if (!enc_cfg.slots[i])
    {
      enc_cfg.outBuf = nullptr;
      break;
    }
  }

  if (!enc_cfg.outBuf || !enc_cfg.mutex)
  {
    log_e("Out of memory for H.264 buffers");
    return false;
  }

  log_i("H.264 encoder: %ux%u @ %u fps, %u kbit/s", video_cfg.width, video_cfg.height, fps, H264_BITRATE / 1000);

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
static void cacheParameterSets(const uint8_t *data, uint32_t len, h264_enc_t& h264)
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

static void encodeH264(const uint8_t *frame, uint32_t size, h264_enc_t& h264)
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

  auto idr = out.frame_type == ESP_H264_FRAME_TYPE_IDR || out.frame_type == ESP_H264_FRAME_TYPE_I;

  xSemaphoreTake(h264.mutex, portMAX_DELAY);

  if (idr) {
    cacheParameterSets(h264.outBuf, out.length, h264);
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

// Copies the next access unit for a client into dst (H264_SLOT_SIZE + H264_HEADER_MAX bytes).
// next is the client's position: the next sequence number to send, 0 = waiting for an IDR.
// A client starts at an IDR (prefixed with SPS/PPS if needed); if it falls behind the ring,
// it is reset to wait for the next IDR and resynced is set.
// Returns the number of bytes copied, or 0 when there is nothing to send yet.
static uint32_t readNextH264(h264_enc_t& h264, uint8_t *dst, uint32_t& next, bool& resynced)
{
  uint32_t size = 0;
  resynced = false;

  xSemaphoreTake(h264.mutex, portMAX_DELAY);
  uint32_t latest = h264.seq;

  if (next != 0 && latest >= next && latest - next >= H264_RING_SLOTS - 1)
  {
    next = 0;
    resynced = true;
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
        memcpy(dst, h264.header, h264.headerSize);
        size = h264.headerSize;
      }
      memcpy(dst + size, h264.slots[slot], h264.slotSize[slot]);
      size += h264.slotSize[slot];
      next = latest + 1;
    }
  }
  else if (latest >= next)
  {
    uint32_t slot = next % H264_RING_SLOTS;
    memcpy(dst, h264.slots[slot], h264.slotSize[slot]);
    size = h264.slotSize[slot];
    next++;
  }
  xSemaphoreGive(h264.mutex);

  return size;
}

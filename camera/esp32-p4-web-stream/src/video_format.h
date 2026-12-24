#pragma once

// Camera output format, shared by the camera code and the encoders

#include <Arduino.h>

struct video_config_t {
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t pixelFormat = 0;   // V4L2_PIX_FMT_*
  uint32_t frameRate = 0;
};

static const char* fourccToStr(uint32_t f, char *out)
{
  out[0] = f & 0xff; out[1] = (f >> 8) & 0xff; out[2] = (f >> 16) & 0xff; out[3] = (f >> 24) & 0xff; out[4] = 0;
  return out;
}

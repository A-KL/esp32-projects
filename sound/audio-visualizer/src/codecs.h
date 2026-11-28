#pragma once

#include <AudioDriver.h>
#include <AudioBoard.h>
#include "StaticDriverPins.h"

#ifndef I2S_DEFAULT_PORT
#define I2S_DEFAULT_PORT 0
#endif

#define Q(x) #x
#define QUOTE(x) Q(x)
#define MAKE_INCLUDE_NAME(x) QUOTE(x.h)

#ifdef USE_PORT0_CODEC
# if __has_include(MAKE_INCLUDE_NAME(USE_PORT0_CODEC))
#  include MAKE_INCLUDE_NAME(USE_PORT0_CODEC)
# endif
#else
# define USE_PORT0_CODEC NoDriver
#endif

#ifdef USE_PORT1_CODEC
# if __has_include(MAKE_INCLUDE_NAME(USE_PORT1_CODEC))
#  include MAKE_INCLUDE_NAME(USE_PORT1_CODEC)
# endif
#else
# define USE_PORT1_CODEC NoDriver
#endif

#ifdef USE_PORT2_CODEC
# if __has_include(MAKE_INCLUDE_NAME(USE_PORT2_CODEC))
#  include MAKE_INCLUDE_NAME(USE_PORT2_CODEC)
# endif
#else
# define USE_PORT2_CODEC NoDriver
#endif

// #if defined(ARDUINO_ARCH_ESP32) and defined(USE_CODEC_ES8311)
// # include <codec_es8311.h>
// #else 
//   inline void codec_es8311_init(int16_t volume, int32_t sample_rate){ }
// #endif

// #if defined(ARDUINO_ARCH_ESP32) and defined(USE_CODEC_ES9018K2M)
// # include <codec_es9018k2m.h>
// #else 
//   inline void codec_es9018k2m_init(int16_t volume, int32_t sample_rate){ }
// #endif

// void codec_init_all()
// {
//   codec_es8311_init(70, 44100);
//   codec_es9018k2m_init(70, 44100);
// }

static StaticDriverPins pins[I2S_COUNT];
static AudioBoard* audio_boards[I2S_COUNT];

void setupCodecs() 
{
# if defined(ARDUINO_ARCH_ESP32)
  AudioDriver* driver = &USE_PORT0_CODEC;

  for (auto i=0; i<I2S_COUNT; i++) {
      pins[i].configure(i);
      if (i == 1) driver = &USE_PORT1_CODEC;
      if (i == 2) driver = &USE_PORT2_CODEC; 
      if (i > 2) driver = &NoDriver;
      audio_boards[i] = new AudioBoard(driver, &pins[i]);
      audio_boards[i]->setPAPower(true);
      outs[i].setBoard(audio_boards[i]);
  }
# endif
}

void selectAudioOutput(const uint8_t index)
{
#if defined(I2S_COUNT) and (I2S_COUNT>1)
  // convert.setStream(speakers_out[index]);
  form.setIcon(0, index == 0);
  form.setIcon(1, index == 1);
#endif
}
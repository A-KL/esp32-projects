#pragma once

// #if __has_include(<codec.h>) //&& not defined(USE_CODECS) // && defined(ARDUINO_ARCH_ESP32)
//   #include "codec.h"
// #endif

// Internal

struct codec_info_t {
  bool muted = false;
  float volume = 0.5f;
  // int address;
};

static codec_info_t codec_info[I2S_COUNT];

void setVolume(uint8_t port, float value);

void setupVolume()
{
# if defined(ARDUINO_ARCH_ESP32) // && defined(USE_CODEC_VOLUME)
  volume_out.setVolume(1.0);
  // codec_init(codec_info.volume);
# endif
  for (auto i=0; i<I2S_COUNT; i++) {
    setVolume(i, codec_info[i].volume);
  }
}

bool setCodecVolume(uint8_t port, float value)
{
#if defined(ARDUINO_ARCH_ESP32) // && defined(USE_CODEC_VOLUME)
 // TODO: check if volume ca nbe set via codec, otherwise use volume_out
  if (volume_out.volume() != 1.0) {
    volume_out.setVolume(1.0);
  }
  return outs[port].setVolume(value);
#else 
  volume_out.setVolume(value);
#endif
  return true;
}

void setCodecMute(uint8_t port, bool muted)
{
#if defined(ARDUINO_ARCH_ESP32) // && defined(USE_CODEC_VOLUME)
  // codec_mute(codec_info.muted);
  // TODO: check if mute can be set via codec, otherwise use volume_out
  outs[port].setMute(muted);
  outs[port].setVolume(codec_info[port].volume);
#else
    volume_out.setVolume(muted ? 0.0 : codec_info[port].volume);
#endif
}

// Public

void setMuted(uint8_t port, bool muted)
{
  codec_info[port].muted = muted;
  setCodecMute(port, codec_info[port].muted);

  form.volume.SetForeColor(codec_info[port].muted ? Color::Gray : Color::White);
  form.setIcon(5, codec_info[port].muted);
}

void switchMuted(uint8_t port)
{
  setMuted(port, !codec_info[port].muted);
}

// 0.0-1.0
void setVolume(uint8_t port, float value) 
{
  codec_info[port].volume = value;

  if (!codec_info[port].muted && setCodecVolume(port, value)) {
    // Update UI
    auto dbs = (int)(value * 100) - 100;// (int)(value * 100 - 127.5);
    form.volume.SetTextF("%ddb", dbs); 
  }
}

void setMuted(bool muted)
{
  setMuted(ActiveAudioPort, muted);
}

void switchMuted()
{
  switchMuted(ActiveAudioPort);
}

void setVolume(float value) 
{
  setVolume(ActiveAudioPort, value);
}

void selectAudioOutput(const uint8_t port)
{
  

#if defined(I2S_COUNT) and (I2S_COUNT>1)
  if (ActiveAudioPort == port) {
    return;
  }
  ActiveAudioPort = port;
  setVolume(port, outs[port].volume());
  convert.setStream(outs[port]);
  
form.setIconOutput(port);
  // form.setIcon(2, port == 0);
  // form.setIcon(3, port == 1);
#endif
}
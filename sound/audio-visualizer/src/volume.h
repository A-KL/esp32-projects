#pragma once

// #if __has_include(<codec.h>) //&& not defined(USE_CODECS) // && defined(ARDUINO_ARCH_ESP32)
//   #include "codec.h"
// #endif
// #include "codec_es9018k2m.h"

struct codec_info_t {
  bool muted = false;
  float volume = DRIVER_DEFAULT_VOLUME/100.0;
};

static codec_info_t codec_info[I2S_COUNT];

bool setVolume(uint8_t port, float value);

void setupVolume()
{
// # if defined(ARDUINO_ARCH_ESP32) // && defined(USE_CODEC_VOLUME)
  // volume_out.setVolume(1.0);
  // log_e("DAC Init: %d", codec_es9018k2m_init());
  // codec_init(codec_info.volume);
// # endif

  for (auto i=0; i<I2S_COUNT; i++) {
    if (!setVolume(i, codec_info[i].volume)) {
      log_e("Unable to set volume for port %d", i);
    }
  }
}

bool setCodecVolume(uint8_t port, float volume)
{
#if defined(ARDUINO_ARCH_ESP32) // && defined(USE_CODEC_VOLUME)
  if (!outs[port]) {
    return volume_out.setVolume(volume);
  }

 // TODO: check if volume ca nbe set via codec, otherwise use volume_out
  if (volume_out.volume() != 1.0) {
    volume_out.setVolume(1.0);
  }
  // TODO: Test I2C
  // if (port == 1) return codec_es9018k2m_volume(volume);

  return outs[port].setVolume(volume);
#else 
  return volume_out.setVolume(volume);
#endif
}

bool setCodecMute(uint8_t port, bool muted)
{
#if defined(ARDUINO_ARCH_ESP32) // && defined(USE_CODEC_VOLUME)
  if (!outs[port]) {
    return volume_out.setVolume( muted ? 0.0 : codec_info[port].volume);
  }
  // codec_mute(codec_info.muted);
  // if (port == 1) return codec_es9018k2m_mute(muted);

  // TODO: check if mute can be set via codec, otherwise use volume_out
  auto res = outs[port].setMute(muted);
  res |= outs[port].setVolume(codec_info[port].volume);
  return res;
#else
  return volume_out.setVolume(muted ? 0.0 : codec_info[port].volume);
#endif
}

bool setMuted(uint8_t port, bool muted)
{
  codec_info[port].muted = muted;

  if (setCodecMute(port, codec_info[port].muted)) {
    form.volume.SetForeColor(codec_info[port].muted ? Color::Gray : Color::White);
    form.setMutedIcon(codec_info[port].muted);
    return true;
  }
  return false;
}

bool setMuted(bool muted)
{
  return setMuted(ActiveAudioPort, muted);
}

// Switch mute

bool switchMuted(uint8_t port)
{
  return setMuted(port, !codec_info[port].muted);
}

bool switchMuted()
{
  return switchMuted(ActiveAudioPort);
}

// Volume

// 0.0-1.0
bool setVolume(uint8_t port, float value) 
{
  codec_info[port].volume = value;

  if (!codec_info[port].muted && setCodecVolume(port, value)) { 
    // Update UI
    auto dbs = (int)(value * 100) - 100;// (int)(value * 100 - 127.5);
    form.volume.SetTextF("%ddb", dbs);

    return true;
  }
  return false;
}

bool setVolume(float value) 
{
  return setVolume(ActiveAudioPort, value);
}

// Other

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
#pragma once

#include "AudioTools.h"
#include "AudioTools/AudioCodecs/CodecMP3Helix.h"
#include "AudioTools/AudioCodecs/CodecAACHelix.h"
#include "AudioTools/FFT/AudioRealFFT.h"

# include "RadioStation.h"
# include "RadioStream.h"
# include "bands.h"
# include "VuOutput.h"

//                                            I2SStream-In -|                |-> AudioRealFFT
//                                    |-> EncodedAudioStream -> MultiOutput -|-> VolumeStream -> NumberFormatConverterStreamV2 -> PortAudioStream [I2SStream]
// RadioStream [File] -> MultiOutput -|                                      |-> VolumeMeter
//                                    |-> MetaDataOutput
//

const std::vector<RadioStation> Playlist = {
  {"SWISS Jazz",           "http://stream.srg-ssr.ch/m/rsj/mp3_128"},
  {"SS",                   "http://livestreaming-node-1.srg-ssr.ch/srgssr/rsj/mp3/128"},
  {"Radio Roks UA",        "http://online.radioroks.ua/bak_RadioROKS"},
  {"KissFM",               "http://tavr.tvstitch.com/KissFM"},
  {"Classic FM",           "http://media-ice.musicradio.com:80/ClassicFMMP3"},
  {"Lite Favorites",       "http://naxos.cdnstream.com:80/1255_128"},
  {"TRANCE 21",            "https://mscp3.live-streams.nl:8022/lowstream"},
  {"TRANCE IS STAR RADIO", "http://listen2.myradio24.com/tisradio"},
  {"Veronica",             "https://www.mp3streams.nl/zender/veronica/stream/11-mp3-128",},
  {"Smooth Jazz4",         "http://jazz.streeemer.com/listen/jazz/radio.aac"}
};

#ifndef RADIO_DEFAULT_CH
# define RADIO_DEFAULT_CH 1
#endif

#ifndef RADIO_DEFAULT_CH
# define RADIO_DEFAULT_CH 1
#endif

#ifndef I2S_COUNT
# define I2S_COUNT 1
#endif

#ifndef I2S_DEFAULT_PORT
# define I2S_DEFAULT_PORT 0
#endif

#ifdef ARDUINO_ARCH_ESP32
  #include "AudioTools/AudioLibs/I2SCodecStream.h"
  I2SCodecStream outs[I2S_COUNT];
  I2SStream stream_in;
#else
  #include <iostream>
  #include "AudioTools/AudioLibs/PortAudioStream.h"
  #include "AudioTools/Disk/FileSystem.h"

  PortAudioStream outs[I2S_COUNT];
  File stream_in("./sound/M1F1-int16WE-AFsp.wav");
#endif

uint8_t ActiveAudioPort = I2S_DEFAULT_PORT;

AudioInfo info_in(44100, 2, 16);
AudioInfo info_out(44100, 2, 16);

RadioStream radio_in(Playlist, WIFI_SSID, WIFI_PASSWORD);

VuMeter vu_out;
AudioRealFFT fft_out;
MetaDataOutput metadata_out;

MultiOutput all_out;
MultiOutput raw_out;

// Equalizer3Bands eq(convert);
NumberFormatConverterStream convert(outs[ActiveAudioPort]); //speakers_out[I2S_DEFAULT]

LogarithmicVolumeControl lvc(0.1);
VolumeStream volume_out(convert);

MP3DecoderHelix mp3;
AACDecoderHelix aac;
WAVDecoder wav;
MultiDecoder multi;

EncodedAudioStream decoder(&all_out, &multi);

StreamCopy copier;

void onFFTResult(AudioFFTBase &fft) 
{
    //fft.frequencyToBin()
    for (auto i = 0; i < FTT_BANDS_COUNT; i++) {
        auto bin_index = ftt_bin_map[i]; 
        auto bin_value = fft.magnitude(bin_index);
       form.equalizer.bands.setBand(i, sqrt(bin_value) * 8.0f);
      // form.equalizer.bands.setBand(i, bin_value);
    }
}

void printMetadata(MetaDataType type, const char* str, int len)
{
  LOGW("%s: %s\n", toStr(type), str);
  if (type == Title) {
    form.track.SetText(str);
  }
}

void showRadioInfo(URLStream& stream)
{
  // ice-audio-info
  // form.track.SetText(radio_in.getTitle());
  form.track.SetText(stream.getReplyHeader("icy-name"));

  auto content_type = stream.getReplyHeader("content-type");

  auto codec = media_types[std::string(content_type)].c_str();
  form.setIconText(1, codec);

  auto bitrate1 = stream.getReplyHeader("icy-br");
  auto bitrate2 = stream.getReplyHeader("icy-bitrate");
  log_w("Stream info | Bitrate: %s | Codec: %s", bitrate1 == nullptr ? bitrate2 : bitrate1, codec);
  form.setIconText(0, bitrate1 == nullptr ? bitrate2 : bitrate1);
}

void selectAudioInput(const uint8_t mode = 0)
{
  copier.setActive(false);

  if (mode == 0) { 
    if (!radio_in) return;
    copier.begin(raw_out, radio_in); // Radio  
  } else {
    if (!stream_in) return;
    copier.begin(all_out, stream_in);
  }

  copier.setActive(true);

  form.setIconInput(mode);
}

void setupAudio()
{
  // Input: File or stream
  radio_in.begin(RADIO_DEFAULT_CH);
  showRadioInfo(radio_in);

  // Input: I2S
#if defined(ARDUINO_ARCH_ESP32) and defined(I2S_IN_WS)
  auto config = stream_in.defaultConfig(RX_MODE);
  config.copyFrom(to);
  config.port_no = 2;
  config.pin_ws = I2S_IN_WS;
  config.pin_bck = I2S_IN_BCK;
  config.pin_data = I2S_IN_SD;
#ifdef I2S_IN_MCK
  config.pin_mck = I2S_IN_MCK;
#endif
#ifdef I2S_IN_MASTER
  config.is_master = I2S_IN_MASTER;
#endif
  config.begin(config);
#endif

  // Decoder
  multi.addDecoder(mp3, "audio/mpeg");
  multi.addDecoder(aac, "audio/aac");
  multi.addDecoder(wav, "audio/vnd.wave");
  decoder.begin();

  // Out - VU
  vu_out.begin(info_in);

  // Out - Speakers
  for (auto& out : outs) {
    auto out_config = out.defaultConfig(TX_MODE);
    out_config.copyFrom(info_out);
    
    if (!out.begin(out_config)) {
      log_e("Failed to start I2S codec output");
      continue;
    }
  }
  form.setIconOutput(I2S_DEFAULT_PORT);
  form.setIconInput(0);
  // output_streams_config(speakers_out, info_out, I2S_COUNT);
  // selectAudioOutput(I2S_DEFAULT_PORT);

  // Out - EQ
  // cfg_eq = eq.defaultConfig();
  // cfg_eq.setAudioInfo(cfg); // use channels, bits_per_sample and sample_rate from kit
  // cfg_eq.gain_low = 0.5; 
  // cfg_eq.gain_medium = 0.5;
  // cfg_eq.gain_high = 1.0;
  // eq.begin(cfg_eq);

  // Out - FFT
  auto cfg_fft = fft_out.defaultConfig();
  cfg_fft.length = 4096;
  cfg_fft.channels = info_in.channels;
  cfg_fft.sample_rate = info_in.sample_rate;
  cfg_fft.bits_per_sample = info_in.bits_per_sample;
  // cfg_fft.window_function = new BufferedWindow(new Hamming());
  cfg_fft.window_function = new FlatTop();
  cfg_fft.callback = &onFFTResult;
  fft_out.begin(cfg_fft);

  // Out - metadata 
  // metadata_out.setCallback(printMetadata);
  // metadata_out.begin(radio_in.httpRequest());

  // Out - Volume
  volume_out.setVolumeControl(lvc);

  // Out - Mixer
  raw_out.add(decoder);
  raw_out.add(metadata_out);
  raw_out.begin();

  // Out - Convert
  convert.begin(info_in, info_out);

  // Out - Mixer
  all_out.add(volume_out);
  all_out.add(vu_out);
  all_out.add(fft_out);
  all_out.begin();

  selectAudioInput(0);
}

void loopAudio()
{
  copier.copy();

  auto left = vu_out.value_left() * 5;
  auto right = vu_out.value_right() * 5;
  
  form.levelLeft.setValueOf(left);
  form.levelRight.setValueOf(right);
}

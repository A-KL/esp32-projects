#include <Lcd.h>
#include <Color.h>
#include "AudioTools.h"
#include <VuOutput.h>

#include "TrueType/NotoSans_Bold.h"
#include "gui.h"

AudioInfo info(I2S_SAMPLE_RATE, I2S_CHANNELS, I2S_BPS);

#ifdef ARDUINO_ARCH_ESP32
  I2SStream i2s;
#else
  #include "AudioTools/Disk/FileSystem.h"
  File i2s("./sound/M1F1-int16WE-AFsp.wav");
#endif

VuMeter vu(AUDIO_VU_RATIO);
MultiOutput decoded_out;
  WAVDecoder wav;
  EncodedAudioStream decoder(&decoded_out, &wav); // Decoder stream
StreamCopy copier(decoded_out, i2s);

void log_init()
{
#ifdef ARDUINO
  Serial.begin(115200);
  #if ARDUINO_USB_CDC_ON_BOOT
  // A zero timeout keeps optional logging from delaying application startup
  // when USB CDC is not connected or the host is not draining output.
  Serial.setTxTimeoutMs(0);
  #endif
#endif
  AudioToolsLogger.begin(Serial, AudioToolsLogLevel::Warning);
}

void setup() {
    log_init();

    gui_init();
    gui_set_input((int)1);

#ifdef ARDUINO_ARCH_ESP32
    auto cfg = i2s.defaultConfig(RX_MODE);
    cfg.copyFrom(info);
    cfg.is_master = I2S_MASTER;
    cfg.pin_ws = I2S_WS;
    cfg.pin_bck = I2S_BCK;
    cfg.pin_data = I2S_SD;
#endif

    // Decoders
    decoded_out.add(vu);
      //decoded_out.add(csv);

  #ifdef ARDUINO_ARCH_ESP32
    i2s.begin(cfg);
  #else
    i2s.begin();
  #endif
    vu.begin(info);
}

void loop(){
  copier.copy();

  left_pb.value = vu.value_left();
  right_pb.value = vu.value_right();

  gui_update();
}
#include <Lcd.h>
#include <Color.h>
#include "AudioTools.h"
#include <VuOutput.h>

#include "TrueType/NotoSans_Bold.h"
#include "gui.h"

AudioInfo info(I2S_SAMPLE_RATE, I2S_CHANNELS, I2S_BPS);

VuMeter vu(AUDIO_VU_RATIO);
MultiOutput decoded_out;

#ifdef ARDUINO_ARCH_ESP32
  I2SStream i2s;
  StreamCopy copier(decoded_out, i2s);
#else
  #include "AudioTools/Disk/FileSystem.h"
  File i2s("./sound/hal1600.wav");
  WAVDecoder wav;
  // A file is read as fast as it is asked for: Throttle holds the data to real
  // time, otherwise the whole file is used up in a few milliseconds
  Throttle throttle(decoded_out);
  EncodedAudioStream decoder(&throttle, &wav);    // file -> WAV -> throttle -> meter
  StreamCopy copier(decoder, i2s);
#endif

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
    vu.begin(info);
  #else
    i2s.begin();
    vu.begin(info);
    throttle.begin(info);
    // the WAV header format replaces the I2S settings once it is parsed
    decoder.addNotifyAudioChange(throttle);
    decoder.addNotifyAudioChange(vu);
    decoder.begin();
  #endif
}

void loop(){
  copier.copy();

  left_pb.value = vu.value_left();
  right_pb.value = vu.value_right();

  gui_update();
}

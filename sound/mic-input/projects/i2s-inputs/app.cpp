#include <Lcd.h>
#include <Color.h>
#include <LcdCanvas.h>

#include "AudioTools.h"
#include <VuOutput.h>

#include "TrueType/NotoSans_Bold.h"

// static MainForm form({ 0, 0, TFT_WIDTH, TFT_HEIGHT });
static LcdCanvas<Color> canvas(tft);

AudioInfo info(I2S_SAMPLE_RATE, I2S_CHANNELS, I2S_BPS);

I2SStream i2s;
VuMeter vu(AUDIO_VU_RATIO);
MultiOutput decoded_out;
StreamCopy copier(decoded_out, i2s);

//320x480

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

    canvas.Init(Color::White);
    canvas.LoadFont(NotoSans_Bold, sizeof(NotoSans_Bold));

    // canvas.DrawImage(0, 30, 320, 180, espressif_logo_featured);
    canvas.DrawText(0, 220, 320, 20, "Connecting...", Color::Black, Color::White);

    // gui_init();
    // gui_set_input((int)1);

    auto cfg = i2s.defaultConfig(RX_MODE);
    cfg.copyFrom(info);
    cfg.is_master = I2S_MASTER;
    cfg.pin_ws = I2S_WS;
    cfg.pin_bck = I2S_BCK;
    cfg.pin_data = I2S_SD;

    // Decoders
    decoded_out.add(vu);
     //decoded_out.add(csv);

    i2s.begin(cfg);
    vu.begin(info);

    canvas.Clear(Color::Black);
}

void loop(){
  copier.copy();

  // left_pb.value = vu.value_left();
  // right_pb.value = vu.value_right();

  // gui_update();
}
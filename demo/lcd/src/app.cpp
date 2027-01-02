#include <Lcd.h>
#include <Color.h>
#include <LcdCanvas.h>

#include "TrueType/NotoSans_Bold.h"

#ifdef TFT_BL_LP5562
#include <LP5562.h>
LP5562 driver;
#endif

static LcdCanvas<Color> canvas(tft);

void setupLog()
{
#ifdef ARDUINO
  Serial.begin(115200);
  #if ARDUINO_USB_CDC_ON_BOOT
  // A zero timeout keeps optional logging from delaying application startup
  // when USB CDC is not connected or the host is not draining output.
  Serial.setTxTimeoutMs(0);
  #endif
#endif
}

void please_stand_by(LcdCanvas<Color>& canvas)
{
  const Color colors [] = { 
    Color::White, Color::Yellow, Color::Cyan, Color::NormalGreen, 
    Color::Magenta, Color::Red, Color::Blue, Color::Black 
  };

  const int height = fmin(TFT_WIDTH, TFT_HEIGHT);
  const int width = fmax(TFT_WIDTH, TFT_HEIGHT);

  const auto color_count = sizeof(colors) / sizeof(Color);
  const auto stripe_width = width / color_count;

  canvas.Clear(Color::Black);

  for (auto i=0; i<color_count-1; i++) {
    canvas.DrawFilledRect(i*stripe_width, 0, stripe_width, height, colors[i]);
  }

  const auto x = stripe_width/2;
  const auto y = (height - stripe_width) / 2;
  const auto w = width - stripe_width;

  canvas.DrawFilledRect(x, y, w, stripe_width, Color::Black);

  canvas.SetFont(0, 20);
  canvas.DrawText(x+5, y+5, w, stripe_width, "Please Stand By", Color::White, Color::Black);
}

void setup() 
{
  setupLog();

  #ifdef TFT_BL_LP5562
  driver.setRGBWBrightness(0, 0, 0, 255);
  #endif

  log_i("Initializing LCD...");

  canvas.Init(Color::White);
  canvas.LoadFont(NotoSans_Bold, sizeof(NotoSans_Bold));

  please_stand_by(canvas);

  // canvas.DrawImage(0, 30, 320, 180, espressif_logo_featured);
  // canvas.DrawText(0, 220, 320, 20, "Connecting...", Color::Black, Color::White);
  
  // form.Update(canvas);
  log_i("Initializing LCD...OK");
}

void loop()
{
  static uint32_t frames = 0;
  static uint32_t last_ms = millis();
  static char fps_text[16] = "FPS: --";

  please_stand_by(canvas);

  frames++;
  const uint32_t now = millis();
  if (now - last_ms >= 1000) {
    const float fps = frames * 1000.0f / (now - last_ms);
    snprintf(fps_text, sizeof(fps_text), "FPS: %.1f", fps);
    log_i("%s", fps_text);
    frames = 0;
    last_ms = now;
  }

  canvas.SetFont(0, 20);
  canvas.DrawText(5, 5, 120, 24, fps_text, Color::White, Color::Black);
  // form.Update(canvas);
}
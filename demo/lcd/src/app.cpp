#include <Lcd.h>
#include <Color.h>
#include <LcdCanvas.h>

#include "TrueType/NotoSans_Bold.h"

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

void setup() 
{
  setupLog();

  canvas.Init(Color::White);
  canvas.LoadFont(NotoSans_Bold, sizeof(NotoSans_Bold));

  // canvas.DrawImage(0, 30, 320, 180, espressif_logo_featured);
  canvas.DrawText(0, 220, 320, 20, "Connecting...", Color::Black, Color::White);
  
  // canvas.Clear(Color::Black);
  // form.Update(canvas);

# ifdef ARDUINO_ARCH_ESP32
  // LOGI("Core %d. Free heap (MB): %f ", xPortGetCoreID(), (esp_get_free_heap_size()/1024.0/1024));
# endif
}

void loop() 
{
  // form.Update(canvas);
}
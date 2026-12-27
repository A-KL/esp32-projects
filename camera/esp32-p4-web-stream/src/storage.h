#pragma once

#include <Arduino.h>
#include <LittleFS.h>
#include <MemoryCacheFS.h>
#include <SD_MMC.h>

// #include "esp_heap_caps.h"

#define WEB_ROOT "/wwwroot"

#if (STORAGE_MODE == 0)
  // Straight from flash: unsafe while the camera runs (see above)
  static fs::FS &WebFS = LittleFS;
#elif (STORAGE_MODE == 1)
  // WEB_ROOT copied into PSRAM at boot; LittleFS is unmounted afterwards
  static fs::MemoryCacheFS WebFS(&LittleFS);
#elif (STORAGE_MODE == 2)
  static fs::FS &WebFS = SD_MMC;
#endif

static bool SdInUse = false; 

static void setupStorage()
{
#if (STORAGE_MODE == 2)
  if (SD_MMC.begin(WEB_ROOT) && SD_MMC.exists("/index.html"))
  {
    log_i("Web files: SD card %s (%llu MB card)", WEB_ROOT, SD_MMC.cardSize() / (1024 * 1024));
  }
  else
  {
    log_e("No SD card or files are missing, unable to serve.");
  }
  return;
#endif

  if (!LittleFS.begin(false, WEB_ROOT))
  {
    log_e("LittleFS mount failed. Did you upload the filesystem image?");
    return;
  }

#if (STORAGE_MODE == 1)
  if (!WebFS.begin(WEB_ROOT))
  {
    log_e("No web files cached from LittleFS %s", WEB_ROOT);
  }
  LittleFS.end();   // nothing reads the flash from here on
#endif
}

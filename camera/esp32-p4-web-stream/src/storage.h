#pragma once

#include <Arduino.h>
#include <LittleFS.h>
#include <MemoryCacheFS.h>
#include <SD_MMC.h>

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
  if (SD_MMC.begin())
  {
    log_i("Web files: SD card (%llu MB card)", SD_MMC.cardSize() / (1024 * 1024));

    // if(!SD_MMC.exists(WEB_ROOT "/index.html"))
    // {
    //   log_e("SD: File doesn't exist");
    // }

  }
  else
  {
    log_e("No SD card or files are missing, unable to serve.");
  }
  return;
#endif

  if (!LittleFS.begin(false))
  {
    log_e("LittleFS mount failed. Did you upload the filesystem image?");
    return;
  }

#if (STORAGE_MODE == 1)
  if (!WebFS.begin())
  {
    log_e("No web files cached from LittleFS");
  }
  LittleFS.end();   // nothing reads the flash from here on
#endif
}

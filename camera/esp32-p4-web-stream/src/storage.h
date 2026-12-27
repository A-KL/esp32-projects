#pragma once

// Where the web files come from, in order of preference:
//   1. SD card, /wwwroot on the card: read on every request, so files can be changed on the card
//   2. LittleFS /wwwroot ("Upload Filesystem Image"), copied into PSRAM once at boot
//
// Never read the internal flash while the camera runs: a flash read pauses the cache, and the
// camera's DMA interrupt (DW-GDMA, IRAM-safe in the prebuilt core) still fires then into the
// MIPI-CSI callback, which is not cache-safe, and the chip panics with "Cache error".
// SD card reads go through the SDMMC controller and don't pause the cache, so they are safe.

#include <Arduino.h>
#include <LittleFS.h>
#include <MemoryCacheFS.h>
#include <SD_MMC.h>
// #include <vector>

#include "esp_heap_caps.h"

#define WEB_ROOT              "/wwwroot"

#if (STORAGE_MODE == 0)
  // Straight from flash: unsafe while the camera runs (see above)
  static fs::FS &WebFS = LittleFS;
#elif (STORAGE_MODE == 1)
  // WEB_ROOT copied into PSRAM at boot; LittleFS is unmounted afterwards
  static fs::MemoryCacheFS WebFS(&LittleFS);
#elif (STORAGE_MODE == 2)

#endif

struct file_t
{
  String path;
  uint8_t *data = nullptr;
  size_t size = 0;
};

static bool sdWebRoot = false;    // true: serve from SD_MMC WEB_ROOT
static std::vector<file_t> files; // otherwise: the PSRAM copy of LittleFS WEB_ROOT

// static void loadFile(std::vector<file_t>& files, File& f, size_t rootLen)
// {
//   file_t file;
//   file.path = String(f.path()).substring(rootLen);
//   file.size = f.size();
//   file.data = (uint8_t *)heap_caps_malloc(file.size ? file.size : 1, MALLOC_CAP_SPIRAM);

//   if (!file.data || f.read(file.data, file.size) != file.size)
//   {
//     log_e("Failed to load %s into RAM", f.path());
//     free(file.data);
//     return;
//   }
//   files.push_back(file);
// }

// static void filesToMemory(File dir, size_t rootLen)
// {
//   for (auto f = dir.openNextFile(); f; f = dir.openNextFile())
//   {
//     if (f.isDirectory())
//     {
//       filesToMemory(f, rootLen);
//       continue;
//     }
//     loadFile(files, f, rootLen);
//   }
// }

// // Copies everything under LittleFS WEB_ROOT into PSRAM and unmounts LittleFS again
// static void loadLittleFsToRam()
// {
//   if (!LittleFS.begin(false))
//   {
//     log_e("LittleFS mount failed. Did you upload the filesystem image?");
//     return;
//   }

//   File dir = LittleFS.open(WEB_ROOT);
//   if (dir && dir.isDirectory())
//   {
//     filesToMemory(dir, strlen(WEB_ROOT));
//   }
//   else
//   {
//     log_e("%s not found on LittleFS", WEB_ROOT);
//   }

//   dir.close();
//   LittleFS.end();

//   size_t total = 0;
//   for (auto &f : files)
//   {
//     total += f.size;
//   }
//   log_i("Web files: %u files (%u bytes) from LittleFS, copied into PSRAM", (unsigned)files.size(), (unsigned)total);
// }

// The SD card is used if it mounts and has WEB_ROOT/index.html. Call before setupVideo().
static void setupStorage()
{
  if (!LittleFS.begin(false))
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

  // if (SD_MMC.begin())
  // {
  //   if (SD_MMC.exists(WEB_ROOT "/index.html"))
  //   {
  //     sdWebRoot = true;
  //     log_i("Web files: SD card %s (%llu MB card)", WEB_ROOT, SD_MMC.cardSize() / (1024 * 1024));
  //     return;
  //   }
  //   log_w("SD card has no %s/index.html, using LittleFS", WEB_ROOT);
  //   SD_MMC.end();
  // }
  // else
  // {
  //   log_i("No SD card, using LittleFS + RAM");
  // }

  // loadLittleFsToRam();
}

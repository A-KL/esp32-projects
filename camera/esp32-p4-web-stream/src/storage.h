#pragma once

#include <LittleFS.h>

static void setupStorage()
{
  if (!LittleFS.begin(false))
  {
    log_e("LittleFS mount failed. Did you upload the filesystem image?");
  }
}
#pragma once

// Read-only file system that serves files from RAM (PSRAM).
// begin() copies every file under a folder of another, already mounted FS (e.g. LittleFS) into
// memory; afterwards open()/exists() never touch the other FS, so it can be unmounted.
// Paths are relative to that folder: with begin("/wwwroot"), "/wwwroot/app.js" opens as "/app.js".
//
// Files opened from it point into the cache: keep end() and begin() away from open files.

#include <map>
#include "sdkconfig.h"
#include "FS.h"
#include "FSImpl.h"

namespace fs {

struct MemoryCacheFile
{
  uint8_t *data = nullptr;
  size_t size = 0;
};

using MemoryCacheMap = std::map<String, MemoryCacheFile>;

class MemoryCacheFS : public FS {
public:
  explicit MemoryCacheFS(FS *innerFs);
  ~MemoryCacheFS();

  // Loads every file under root of the inner FS (which must be mounted) into the cache
  bool begin(const char *root = "/");
  void end();                 // frees the cache

  size_t totalBytes();        // bytes held in the cache
  size_t usedBytes();         // same as totalBytes(): the cache holds exactly what was loaded
  size_t fileCount() const { return _cache.size(); }

private:
  FS *_fs;
  MemoryCacheMap _cache;      // "/app.js" -> data

  static void loadFile(MemoryCacheMap &files, File &f, size_t rootLen);
  static void filesToMemory(MemoryCacheMap &files, File &dir, size_t rootLen);
};

}  // namespace fs

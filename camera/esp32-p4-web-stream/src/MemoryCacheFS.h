#pragma once 

#include <map>
#include "sdkconfig.h"
#include "FS.h"
#include "LittleFS.h"

namespace fs {

struct MemoryCacheFile
{
  // String path;
  uint8_t *data = nullptr;
  size_t size = 0;
};

// template<typename TFS>
class MemoryCacheFS : public FS {
public:
  MemoryCacheFS(LittleFSFS* innerFs);
  ~MemoryCacheFS();
  bool begin(bool formatOnFail = false, const char *basePath = "/littlefs", uint8_t maxOpenFiles = 10, const char *partitionLabel = "spiffs");
  size_t totalBytes();
  size_t usedBytes();
  void end();
private:
  char *partitionLabel_;
  LittleFSFS* _fs;
  std::map<String, MemoryCacheFile> _cache;

  static void loadFile(std::map<String, MemoryCacheFile>& files, File& f, size_t rootLen);
  static void filesToMemory(std::map<String, MemoryCacheFile>& files, File& dir, size_t rootLen);
};

}  // namespace fs

// #if !defined(NO_GLOBAL_INSTANCES) && !defined(NO_GLOBAL_LITTLEFS)
// extern fs::LittleFSFS LittleFS;
// #endif
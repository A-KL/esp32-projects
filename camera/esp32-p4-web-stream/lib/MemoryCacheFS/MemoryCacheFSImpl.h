#pragma once

// The file system behind MemoryCacheFS: looks paths up in the cache of the MemoryCacheFS
// that owns it. Read-only: opening for writing, rename, remove, mkdir and rmdir all fail.

#include "FS.h"
#include "FSImpl.h"
#include "MemoryCacheFS.h"

namespace fs {

class MemoryCacheFSImpl : public FSImpl {
public:
  explicit MemoryCacheFSImpl(const MemoryCacheMap *cache);

  FileImplPtr open(const char *path, const char *mode, const bool create) override;
  bool exists(const char *path) override;
  bool rename(const char *pathFrom, const char *pathTo) override;
  bool remove(const char *path) override;
  bool mkdir(const char *path) override;
  bool rmdir(const char *path) override;

private:
  const MemoryCacheMap *_cache;

  bool isDirectory(const String &path) const;
};

}  // namespace fs

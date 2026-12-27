#pragma once

// A directory of MemoryCacheFS: its entries are the files and subdirectories directly inside it.
// It refers to the cache, so the cache must outlive it (see MemoryCacheFS.h).

#include <vector>
#include "FS.h"
#include "FSImpl.h"
#include "MemoryCacheFS.h"

namespace fs {

class MemoryCacheDirImpl : public FileImpl {
public:
  MemoryCacheDirImpl(const String &path, const MemoryCacheMap &cache);

  size_t write(const uint8_t *buf, size_t size) override;
  size_t read(uint8_t *buf, size_t size) override;
  void flush() override;
  bool seek(uint32_t pos, SeekMode mode) override;
  size_t position() const override;
  size_t size() const override;
  bool setBufferSize(size_t size) override;
  void close() override;
  time_t getLastWrite() override;
  const char *path() const override;
  const char *name() const override;
  boolean isDirectory(void) override;
  FileImplPtr openNextFile(const char *mode) override;
  boolean seekDir(long position) override;
  String getNextFileName(void) override;
  String getNextFileName(bool *isDir) override;
  void rewindDirectory(void) override;
  operator bool() override;

private:
  struct entry_t
  {
    String path;
    bool isDir;
  };

  String _path;
  const MemoryCacheMap &_cache;
  std::vector<entry_t> _entries;
  size_t _next = 0;
  bool _open = true;
};

}  // namespace fs

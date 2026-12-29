#pragma once

// A file of MemoryCacheFS: read-only, reads come straight from the cached buffer.
// It points into the cache, so the cache entry must outlive it (see MemoryCacheFS.h).

#include "FS.h"
#include "FSImpl.h"
#include "MemoryCacheFS.h"

namespace fs {

class MemoryCacheFileImpl : public FileImpl {
public:
  MemoryCacheFileImpl(const String &path, const MemoryCacheFile &file);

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

  // "/fonts/a.woff2" -> "a.woff2" (points into path)
  static const char *baseName(const String &path);

private:
  String _path;
  MemoryCacheFile _file;
  size_t _pos = 0;
  bool _open = true;
};

}  // namespace fs

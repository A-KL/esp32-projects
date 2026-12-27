#include "MemoryCacheFS.h"

#include "esp_heap_caps.h"
#include "MemoryCacheFSImpl.h"
#include "MemoryCachePath.h"

using namespace fs;

// The impl keeps a pointer to _cache; the map is constructed right after the FS base,
// before anything can call open()
MemoryCacheFS::MemoryCacheFS(FS *innerFs)
  : FS(FSImplPtr(new MemoryCacheFSImpl(&_cache))), _fs(innerFs)
{}

MemoryCacheFS::~MemoryCacheFS()
{
  end();
}

bool MemoryCacheFS::begin(const char *root)
{
  end();

  if (!_fs)
  {
    return false;
  }

  String rootPath = normalizePath(root);
  File dir = _fs->open(rootPath);
  if (!dir || !dir.isDirectory())
  {
    log_e("%s is not a directory", rootPath.c_str());
    return false;
  }

  // Inner paths are "/wwwroot/app.js": cut the root off, keep the slash
  filesToMemory(_cache, dir, rootPath == "/" ? 0 : rootPath.length());
  dir.close();

  log_i("Cached %u files (%u bytes) from %s", (unsigned)_cache.size(), (unsigned)totalBytes(), rootPath.c_str());
  return !_cache.empty();
}

void MemoryCacheFS::end()
{
  for (auto &entry : _cache)
  {
    free(entry.second.data);
  }
  _cache.clear();
}

size_t MemoryCacheFS::totalBytes()
{
  size_t total = 0;
  for (auto &entry : _cache)
  {
    total += entry.second.size;
  }
  return total;
}

size_t MemoryCacheFS::usedBytes()
{
  return totalBytes();
}

void MemoryCacheFS::loadFile(MemoryCacheMap &files, File &f, size_t rootLen)
{
  MemoryCacheFile file;
  String path = normalizePath(String(f.path()).substring(rootLen).c_str());
  file.size = f.size();
  file.data = (uint8_t *)heap_caps_malloc(file.size ? file.size : 1, MALLOC_CAP_SPIRAM);

  if (!file.data || f.read(file.data, file.size) != file.size)
  {
    log_e("Failed to load %s into RAM", f.path());
    free(file.data);
    return;
  }
  files[path] = file;
}

void MemoryCacheFS::filesToMemory(MemoryCacheMap &files, File &dir, size_t rootLen)
{
  for (auto f = dir.openNextFile(); f; f = dir.openNextFile())
  {
    if (f.isDirectory())
    {
      filesToMemory(files, f, rootLen);
      continue;
    }
    loadFile(files, f, rootLen);
  }
}

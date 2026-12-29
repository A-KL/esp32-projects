#include "MemoryCacheDirImpl.h"

#include <set>
#include "MemoryCacheFileImpl.h"
#include "MemoryCachePath.h"

using namespace fs;

MemoryCacheDirImpl::MemoryCacheDirImpl(const String &path, const MemoryCacheMap &cache)
  : _path(path), _cache(cache)
{
  // Keys are sorted, so the entries come out in name order; files deeper down
  // show up once, as the subdirectory that holds them
  String prefix = dirPrefix(path);
  std::set<String> seen;
  for (auto &entry : cache)
  {
    if (!entry.first.startsWith(prefix))
    {
      continue;
    }
    int slash = entry.first.indexOf('/', prefix.length());
    String child = slash < 0 ? entry.first : entry.first.substring(0, slash);
    if (seen.insert(child).second)
    {
      _entries.push_back({child, slash >= 0});
    }
  }
}

// A directory has no contents of its own
size_t MemoryCacheDirImpl::write(const uint8_t *, size_t)
{
  return 0;
}

size_t MemoryCacheDirImpl::read(uint8_t *, size_t)
{
  return 0;
}

void MemoryCacheDirImpl::flush() {}

bool MemoryCacheDirImpl::seek(uint32_t, SeekMode)
{
  return false;
}

size_t MemoryCacheDirImpl::position() const
{
  return 0;
}

size_t MemoryCacheDirImpl::size() const
{
  return 0;
}

bool MemoryCacheDirImpl::setBufferSize(size_t)
{
  return false;
}

void MemoryCacheDirImpl::close()
{
  _open = false;
}

time_t MemoryCacheDirImpl::getLastWrite()
{
  return 0;
}

const char *MemoryCacheDirImpl::path() const
{
  return _path.c_str();
}

const char *MemoryCacheDirImpl::name() const
{
  return MemoryCacheFileImpl::baseName(_path);
}

boolean MemoryCacheDirImpl::isDirectory(void)
{
  return true;
}

FileImplPtr MemoryCacheDirImpl::openNextFile(const char *)
{
  if (!_open || _next >= _entries.size())
  {
    return FileImplPtr();
  }
  const entry_t &e = _entries[_next++];
  if (e.isDir)
  {
    return std::make_shared<MemoryCacheDirImpl>(e.path, _cache);
  }
  return std::make_shared<MemoryCacheFileImpl>(e.path, _cache.at(e.path));
}

boolean MemoryCacheDirImpl::seekDir(long position)
{
  if (position < 0 || (size_t)position > _entries.size())
  {
    return false;
  }
  _next = position;
  return true;
}

String MemoryCacheDirImpl::getNextFileName(void)
{
  return getNextFileName(nullptr);
}

String MemoryCacheDirImpl::getNextFileName(bool *isDir)
{
  if (!_open || _next >= _entries.size())
  {
    return "";
  }
  const entry_t &e = _entries[_next++];
  if (isDir)
  {
    *isDir = e.isDir;
  }
  return e.path;
}

void MemoryCacheDirImpl::rewindDirectory(void)
{
  _next = 0;
}

MemoryCacheDirImpl::operator bool()
{
  return _open;
}

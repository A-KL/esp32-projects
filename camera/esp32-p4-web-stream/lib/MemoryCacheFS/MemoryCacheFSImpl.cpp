#include "MemoryCacheFSImpl.h"

#include "MemoryCacheDirImpl.h"
#include "MemoryCacheFileImpl.h"
#include "MemoryCachePath.h"

using namespace fs;

MemoryCacheFSImpl::MemoryCacheFSImpl(const MemoryCacheMap *cache) : _cache(cache) {}

FileImplPtr MemoryCacheFSImpl::open(const char *path, const char *mode, const bool)
{
  if (mode && mode[0] != 'r')
  {
    log_e("MemoryCacheFS is read-only, can't open %s with mode %s", path, mode);
    return FileImplPtr();
  }

  String p = normalizePath(path);
  auto it = _cache->find(p);
  if (it != _cache->end())
  {
    return std::make_shared<MemoryCacheFileImpl>(p, it->second);
  }
  if (isDirectory(p))
  {
    return std::make_shared<MemoryCacheDirImpl>(p, *_cache);
  }
  return FileImplPtr();
}

bool MemoryCacheFSImpl::exists(const char *path)
{
  String p = normalizePath(path);
  return _cache->count(p) > 0 || isDirectory(p);
}

bool MemoryCacheFSImpl::rename(const char *, const char *)
{
  return false;
}

bool MemoryCacheFSImpl::remove(const char *)
{
  return false;
}

bool MemoryCacheFSImpl::mkdir(const char *)
{
  return false;
}

bool MemoryCacheFSImpl::rmdir(const char *)
{
  return false;
}

// A directory exists if some cached file is inside it; "/" always exists
bool MemoryCacheFSImpl::isDirectory(const String &path) const
{
  if (path == "/")
  {
    return true;
  }
  String prefix = dirPrefix(path);
  auto it = _cache->lower_bound(prefix);
  return it != _cache->end() && it->first.startsWith(prefix);
}

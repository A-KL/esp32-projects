#include "MemoryCacheFileImpl.h"

#include <algorithm>
#include <string.h>

using namespace fs;

MemoryCacheFileImpl::MemoryCacheFileImpl(const String &path, const MemoryCacheFile &file)
  : _path(path), _file(file)
{}

const char *MemoryCacheFileImpl::baseName(const String &path)
{
  int slash = path.lastIndexOf('/');
  return path.c_str() + slash + 1;
}

size_t MemoryCacheFileImpl::write(const uint8_t *, size_t)
{
  return 0;   // read-only
}

size_t MemoryCacheFileImpl::read(uint8_t *buf, size_t size)
{
  if (!_open || _pos >= _file.size)
  {
    return 0;
  }
  size_t n = std::min(size, _file.size - _pos);
  memcpy(buf, _file.data + _pos, n);
  _pos += n;
  return n;
}

void MemoryCacheFileImpl::flush() {}

bool MemoryCacheFileImpl::seek(uint32_t pos, SeekMode mode)
{
  int64_t target = pos;
  if (mode == SeekCur)
  {
    target = (int64_t)_pos + pos;
  }
  else if (mode == SeekEnd)
  {
    target = (int64_t)_file.size - pos;
  }
  if (target < 0 || target > (int64_t)_file.size)
  {
    return false;
  }
  _pos = target;
  return true;
}

size_t MemoryCacheFileImpl::position() const
{
  return _pos;
}

size_t MemoryCacheFileImpl::size() const
{
  return _file.size;
}

bool MemoryCacheFileImpl::setBufferSize(size_t)
{
  return true;
}

void MemoryCacheFileImpl::close()
{
  _open = false;
}

time_t MemoryCacheFileImpl::getLastWrite()
{
  return 0;
}

const char *MemoryCacheFileImpl::path() const
{
  return _path.c_str();
}

const char *MemoryCacheFileImpl::name() const
{
  return baseName(_path);
}

boolean MemoryCacheFileImpl::isDirectory(void)
{
  return false;
}

// A file has no directory entries
FileImplPtr MemoryCacheFileImpl::openNextFile(const char *)
{
  return FileImplPtr();
}

boolean MemoryCacheFileImpl::seekDir(long)
{
  return false;
}

String MemoryCacheFileImpl::getNextFileName(void)
{
  return "";
}

String MemoryCacheFileImpl::getNextFileName(bool *isDir)
{
  if (isDir)
  {
    *isDir = false;
  }
  return "";
}

void MemoryCacheFileImpl::rewindDirectory(void) {}

MemoryCacheFileImpl::operator bool()
{
  return _open;
}

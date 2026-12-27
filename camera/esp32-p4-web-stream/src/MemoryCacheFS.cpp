#include "MemoryCacheFS.h"

#include "vfs_api.h"

extern "C" {
#include <sys/unistd.h>
#include <sys/stat.h>
#include <dirent.h>
}

using namespace fs;

class MemoryCacheFSImpl : public VFSImpl {
public:
  MemoryCacheFSImpl();
  virtual ~MemoryCacheFSImpl() {}
};

MemoryCacheFSImpl::MemoryCacheFSImpl() {}

MemoryCacheFS::MemoryCacheFS(LittleFSFS* innerFs) 
: FS(FSImplPtr(new MemoryCacheFSImpl())), partitionLabel_(NULL), _fs(innerFs) 
{}

MemoryCacheFS::~MemoryCacheFS() {
  if (partitionLabel_) {
    free(partitionLabel_);
    partitionLabel_ = NULL;
  }
}

bool MemoryCacheFS::begin(bool formatOnFail, const char *basePath, uint8_t maxOpenFiles, const char *partitionLabel) {
  auto state = _fs->begin(formatOnFail, basePath, maxOpenFiles, partitionLabel);
  if (!state) {
    return false;
  }

  File dir = LittleFS.open(basePath);
  if (dir && dir.isDirectory())
  {
    filesToMemory(_cache, dir, strlen(basePath));
  }
  else
  {
    // log_e("%s not found on LittleFS", WEB_ROOT);
  }

  dir.close();
  LittleFS.end();

  return true;
}

void MemoryCacheFS::end() {
  _fs->end();
}

size_t MemoryCacheFS::totalBytes() {
  return _fs->totalBytes();
}

size_t MemoryCacheFS::usedBytes() {
  return _fs->usedBytes();
}

void MemoryCacheFS::loadFile(std::map<String, MemoryCacheFile>& files, File& f, size_t rootLen)
{
  MemoryCacheFile file;
  //file.path = String(f.path()).substring(rootLen);
  auto path = String(f.path()).substring(rootLen);
  file.size = f.size();
  file.data = (uint8_t *)heap_caps_malloc(file.size ? file.size : 1, MALLOC_CAP_SPIRAM);

  if (!file.data || f.read(file.data, file.size) != file.size)
  {
    log_e("Failed to load %s into RAM", f.path());
    free(file.data);
    return;
  }
  files.insert({path, file});
}

void MemoryCacheFS::filesToMemory(std::map<String, MemoryCacheFile>& files, File& dir, size_t rootLen)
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
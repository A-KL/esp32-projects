#pragma once

// Path helpers shared by MemoryCacheFS and its file/directory implementations.
// Cache keys are normalized paths: "/app.js", "/fonts/a.woff2".

#include <Arduino.h>

namespace fs {

// "app.js", "/app.js/", "//app.js" -> "/app.js"; "" -> "/"
inline String normalizePath(const char *path)
{
  String p = path ? path : "";
  if (!p.startsWith("/"))
  {
    p = "/" + p;
  }
  while (p.indexOf("//") >= 0)
  {
    p.replace("//", "/");
  }
  if (p.length() > 1 && p.endsWith("/"))
  {
    p.remove(p.length() - 1);
  }
  return p;
}

// Prefix that every entry inside directory dir starts with: "/" -> "/", "/fonts" -> "/fonts/"
inline String dirPrefix(const String &dir)
{
  return dir == "/" ? dir : dir + "/";
}

}  // namespace fs

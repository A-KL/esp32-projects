#pragma once 

// STREAMON creates the MIPI-CSI controller with heap_caps_calloc(MALLOC_CAP_DEFAULT), and its
// DMA callback context must be in internal RAM. The Arduino core adds PSRAM to the heap at
// runtime, which puts it first in the allocator's search order, so MALLOC_CAP_DEFAULT
// allocations land in PSRAM and the CSI driver refuses to start ("user context not in internal RAM").
// heap_caps_calloc is wrapped (-Wl,--wrap=heap_caps_calloc in platformio.ini) so that while
// the camera starts, MALLOC_CAP_DEFAULT requests try internal RAM first.
static volatile bool s_preferInternalDefaultAlloc = false;

extern "C" void *__real_heap_caps_calloc(size_t n, size_t size, uint32_t caps);

extern "C" void *__wrap_heap_caps_calloc(size_t n, size_t size, uint32_t caps)
{
  if (s_preferInternalDefaultAlloc && caps == MALLOC_CAP_DEFAULT)
  {
    void *p = __real_heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (p)
    {
      return p;
    }
  }
  return __real_heap_caps_calloc(n, size, caps);
}

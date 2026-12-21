#define INCL_DOSERRORS
#define INCL_DOSMEMMGR
#define INCL_EXAPIS
#define __STDC_LIMIT_MACROS
#include <os2.h>
#include <stdint.h>

#include "os2_virtual_memory.hpp"

// Match the allocation granularity exposed to HotSpot by GetSystemInfo.
static const size_t reservation_granularity = 64 * 1024;

static char* reserve_object(size_t bytes, char* requested) {
  PVOID base = requested;
  const uintptr_t high_arena_start = 512UL * 1024 * 1024;
  ULONG flags = PAG_READ | PAG_WRITE;
  if (requested == NULL || reinterpret_cast<uintptr_t>(requested) >= high_arena_start) {
    flags |= OBJ_ANY;
  }
  if (requested != NULL) {
    flags |= OBJ_LOCATION;
  }
  if (DosAllocMemEx(&base, bytes, flags) != NO_ERROR) {
    return NULL;
  }
  if (requested != NULL && base != requested) {
    DosFreeMemEx(base);
    return NULL;
  }
  return static_cast<char*>(base);
}

char* os2_reserve_pages(size_t bytes, char* requested, size_t alignment) {
  if (bytes == 0 || bytes % reservation_granularity != 0 ||
      alignment < reservation_granularity || (alignment & (alignment - 1)) != 0 ||
      (reinterpret_cast<uintptr_t>(requested) & (alignment - 1)) != 0) {
    return NULL;
  }
  char* base = reserve_object(bytes, requested);
  if (base == NULL || (reinterpret_cast<uintptr_t>(base) & (alignment - 1)) == 0) {
    return base;
  }
  if (DosFreeMemEx(base) != NO_ERROR || bytes > SIZE_MAX - alignment) {
    return NULL;
  }

  // Release the temporary object in full before requesting the aligned one.
  char* temporary = reserve_object(bytes + alignment, NULL);
  if (temporary == NULL) {
    return NULL;
  }
  const size_t offset = (-reinterpret_cast<uintptr_t>(temporary)) & (alignment - 1);
  char* aligned = temporary + offset;
  if (DosFreeMemEx(temporary) != NO_ERROR) {
    return NULL;
  }
  return reserve_object(bytes, aligned);
}

static bool query_page_run(char* base, size_t bytes, ULONG& length, ULONG& attributes) {
  length = bytes;
  return DosQueryMem(base, &length, &attributes) == NO_ERROR &&
         length != 0 && length <= bytes && (attributes & PAG_FREE) == 0;
}

static bool release_object(char* base, size_t bytes, bool allow_committed) {
  const uintptr_t address = reinterpret_cast<uintptr_t>(base);
  if (base == NULL || bytes == 0 || bytes % reservation_granularity != 0 ||
      address % reservation_granularity != 0 || bytes > UINTPTR_MAX - address) {
    return false;
  }
  char* cursor = base;
  size_t remaining = bytes;
  while (remaining != 0) {
    ULONG length, attributes;
    if (!query_page_run(cursor, remaining, length, attributes) ||
        (attributes & PAG_SHARED) != 0 ||
        (!allow_committed && (attributes & PAG_COMMIT) != 0) ||
        ((attributes & PAG_BASE) != 0) != (cursor == base)) {
      return false;
    }
    cursor += length;
    remaining -= length;
  }
  ULONG length = 1, attributes = 0;
  const APIRET rc = DosQueryMem(cursor, &length, &attributes);
  if (rc != ERROR_INVALID_ADDRESS &&
      (rc != NO_ERROR || (attributes & (PAG_FREE | PAG_BASE)) == 0)) {
    return false;
  }
  return DosFreeMemEx(base) == NO_ERROR;
}

bool os2_release_pages(char* base, size_t bytes) {
  return release_object(base, bytes, true);
}

bool os2_release_uncommitted_pages(char* base, size_t bytes) {
  return release_object(base, bytes, false);
}

bool os2_commit_pages(char* base, size_t bytes, bool executable) {
  if (bytes == 0) {
    return true;
  }
  const ULONG access_mask = PAG_READ | PAG_WRITE | PAG_EXECUTE;
  const ULONG access = PAG_READ | PAG_WRITE | (executable ? PAG_EXECUTE : 0);
  const ULONG flags = PAG_COMMIT | access;
  const APIRET rc = DosSetMem(base, bytes, flags);
  if (rc != ERROR_ACCESS_DENIED) {
    return rc == NO_ERROR;
  }

  // OS/2 rejects a range containing pages already in the requested state.
  // On that error, process each run of pages with the same attributes.
  while (bytes != 0) {
    ULONG length, attributes;
    if (!query_page_run(base, bytes, length, attributes)) {
      return false;
    }

    const bool committed = (attributes & PAG_COMMIT) != 0;
    if (!committed) {
      if (DosSetMem(base, length, flags) != NO_ERROR) {
        return false;
      }
    } else if ((attributes & access_mask) != access) {
      if (DosSetMem(base, length, access) != NO_ERROR) {
        return false;
      }
    }
    base += length;
    bytes -= length;
  }
  return true;
}

bool os2_decommit_pages(char* base, size_t bytes) {
  // Decommit at most one contiguous run. A failed request must not discard
  // the contents of some pages while the caller still considers them live.
  const char* const range_base = base;
  char* committed_base = NULL;
  size_t committed_bytes = 0;
  while (bytes != 0) {
    ULONG length, attributes;
    if (!query_page_run(base, bytes, length, attributes) ||
        (attributes & PAG_SHARED) != 0 ||
        (base != range_base && (attributes & PAG_BASE) != 0)) {
      return false;
    }
    if ((attributes & PAG_COMMIT) != 0) {
      if (committed_base == NULL) {
        committed_base = base;
      } else if (base != committed_base + committed_bytes) {
        return false;
      }
      committed_bytes += length;
    }
    base += length;
    bytes -= length;
  }
  return committed_bytes == 0 ||
         DosSetMem(committed_base, committed_bytes, PAG_DECOMMIT) == NO_ERROR;
}

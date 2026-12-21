#define INCL_DOSMEMMGR
#define INCL_DOSMISC
#include <os2.h>
#include <stdint.h>
#include <stdio.h>

#include "os2_virtual_memory.hpp"

static bool check_page(char* base, ULONG page_size, ULONG expected) {
  ULONG length = page_size;
  ULONG flags = 0;
  const APIRET rc = DosQueryMem(base, &length, &flags);
  const ULONG mask = PAG_COMMIT | PAG_EXECUTE | PAG_WRITE | PAG_READ | PAG_FREE;
  if (rc == 0 && length == page_size && (flags & mask) == expected) {
    return true;
  }
  fprintf(stderr, "Unexpected page state: rc=%lu length=%lu flags=%#lx expected=%#lx\n",
          (unsigned long)rc, (unsigned long)length, (unsigned long)(flags & mask),
          (unsigned long)expected);
  return false;
}

static bool exercise(char* base, ULONG page_size) {
  const ULONG rw = PAG_READ | PAG_WRITE;
  const ULONG rwx = rw | PAG_EXECUTE;
  const ULONG size = 3 * page_size;
  char* middle = base + page_size;
  char* reference = base + size;
  ULONG reference_length = page_size;
  ULONG reference_flags = 0;
  if (DosSetMem(reference, page_size, PAG_COMMIT | rwx) != 0 ||
      DosQueryMem(reference, &reference_length, &reference_flags) != 0 ||
      (reference_flags & (PAG_COMMIT | rw)) != (PAG_COMMIT | rw)) {
    return false;
  }
  const ULONG committed_exec = PAG_COMMIT | rw | (reference_flags & PAG_EXECUTE);
  printf("Native execute reference flags=%#lx\n", (unsigned long)reference_flags);

  if (!os2_commit_pages(middle, page_size, false)) {
    return false;
  }
  middle[0] = 42;
  if (DosSetMem(middle, page_size, PAG_READ) != 0 ||
      !os2_commit_pages(base, size, true) || middle[0] != 42 ||
      !check_page(base, page_size, committed_exec) ||
      !check_page(middle, page_size, committed_exec) ||
      !check_page(middle + page_size, page_size, committed_exec)) {
    return false;
  }
  if (!os2_commit_pages(middle, page_size, false) || middle[0] != 42 ||
      !check_page(middle, page_size, PAG_COMMIT | rw) ||
      !check_page(base, page_size, committed_exec)) {
    return false;
  }
  if (!os2_decommit_pages(middle, page_size)) {
    fputs("Could not decommit the middle page\n", stderr);
    return false;
  }
  if (os2_decommit_pages(base, size)) {
    fputs("Disjoint commitment was accepted for decommit\n", stderr);
    return false;
  }
  if (!check_page(base, page_size, committed_exec) ||
      !check_page(middle + page_size, page_size, committed_exec) ||
      !os2_decommit_pages(base, 2 * page_size) ||
      !os2_decommit_pages(base, size)) {
    return false;
  }
  for (unsigned page = 0; page < 3; ++page) {
    if (!check_page(base + page * page_size, page_size, rw)) {
      return false;
    }
  }
  return check_page(reference, page_size, committed_exec) &&
         os2_commit_pages(base, size, false) && middle[0] == 0;
}

static bool exercise_reservation(ULONG page_size) {
  const ULONG alignment = 2 * 1024 * 1024;
  const ULONG granularity = 64 * 1024;
  const ULONG bytes = 2 * granularity;
  char* base = os2_reserve_pages(bytes, NULL, alignment);
  if (base == NULL || reinterpret_cast<uintptr_t>(base) % alignment != 0) {
    fputs("Could not reserve an aligned object\n", stderr);
    return false;
  }

  printf("Aligned reservation base=%p bytes=%lu\n", (void*)base, (unsigned long)bytes);
  const ULONG rw = PAG_READ | PAG_WRITE;
  if (!check_page(base, page_size, rw) ||
      !os2_commit_pages(base + page_size, page_size, false)) {
    return false;
  }
  base[page_size] = 42;
  if (os2_reserve_pages(bytes, base, alignment) != NULL ||
      os2_release_pages(base, granularity) ||
      os2_release_pages(base + granularity, granularity) ||
      os2_release_pages(base, bytes + granularity) ||
      os2_release_uncommitted_pages(base, bytes)) {
    fputs("A collision or an invalid release was accepted\n", stderr);
    return false;
  }
  if (base[page_size] != 42 || !os2_release_pages(base, bytes)) {
    fputs("Could not release the owned object\n", stderr);
    return false;
  }
  char* exact = os2_reserve_pages(bytes, base, alignment);
  if (exact != base || !check_page(exact, page_size, rw) ||
      !os2_release_uncommitted_pages(exact, bytes)) {
    fputs("Exact reservation after release failed\n", stderr);
    return false;
  }

  PVOID low;
  if (DosAllocMem(&low, bytes, rw) != 0 || DosFreeMem(low) != 0) {
    return false;
  }
  exact = os2_reserve_pages(bytes, static_cast<char*>(low), granularity);
  if (exact != low) {
    fprintf(stderr, "Exact reservation in the low arena failed: requested=%p returned=%p\n",
            low, (void*)exact);
    return false;
  }
  if (!os2_release_pages(exact, bytes)) {
    ULONG length = 1, attributes = 0;
    const APIRET rc = DosQueryMem(exact + bytes, &length, &attributes);
    fprintf(stderr, "Low-arena release failed: base=%p next_rc=%lu next_flags=%#lx\n",
            (void*)exact, (unsigned long)rc, (unsigned long)attributes);
    return false;
  }
  printf("Exact reservation at the low-arena address %p passed\n", low);
  return true;
}

int main() {
  ULONG page_size;
  PVOID object;
  if (!os2_commit_pages(NULL, 0, false) || !os2_decommit_pages(NULL, 0) ||
      DosQuerySysInfo(QSV_PAGE_SIZE, QSV_PAGE_SIZE, &page_size, sizeof(page_size)) != 0 ||
      DosAllocMem(&object, 4 * page_size, PAG_READ | PAG_WRITE) != 0) {
    fputs("Memory probe setup failed\n", stderr);
    return 1;
  }
  const bool passed = exercise(static_cast<char*>(object), page_size);
  if (DosFreeMem(object) != 0 || !passed) {
    fputs("Memory commitment probe failed\n", stderr);
    return 1;
  }
  if (os2_commit_pages(static_cast<char*>(object), page_size, false) ||
      os2_decommit_pages(static_cast<char*>(object), page_size)) {
    fputs("A released address was accepted\n", stderr);
    return 1;
  }
  puts("PASS native memory commitment");
  if (!exercise_reservation(page_size)) {
    return 1;
  }
  puts("PASS native memory reservation and release");
  return 0;
}

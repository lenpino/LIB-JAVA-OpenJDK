#ifndef OS_OS2_VM_OS2_VIRTUAL_MEMORY_HPP
#define OS_OS2_VM_OS2_VIRTUAL_MEMORY_HPP

#include <stddef.h>

char* os2_reserve_pages(size_t bytes, char* requested, size_t alignment);
bool os2_release_pages(char* base, size_t bytes);
bool os2_release_uncommitted_pages(char* base, size_t bytes);
bool os2_split_reserved_memory(char* base, size_t bytes, size_t split, bool realloc);
bool os2_commit_pages(char* base, size_t bytes, bool executable);
bool os2_decommit_pages(char* base, size_t bytes);
bool os2_unmap_archive_region(char* base, size_t bytes, bool executable);
char* os2_load_archive_region(int fd, size_t offset, char* requested,
                              size_t bytes, bool read_only, bool executable);
bool os2_protect_region(char* base, size_t bytes, bool read_only, bool executable);

#endif

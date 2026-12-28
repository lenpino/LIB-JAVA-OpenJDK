#ifndef OS_OS2_VM_OS2_FS_HPP
#define OS_OS2_VM_OS2_FS_HPP

// The 32-bit OS/2 kernel expects the native TIB selector in FS on entry.
// A caller reached through the compatibility JDK can have another selector.
inline unsigned short os2_enter_native_fs() {
  const unsigned short tib_selector = 0x150b;
  unsigned short previous;
  __asm__ volatile ("movw %%fs, %0\n\tmovw %1, %%fs"
                    : "=&r"(previous) : "r"(tib_selector) : "memory");
  return previous;
}

inline void os2_restore_fs(unsigned short previous) {
  __asm__ volatile ("movw %0, %%fs" : : "r"(previous) : "memory");
}

#endif

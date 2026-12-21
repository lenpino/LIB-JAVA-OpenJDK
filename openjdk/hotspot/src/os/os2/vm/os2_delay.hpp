#ifndef OS_OS2_VM_OS2_DELAY_HPP
#define OS_OS2_VM_OS2_DELAY_HPP

#include <os2sel.h>

// Contract: callers enter with their current FS selector. RestoreOS2FS saves
// it and installs OS/2's native TIB selector (0x150b) for DosSleep. Restore
// the saved selector after every normal API return, including error returns.
// This does not provide cleanup for nonlocal exception unwinding.
#undef DosSleep
inline os2_APIRET os2_delay(os2_ULONG millis) {
  const unsigned short saved_fs = RestoreOS2FS();
  const os2_APIRET result = DosSleep(millis);
  SetFS(saved_fs);
  return result;
}

#endif

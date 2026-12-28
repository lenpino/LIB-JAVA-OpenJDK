#ifndef OS_OS2_VM_OS2_PARK_EVENT_HPP
#define OS_OS2_VM_OS2_PARK_EVENT_HPP

#include "os2_fs.hpp"
#include "utilities/debug.hpp"
#include "utilities/globalDefinitions.hpp"

#undef DosCreateEventSem
#undef DosPostEventSem
#undef DosQuerySysInfo
#undef DosResetEventSem
#undef DosWaitEventSem

inline os2_HEV os2_create_park_event() {
  os2_HEV event;
  const unsigned short saved_fs = os2_enter_native_fs();
  const os2_APIRET rc = DosCreateEventSem(NULL, &event, 0, FALSE);
  os2_restore_fs(saved_fs);
  guarantee(rc == os2_NO_ERROR, "Could not create park event");
  return event;
}

inline bool os2_consume_park_permit(volatile int* state) {
  return __sync_bool_compare_and_swap(state, 1, 0);
}

inline void os2_unpark(os2_HEV event, volatile int* state) {
  // Publish with a release fence even when a permit is already outstanding.
  __sync_synchronize();
  if (__sync_lock_test_and_set(state, 1) == -1) {
    const unsigned short saved_fs = os2_enter_native_fs();
    const os2_APIRET rc = DosPostEventSem(event);
    os2_restore_fs(saved_fs);
    guarantee(rc == os2_NO_ERROR || rc == os2_ERROR_ALREADY_POSTED,
              "Could not post park event");
  }
}

inline os2_ULONG os2_park_clock() {
  os2_ULONG now;
  const unsigned short saved_fs = os2_enter_native_fs();
  const os2_APIRET rc = DosQuerySysInfo(os2_QSV_MS_COUNT, os2_QSV_MS_COUNT,
                                       &now, sizeof(now));
  os2_restore_fs(saved_fs);
  guarantee(rc == os2_NO_ERROR, "Could not query park clock");
  return now;
}

// A single waiter owns reset and consumption. The DOS event only prompts a
// recheck of the permit. A late post from an earlier wait may wake this one.
inline bool os2_park(os2_HEV event, volatile int* state, jlong millis) {
  const int initial = __sync_val_compare_and_swap(state, 0, -1);
  if (initial != 0) {
    guarantee(initial == 1 && os2_consume_park_permit(state),
              "Invalid park permit");
    return true;
  }

  const bool timed = millis >= 0;
  const os2_ULONG max_slice = 0x10000000;
  os2_ULONG previous = timed ? os2_park_clock() : 0;
  while (true) {
    os2_ULONG count;
    unsigned short saved_fs = os2_enter_native_fs();
    os2_APIRET rc = DosResetEventSem(event, &count);
    os2_restore_fs(saved_fs);
    guarantee(rc == os2_NO_ERROR || rc == os2_ERROR_ALREADY_RESET,
              "Could not reset park event");

    // Reset before checking the permit so a current signal cannot be lost.
    if (os2_consume_park_permit(state)) {
      return true;
    }
    if (timed && millis <= 0) {
      // Cancel only the currently registered wait. If unpark won, consume
      // that permit. If expiration won, a later unpark leaves a new permit.
      if (__sync_bool_compare_and_swap(state, -1, 0)) {
        return false;
      }
      guarantee(os2_consume_park_permit(state), "Invalid expired park permit");
      return true;
    }

    const os2_ULONG slice = timed
        ? (millis > max_slice ? max_slice : (os2_ULONG)millis)
        : os2_SEM_INDEFINITE_WAIT;
    saved_fs = os2_enter_native_fs();
    rc = DosWaitEventSem(event, slice);
    os2_restore_fs(saved_fs);
    guarantee(rc == os2_NO_ERROR || rc == os2_ERROR_INTERRUPT ||
              (timed && rc == os2_ERROR_TIMEOUT), "Could not wait for park event");

    if (timed) {
      const os2_ULONG now = os2_park_clock();
      const os2_ULONG elapsed = now - previous;
      millis -= rc == os2_ERROR_TIMEOUT && elapsed < slice ? slice : elapsed;
      previous = now;
    }
  }
}

#endif

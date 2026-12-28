#define INCL_DOSERRORS
#define INCL_DOSMISC
#define INCL_DOSPROCESS
#define INCL_DOSSEMAPHORES
#include <os2wrap2.h>
#include "os2_park_event.hpp"

#undef DosCloseEventSem
#undef DosCreateThread
#undef DosSleep
#undef DosWaitThread

#include <stdio.h>
#include <stdlib.h>

enum { visibility_rounds = 300, race_rounds = 24, wait_limit = 3000 };
enum { stale_timeout = 700, stale_delay = 500, stale_limit = 1000 };

static os2_HEV park_event;
static os2_HEV ready;
static os2_HEV received;
static volatile int permit;
static unsigned int first_word;
static unsigned int second_word;
static int won_before_timeout;
static os2_ULONG observed_stale_wait;

void report_vm_error(const char* file, int line, const char* message, const char* detail) {
  fprintf(stderr, "%s:%d %s %s\n", file, line, message, detail);
  exit(EXIT_FAILURE);
}

extern "C" void breakpoint() {
  abort();
}

static void check(bool condition, const char* message) {
  if (!condition) {
    fprintf(stderr, "%s\n", message);
    exit(EXIT_FAILURE);
  }
}

static bool wait_and_reset(os2_HEV event) {
  os2_ULONG count;
  return DosWaitEventSem(event, wait_limit) == os2_NO_ERROR &&
         DosResetEventSem(event, &count) == os2_NO_ERROR;
}

static void _System receive(os2_ULONG unused) {
  (void)unused;
  const os2_ULONG start = os2_park_clock();
  if (DosPostEventSem(ready) != os2_NO_ERROR ||
      os2_park(park_event, &permit, stale_timeout)) {
    return;
  }
  observed_stale_wait = os2_park_clock() - start;
  if (observed_stale_wait < stale_timeout || observed_stale_wait > stale_limit ||
      DosPostEventSem(received) != os2_NO_ERROR) {
    return;
  }
  for (unsigned int round = 1; round <= visibility_rounds + race_rounds; ++round) {
    if (DosPostEventSem(ready) != os2_NO_ERROR) {
      return;
    }

    const bool race = round > visibility_rounds;
    if (os2_park(park_event, &permit, race ? 1 : wait_limit)) {
      won_before_timeout += race;
    } else if (!race || !os2_park(park_event, &permit, wait_limit)) {
      return;
    }

    // No additional producer-to-consumer synchronization before these reads.
    if (first_word != round || second_word != ~round ||
        os2_park(park_event, &permit, 0)) {
      return;
    }
    if (DosPostEventSem(received) != os2_NO_ERROR) {
      return;
    }
  }
}

int main() {
  park_event = os2_create_park_event();
  ready = os2_create_park_event();
  received = os2_create_park_event();

  os2_unpark(park_event, &permit);
  os2_unpark(park_event, &permit);
  check(os2_park(park_event, &permit, 0), "Missing preposted permit");
  check(!os2_park(park_event, &permit, 1), "Duplicate post left a second permit");
  check(DosPostEventSem(park_event) == os2_NO_ERROR, "Could not arrange a stale wake");
  const os2_ULONG start = os2_park_clock();
  check(!os2_park(park_event, &permit, 30), "Stale wake became a permit");
  check(os2_park_clock() - start >= 30, "Stale wake shortened the wait");

  os2_TID worker;
  check(DosCreateThread(&worker, receive, 0, os2_CREATE_READY, 65536) == os2_NO_ERROR,
        "Could not create receiver");
  check(wait_and_reset(ready), "Receiver did not prepare the stale-wake case");
  const os2_ULONG limit_started = os2_park_clock();
  while (__sync_val_compare_and_swap(&permit, -1, -1) != -1) {
    check(os2_park_clock() - limit_started < 120, "Receiver did not register the wait");
    check(DosSleep(1) == os2_NO_ERROR, "Could not yield to the receiver");
  }
  check(DosSleep(stale_delay) == os2_NO_ERROR, "Could not delay the stale wake");
  check(os2_park_clock() - limit_started < stale_timeout - 50,
        "Stale-wake injection missed the timed wait");
  check(DosPostEventSem(park_event) == os2_NO_ERROR, "Could not inject a stale wake");
  check(wait_and_reset(received), "Stale wake interrupted the registered wait");
  for (unsigned int round = 1; round <= visibility_rounds + race_rounds; ++round) {
    check(wait_and_reset(ready), "Receiver did not reach the next park");
    if (round > visibility_rounds && round % 2 == 0) {
      check(DosSleep(25) == os2_NO_ERROR, "Could not delay the racing post");
    }
    first_word = round;
    second_word = ~round;
    os2_unpark(park_event, &permit);
    check(wait_and_reset(received), "Permit lost, duplicated or payload mismatch");
  }

  const os2_APIRET rc = DosWaitThread(&worker, DCWW_WAIT);
  check(rc == os2_NO_ERROR || rc == os2_ERROR_INVALID_THREADID, "Could not join receiver");
  check(DosCloseEventSem(received) == os2_NO_ERROR, "Could not close response event");
  check(DosCloseEventSem(ready) == os2_NO_ERROR, "Could not close ready event");
  check(DosCloseEventSem(park_event) == os2_NO_ERROR, "Could not close park event");

  printf("PASS park event visibility=%d timeout-races=%d before=%d after=%d stale-wait-ms=%lu\n",
         visibility_rounds, race_rounds, won_before_timeout, race_rounds - won_before_timeout,
         (unsigned long)observed_stale_wait);
  return EXIT_SUCCESS;
}

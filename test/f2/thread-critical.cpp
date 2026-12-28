#define INCL_DOSERRORS
#define INCL_DOSPROCESS
#define INCL_DOSSEMAPHORES
#include <os2wrap2.h>
#undef DosCloseEventSem
#undef DosCreateEventSem
#undef DosCreateThread
#undef DosPostEventSem
#undef DosWaitEventSem
#undef DosWaitThread

#include "precompiled.hpp"
#include "runtime/threadCritical.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { max_workers = 4, rounds = 20000, timeout = 5000 };

struct Worker {
  os2_HEV ready;
  os2_HEV done;
  os2_TID tid;
  bool passed;
};

static Worker workers[max_workers];
static os2_HEV start;
static unsigned int generation;
static unsigned int check_word = ~0U;
static unsigned int visits[max_workers];

void report_vm_error(const char* file, int line, const char* message, const char* detail) {
  fprintf(stderr, "%s:%d %s %s\n", file, line, message, detail);
  exit(EXIT_FAILURE);
}

extern "C" void breakpoint() {
  abort();
}

static bool update(unsigned int index) {
  ThreadCritical outer;
  if (check_word != ~generation) {
    return false;
  }

  const unsigned int next_generation = generation + 1;
  {
    ThreadCritical inner;
    generation = next_generation;
    ++visits[index];
    check_word = ~generation;
  }

  // A recursive release must leave the outer acquisition intact.
  return generation == next_generation && check_word == ~next_generation;
}

static void _System exercise(os2_ULONG index) {
  Worker& worker = workers[index];
  worker.passed =
      DosPostEventSem(worker.ready) == os2_NO_ERROR &&
      DosWaitEventSem(start, timeout) == os2_NO_ERROR;
  for (int round = 0; worker.passed && round < rounds; ++round) {
    worker.passed = update(index);
  }
  __sync_synchronize();
  DosPostEventSem(worker.done);
}

static void expect(os2_APIRET actual, const char* operation) {
  if (actual != os2_NO_ERROR) {
    fprintf(stderr, "%s returned %lu\n", operation, (unsigned long)actual);
    exit(EXIT_FAILURE);
  }
}

int main(int argc, char** argv) {
  if (argc != 2 || (strcmp(argv[1], "serial") != 0 && strcmp(argv[1], "smp") != 0)) {
    fputs("Usage: thcrit serial|smp\n", stderr);
    return EXIT_FAILURE;
  }

  int count = strcmp(argv[1], "serial") == 0 ? 1 : max_workers;
  expect(DosCreateEventSem(NULL, &start, 0, FALSE), "create start event");
  for (int index = 0; index < count; ++index) {
    Worker& worker = workers[index];
    expect(DosCreateEventSem(NULL, &worker.ready, 0, FALSE), "create ready event");
    expect(DosCreateEventSem(NULL, &worker.done, 0, FALSE), "create completion event");
    expect(DosCreateThread(&worker.tid, exercise, index, os2_CREATE_READY, 65536),
           "create worker");
    expect(DosWaitEventSem(worker.ready, timeout), "wait for worker readiness");
  }
  expect(DosPostEventSem(start), "release all workers");

  for (int index = 0; index < count; ++index) {
    Worker& worker = workers[index];
    expect(DosWaitEventSem(worker.done, timeout), "wait for worker completion");
    const os2_APIRET rc = DosWaitThread(&worker.tid, DCWW_WAIT);
    if (rc != os2_ERROR_INVALID_THREADID) {
      expect(rc, "join worker");
    }
    __sync_synchronize();
    if (!worker.passed || visits[index] != rounds) {
      fprintf(stderr, "Publication check failed for worker %d\n", index);
      return EXIT_FAILURE;
    }
    expect(DosCloseEventSem(worker.ready), "close ready event");
    expect(DosCloseEventSem(worker.done), "close completion event");
  }
  expect(DosCloseEventSem(start), "close start event");

  if (generation != static_cast<unsigned int>(count * rounds) ||
      check_word != ~generation) {
    fprintf(stderr, "Shared state mismatch after %u updates\n", generation);
    return EXIT_FAILURE;
  }
  printf("PASS ThreadCritical workers=%d updates=%u\n", count, generation);
  return EXIT_SUCCESS;
}

#define INCL_DOSPROCESS
#define INCL_DOSEXCEPTIONS
#define INCL_DOSERRORS
#define INCL_DOSMISC
#define INCL_DOSSEMAPHORES
#include <os2wrap2.h>
#include <windows.h>
#include <odinlx.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "os2_delay.hpp"

static const char* mode;
static os2_HEV ready;
static volatile unsigned signals;
static volatile os2_APIRET acknowledge_result;

static void require(bool condition, const char* message) {
  if (!condition) {
    fprintf(stderr, "FAIL %s\n", message);
    exit(1);
  }
}

static os2_ULONG milliseconds() {
  os2_ULONG result;
  require(DosQuerySysInfo(os2_QSV_MS_COUNT, os2_QSV_MS_COUNT, &result, sizeof(result)) == os2_NO_ERROR,
          "read monotonic milliseconds");
  return result;
}

static os2_ULONG _System receive_signal(os2_PEXCEPTIONREPORTRECORD report,
                                        os2_PEXCEPTIONREGISTRATIONRECORD,
                                        os2_PCONTEXTRECORD, void*) {
  if (report->ExceptionNum != os2_XCPT_SIGNAL || report->cParameters < 1 ||
      report->ExceptionInfo[0] != os2_XCPT_SIGNAL_INTR) {
    return os2_XCPT_CONTINUE_SEARCH;
  }
  acknowledge_result = DosAcknowledgeSignalException(os2_XCPT_SIGNAL_INTR);
  ++signals;
  return os2_XCPT_CONTINUE_EXECUTION;
}

static int test_wakeup() {
  const char executable[] = "delay.exe";
  char arguments[96], failed[260];
  os2_RESULTCODES child, terminal;
  os2_PID finished;
  require(DosCreateEventSem(NULL, &ready, DC_SEM_SHARED, FALSE) == os2_NO_ERROR,
          "create shared child-ready event");
  const int length = snprintf(arguments, sizeof(arguments), "delay.exe%c%s %lu", 0, mode, ready);
  require(length >= 0 && (unsigned)length + 1 < sizeof(arguments), "encode the sleeper arguments");
  arguments[length + 1] = 0;
  require(DosExecPgm(failed, sizeof(failed), EXEC_ASYNCRESULT, arguments, NULL, &child, executable)
          == os2_NO_ERROR, "start the finite sleeper");
  const os2_APIRET entered = DosWaitEventSem(ready, 5000);
  os2_APIRET sent = 1;
  if (entered == os2_NO_ERROR) {
    os2_delay(150);
    sent = DosSendSignalException(child.codeTerminate, os2_XCPT_SIGNAL_INTR);
  }
  require(DosWaitChild(DCWA_PROCESS, DCWW_WAIT, &terminal, &finished, child.codeTerminate) == os2_NO_ERROR &&
          finished == child.codeTerminate, "collect the finite sleeper");
  require(DosCloseEventSem(ready) == os2_NO_ERROR, "release child-ready event");
  printf("SENDER ready-rc=%lu signal-rc=%lu sleeper-exit=%lu/%lu\n",
         entered, sent, terminal.codeTerminate, terminal.codeResult);
  return entered == os2_NO_ERROR && sent == os2_NO_ERROR &&
         terminal.codeTerminate == 0 && terminal.codeResult == 0 ? 0 : 1;
}

static os2_APIRET delay_with_alternate_fs(os2_ULONG millis, unsigned short* after) {
  const unsigned short native_fs = GetFS();
  unsigned short data_selector;
  __asm__ volatile ("mov %%ds, %0" : "=r" (data_selector));
  require(data_selector != native_fs, "use a distinct valid selector for the FS test");
  SetFS(data_selector);
  const os2_APIRET result = os2_delay(millis);
  *after = GetFS();
  SetFS(native_fs);
  require(*after == data_selector, "restore alternate caller FS after the DOS call");
  return result;
}

static int WINAPI run_probe(HINSTANCE, HINSTANCE, LPSTR, int) {
  const bool odin = strncmp(mode, "odin-", 5) == 0;
  const bool zero = strstr(mode, "zero") != NULL;
  const bool maximum = strstr(mode, "max") != NULL;
  const os2_ULONG requested = zero ? 0 : maximum ? INFINITE : 2500;
  const unsigned short original_fs = GetFS();
  unsigned short caller_fs = original_fs;
  os2_EXCEPTIONREGISTRATIONRECORD registration = {0, receive_signal};
  os2_ULONG focus_depth = 0;
  os2_APIRET result = os2_NO_ERROR;

  if (ready != 0) {
    require(DosOpenEventSem(NULL, &ready) == os2_NO_ERROR, "open child-ready event");
    require(DosSetExceptionHandler(&registration) == os2_NO_ERROR, "register signal exception handler");
    require(DosSetSignalExceptionFocus(TRUE, &focus_depth) == os2_NO_ERROR, "enable probe signal focus");
    require(DosPostEventSem(ready) == os2_NO_ERROR, "publish registered sleeper");
  }

  if (maximum) {
    printf("WAIT mode=%s requested=%lu\n", mode, requested);
    fflush(stdout);
  }
  const os2_ULONG started_at = milliseconds();
  if (odin) {
    Sleep(requested);
  } else {
    result = delay_with_alternate_fs(requested, &caller_fs);
  }
  const os2_ULONG elapsed = milliseconds() - started_at;
  require(GetFS() == original_fs, "return to original FS before runtime calls");

  if (ready != 0) {
    require(DosSetSignalExceptionFocus(FALSE, &focus_depth) == os2_NO_ERROR, "release probe signal focus");
    require(DosUnsetExceptionHandler(&registration) == os2_NO_ERROR, "unregister signal exception handler");
    require(DosCloseEventSem(ready) == os2_NO_ERROR, "close child-ready event");
  }
  printf("DELAY mode=%s requested=%lu elapsed-ms=%lu signals=%u ack-rc=%lu fs=%04x caller-fs=%04x",
         mode, requested, elapsed, signals, acknowledge_result, original_fs, caller_fs);
  if (!odin) printf(" raw-rc=%lu", result);
  putchar('\n');
  if (zero) {
    require(result == os2_NO_ERROR && elapsed < 1000, "complete the zero delay");
  } else {
    require(!maximum, "maximum delay returned before the watchdog");
    require(acknowledge_result == os2_NO_ERROR && signals == 1, "deliver and acknowledge one wake signal");
    require(elapsed < 2000, "return after early wake");
    require(odin || result == os2_ERROR_TS_WAKEUP, "observe the native early-wake return code");
  }
  return 0;
}

int main(int argc, char** argv) {
  require(argc == 2 || argc == 3, "select one isolated delay case");
  mode = argv[1];
  if (argc == 3) ready = strtoul(argv[2], NULL, 10);
  else if (strstr(mode, "wake") != NULL) return test_wakeup();
  return RegisterLxExe((WINMAIN)run_probe, NULL);
}

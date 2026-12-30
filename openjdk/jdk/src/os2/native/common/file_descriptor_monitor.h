/* Serialize regular files by their shared Java FileDescriptor. */
#ifndef OS2_FILE_DESCRIPTOR_MONITOR_H
#define OS2_FILE_DESCRIPTOR_MONITOR_H

#include <errno.h>
#include <sys/stat.h>
#include "jni.h"

typedef struct {
    JNIEnv *env;
    jobject descriptor;
    int locked;
    int failed;
} OS2FileMonitor;

static void os2_file_monitor_leave(OS2FileMonitor *monitor)
{
    if (monitor->locked) {
        JNIEnv *env = monitor->env;
        int saved_errno = errno;
        (*env)->MonitorExit(env, monitor->descriptor);
        errno = saved_errno;
    }
}

static OS2FileMonitor os2_file_monitor_enter(JNIEnv *env, jobject descriptor,
                                            jfieldID field, int closing)
{
    OS2FileMonitor monitor = { env, descriptor, 0, 0 };
    struct stat status;
    int saved_errno = errno;

    if ((*env)->ExceptionCheck(env)) {
        monitor.failed = 1;
    } else if (descriptor != NULL) {
        if ((*env)->MonitorEnter(env, descriptor) != JNI_OK) {
            monitor.failed = 1;
        } else {
            jint fd = (*env)->GetIntField(env, descriptor, field);
            monitor.locked = 1;
            /* An inherited pipe keeps its blocking transport semantics. */
            if (!closing && (fd < 0 || fstat(fd, &status) != 0 ||
                             !S_ISREG(status.st_mode))) {
                os2_file_monitor_leave(&monitor);
                monitor.locked = 0;
            }
        }
    }
    errno = saved_errno;
    return monitor;
}

/* GCC also releases the monitor on early return and Java exception paths. */
#define OS2_FILE_MONITOR(env, descriptor, field, closing, error_result) \
    OS2FileMonitor os2_file_monitor __attribute__((cleanup(os2_file_monitor_leave))) = \
        os2_file_monitor_enter(env, descriptor, field, closing); \
    if (os2_file_monitor.failed) return error_result

#endif

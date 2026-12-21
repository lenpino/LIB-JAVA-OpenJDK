#include <windows.h>
#include <jni.h>
#include <stdint.h>
#include <stdio.h>

JNIEXPORT jboolean JNICALL Java_ProcessWaitBridge_waitForProcess(JNIEnv *env, jclass type,
                                                               jlong process, jint millis)
{
    DWORD rc;
    (void)type;
    rc = WaitForSingleObject((HANDLE)(uintptr_t)process, (DWORD)millis);
    if (rc == WAIT_OBJECT_0)
        return JNI_TRUE;
    if (rc != WAIT_TIMEOUT) {
        char detail[100];
        jclass exception;
        snprintf(detail, sizeof(detail), "Odin process wait failed with error %lu", GetLastError());
        exception = (*env)->FindClass(env, "java/io/IOException");
        if (exception != NULL)
            (*env)->ThrowNew(env, exception, detail);
    }
    return JNI_FALSE;
}

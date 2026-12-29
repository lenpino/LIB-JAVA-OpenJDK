/* Standard console descriptors for the retained GA5 FileDescriptor class. */
#include "jni.h"
#include "jni_util.h"
#include "jvm.h"
#include "java_io_FileDescriptor.h"

jfieldID IO_handle_fdID;

JNIEXPORT void JNICALL Java_java_io_FileDescriptor_initIDs(JNIEnv *env, jclass cls)
{
    IO_handle_fdID = (*env)->GetFieldID(env, cls, "handle", "J");
}

JNIEXPORT jlong JNICALL Java_java_io_FileDescriptor_set(JNIEnv *env, jclass cls, jint fd)
{
    return fd;
}

JNIEXPORT void JNICALL Java_java_io_FileDescriptor_sync(JNIEnv *env, jobject self)
{
    if (JVM_Sync((jint)(*env)->GetLongField(env, self, IO_handle_fdID)) == -1)
        JNU_ThrowByName(env, "java/io/SyncFailedException", "sync failed");
}

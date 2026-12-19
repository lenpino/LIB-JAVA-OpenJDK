#include "JniSmoke.h"

JNIEXPORT jlong JNICALL Java_JniSmoke_combine(JNIEnv *env, jclass type,
                                             jint value, jlong wide)
{
    (void)env;
    (void)type;
    return wide + value;
}

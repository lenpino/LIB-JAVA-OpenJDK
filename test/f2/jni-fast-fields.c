#include <jni.h>
#include <jvmti.h>
#include <stdio.h>
#include <string.h>

/* Forward three _System arguments and measure the bytes popped by the callee. */
extern int getter_stack_delta(void (*getter)(void), JNIEnv *env, jobject object,
                              jfieldID field, int floating_result);
__asm__(
    ".text\n"
    ".globl _getter_stack_delta\n"
    "_getter_stack_delta:\n"
    "pushl %ebp\n"
    "movl %esp, %ebp\n"
    "pushl 20(%ebp)\n"
    "pushl 16(%ebp)\n"
    "pushl 12(%ebp)\n"
    "call *8(%ebp)\n"
    "cmpl $0, 24(%ebp)\n"
    "je 1f\n"
    "fstp %st(0)\n"
    "1:\n"
    "movl %esp, %eax\n"
    "subl %ebp, %eax\n"
    "addl $12, %eax\n"
    "leave\n"
    "ret\n");

static void fail(JNIEnv *env, const char *field_type)
{
    fprintf(stderr, "Failed JNI field ABI check for %s\n", field_type);
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionDescribe(env);
    (*env)->FatalError(env, "JNI field ABI probe failed");
}

#define CHECK_FIELD(wrapper, signature, getter, expected, floating) do {      \
    jclass type = (*env)->FindClass(env, "java/lang/" #wrapper);               \
    jmethodID ctor;                                                            \
    jfieldID field;                                                            \
    jobject object;                                                            \
    int iteration;                                                             \
    if (!type)                                                                 \
        fail(env, #wrapper);                                                   \
    ctor = (*env)->GetMethodID(env, type, "<init>", "(" signature ")V");         \
    field = (*env)->GetFieldID(env, type, "value", signature);                   \
    if (!ctor || !field)                                                       \
        fail(env, #wrapper);                                                   \
    object = (*env)->NewObject(env, type, ctor, expected);                      \
    if (!object || (*env)->ExceptionCheck(env))                                \
        fail(env, #wrapper);                                                   \
    for (iteration = 0; iteration < 4096; ++iteration) {                          \
        if ((*env)->getter(env, object, field) != (expected))                    \
            fail(env, #wrapper);                                               \
    }                                                                          \
    if (getter_stack_delta((void (*)(void))(*env)->getter, env, object,          \
                           field, floating) != 0)                             \
        fail(env, #wrapper);                                                   \
    (*env)->DeleteLocalRef(env, object);                                        \
    (*env)->DeleteLocalRef(env, type);                                          \
    puts("PASS JNI " #getter);                                                 \
} while (0)

static void JNICALL test_fields(jvmtiEnv *jvmti, JNIEnv *env, jthread thread)
{
    (void)jvmti;
    (void)thread;

    CHECK_FIELD(Boolean, "Z", GetBooleanField, (jboolean)JNI_TRUE, 0);
    CHECK_FIELD(Byte, "B", GetByteField, (jbyte)-91, 0);
    CHECK_FIELD(Character, "C", GetCharField, (jchar)0xfedc, 0);
    CHECK_FIELD(Short, "S", GetShortField, (jshort)-23123, 0);
    CHECK_FIELD(Integer, "I", GetIntField, (jint)-123456789, 0);
    CHECK_FIELD(Long, "J", GetLongField, (jlong)0x76543210fedcba98LL, 0);
    CHECK_FIELD(Float, "F", GetFloatField, (jfloat)-15.625, 1);
    CHECK_FIELD(Double, "D", GetDoubleField, (jdouble)0x1.23456789abcp-3, 1);
    fflush(stdout);
}

JNIEXPORT jint JNICALL Agent_OnLoad(JavaVM *vm, char *options, void *reserved)
{
    jvmtiEnv *jvmti = NULL;
    jvmtiEventCallbacks callbacks;

    (void)options;
    (void)reserved;
    if ((*vm)->GetEnv(vm, (void **)&jvmti, JVMTI_VERSION_1_0) != JNI_OK)
        return JNI_ERR;
    memset(&callbacks, 0, sizeof(callbacks));
    callbacks.VMInit = test_fields;
    if ((*jvmti)->SetEventCallbacks(jvmti, &callbacks, sizeof(callbacks)) != JVMTI_ERROR_NONE ||
        (*jvmti)->SetEventNotificationMode(jvmti, JVMTI_ENABLE, JVMTI_EVENT_VM_INIT, NULL)
            != JVMTI_ERROR_NONE)
        return JNI_ERR;
    return JNI_OK;
}

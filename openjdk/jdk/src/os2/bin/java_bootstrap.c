/* OS/2 console bootstrap for the JNI invocation interface. */
#define INCL_DOSMODULEMGR
#define INCL_DOSPROCESS
#include <os2.h>
#include <jni.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifdef F3_CAPTURE_MODULES
#include "modulos-f1.h"
#define capture(stage) f1_modules(stage, NULL, 0)
#else
#define capture(stage) 1
#endif

typedef jint (JNICALL *CreateJavaVM)(JavaVM **, void **, void *);

static int check_os2(const char *operation, APIRET rc)
{
    if (rc == 0)
        return 1;
    fprintf(stderr, "%s failed (OS/2 rc=%lu)\n", operation, (unsigned long)rc);
    return 0;
}

static int load_vm(PFN *entry)
{
    static const char relative_path[] = "client\\jvm.dll";
    PTIB tib;
    PPIB pib;
    HMODULE module;
    char path[CCHMAXPATH], actual[CCHMAXPATH], failed[CCHMAXPATH] = "";
    char *basename;

    if (!check_os2("DosGetInfoBlocks", DosGetInfoBlocks(&tib, &pib)) ||
        !check_os2("Query launcher path", DosQueryModuleName(pib->pib_hmte, sizeof(path), path)))
        return 0;
    basename = strrchr(path, '\\');
    if (basename == NULL || (size_t)(basename + 1 - path) + sizeof(relative_path) > sizeof(path)) {
        fputs("Cannot construct the sibling JVM path\n", stderr);
        return 0;
    }
    strcpy(basename + 1, relative_path);
    if (!check_os2("Load JVM", DosLoadModule(failed, sizeof(failed), path, &module))) {
        fprintf(stderr, "JVM path: %s, loader module: %s\n", path, failed);
        return 0;
    }
    if (!check_os2("Query loaded JVM path", DosQueryModuleName(module, sizeof(actual), actual)))
        return 0;
    if (strcasecmp(path, actual) != 0) {
        fprintf(stderr, "Unexpected JVM path: %s (expected %s)\n", actual, path);
        return 0;
    }
    return check_os2("Resolve JNI_CreateJavaVM", DosQueryProcAddr(module, 0, "JNI_CreateJavaVM", entry));
}

static int run_main(JNIEnv *env, const char *name)
{
    jclass main_class, string_class;
    jmethodID main_method;
    jobjectArray args;
    char *binary_name = strdup(name);
    char *part;

    if (binary_name == NULL)
        return 0;
    for (part = binary_name; *part != '\0'; ++part) {
        if (*part == '.')
            *part = '/';
    }
    main_class = (*env)->FindClass(env, binary_name);
    free(binary_name);
    if (main_class == NULL)
        return 0;
    main_method = (*env)->GetStaticMethodID(env, main_class, "main", "([Ljava/lang/String;)V");
    if (main_method == NULL)
        return 0;
    string_class = (*env)->FindClass(env, "java/lang/String");
    if (string_class == NULL)
        return 0;
    args = (*env)->NewObjectArray(env, 0, string_class, NULL);
    if (args == NULL)
        return 0;
    (*env)->CallStaticVoidMethod(env, main_class, main_method, args);
    return !(*env)->ExceptionCheck(env);
}

/* Use the same JarFile manifest lookup as the shared launcher. */
static jstring jar_main_attribute(JNIEnv *env, jobject jar, jmethodID get_manifest)
{
    jobject manifest, attributes;
    jclass type;
    jmethodID method;
    jstring key;

    manifest = (*env)->CallObjectMethod(env, jar, get_manifest);
    if (manifest == NULL)
        return NULL;
    type = (*env)->GetObjectClass(env, manifest);
    method = (*env)->GetMethodID(env, type, "getMainAttributes", "()Ljava/util/jar/Attributes;");
    if (method == NULL)
        return NULL;
    attributes = (*env)->CallObjectMethod(env, manifest, method);
    if (attributes == NULL)
        return NULL;
    type = (*env)->GetObjectClass(env, attributes);
    method = (*env)->GetMethodID(env, type, "getValue", "(Ljava/lang/String;)Ljava/lang/String;");
    if (method == NULL)
        return NULL;
    key = (*env)->NewStringUTF(env, "Main-Class");
    return key == NULL ? NULL : (*env)->CallObjectMethod(env, attributes, method, key);
}

static int run_jar(JNIEnv *env, const char *path)
{
    jclass type = (*env)->FindClass(env, "java/util/jar/JarFile");
    jmethodID open, get_manifest, close;
    jobject jar;
    jstring filename, main_class;
    jthrowable error;
    const char *name;
    int result;

    if (type == NULL)
        return 0;
    open = (*env)->GetMethodID(env, type, "<init>", "(Ljava/lang/String;)V");
    if (open == NULL)
        return 0;
    get_manifest = (*env)->GetMethodID(env, type, "getManifest", "()Ljava/util/jar/Manifest;");
    if (get_manifest == NULL)
        return 0;
    close = (*env)->GetMethodID(env, type, "close", "()V");
    if (close == NULL)
        return 0;
    filename = (*env)->NewStringUTF(env, path);
    if (filename == NULL)
        return 0;
    jar = (*env)->NewObject(env, type, open, filename);
    if (jar == NULL)
        return 0;
    main_class = jar_main_attribute(env, jar, get_manifest);
    error = (*env)->ExceptionOccurred(env);
    if (error != NULL)
        (*env)->ExceptionClear(env);
    (*env)->CallVoidMethod(env, jar, close);
    if (error != NULL) {
        (*env)->ExceptionClear(env);
        (*env)->Throw(env, error);
        return 0;
    }
    if ((*env)->ExceptionCheck(env))
        return 0;
    if (main_class == NULL) {
        fputs("JAR manifest has no Main-Class\n", stderr);
        return 0;
    }
    name = (*env)->GetStringUTFChars(env, main_class, NULL);
    if (name == NULL)
        return 0;
    result = run_main(env, name);
    (*env)->ReleaseStringUTFChars(env, main_class, name);
    return result;
}

static int print_version(JNIEnv *env)
{
    jclass version = (*env)->FindClass(env, "sun/misc/Version");
    jmethodID print = version == NULL ? NULL :
        (*env)->GetStaticMethodID(env, version, "print", "()V");

    if (print == NULL)
        return 0;
    (*env)->CallStaticVoidMethod(env, version, print);
    return !(*env)->ExceptionCheck(env);
}

int main(int argc, char **argv)
{
    int version = argc == 2 && strcmp(argv[1], "-version") == 0;
    int jar = argc == 4 && strcmp(argv[1], "-Xint") == 0 && strcmp(argv[2], "-jar") == 0;
    int loose_class = argc == 5 && strcmp(argv[1], "-Xint") == 0 &&
        strcmp(argv[2], "-cp") == 0 && argv[4][0] != '\0';
    JavaVM *vm = NULL;
    JNIEnv *env = NULL;
    PFN entry;
    jint rc;
    int passed;
    char classpath[CCHMAXPATH + sizeof("-Djava.class.path=")];
    JavaVMOption options[] = {
        { "-Xms8m", NULL },
        { "-Xmx64m", NULL },
        { "-XX:+UseSerialGC", NULL },
        { "-Xint", NULL },
        { classpath, NULL }
    };
    JavaVMInitArgs init = { JNI_VERSION_1_6, 3, options, JNI_FALSE };

    if (!version) {
        if ((!jar && !loose_class) || argv[3][0] == '\0' || strlen(argv[3]) >= CCHMAXPATH) {
            fputs("Usage: java -version | java -Xint -cp <path> <main-class> | java -Xint -jar <file>\n", stderr);
            return 2;
        }
        snprintf(classpath, sizeof(classpath), "-Djava.class.path=%s", argv[3]);
        init.nOptions = sizeof(options) / sizeof(options[0]);
    }
    if (!capture("launcher") || !load_vm(&entry) || !capture("jvm-loaded"))
        return 1;

    _control87(MCW_EM | RC_NEAR | PC_53, MCW_EM | MCW_RC | MCW_PC);
    rc = ((CreateJavaVM)entry)(&vm, (void **)&env, &init);
    if (rc != JNI_OK) {
        fprintf(stderr, "JNI_CreateJavaVM returned %d\n", (int)rc);
        return 1;
    }
    passed = capture("vm-started");
    if (passed) {
        if (version)
            passed = print_version(env);
        else if (jar)
            passed = run_jar(env, argv[3]);
        else
            passed = run_main(env, argv[4]);
    }
    if ((*env)->ExceptionCheck(env))
        (*env)->ExceptionDescribe(env);
    if (!capture(version ? "version" : "main"))
        passed = 0;
    rc = (*vm)->DestroyJavaVM(vm);
    if (rc != JNI_OK) {
        fprintf(stderr, "DestroyJavaVM returned %d\n", (int)rc);
        return 1;
    }
    return passed ? 0 : 1;
}

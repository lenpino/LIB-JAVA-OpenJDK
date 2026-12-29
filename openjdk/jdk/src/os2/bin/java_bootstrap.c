/* OS/2 console bootstrap for the JNI invocation interface. */
#define INCL_DOSFILEMGR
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

static int launcher_path(char *path, ULONG size)
{
    PTIB tib;
    PPIB pib;

    return check_os2("DosGetInfoBlocks", DosGetInfoBlocks(&tib, &pib)) &&
        check_os2("Query launcher path", DosQueryModuleName(pib->pib_hmte, size, path));
}

static int load_vm(const char *path, PFN *entry)
{
    HMODULE module;
    char actual[CCHMAXPATH], failed[CCHMAXPATH] = "";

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

/* argv arrives in the host encoding, like a pathname passed through JNU. */
static jstring platform_string(JNIEnv *env, jclass string_class, jmethodID constructor, const char *value)
{
    jsize length = (jsize)strlen(value);
    jbyteArray bytes = (*env)->NewByteArray(env, length);
    jstring result = NULL;

    if (bytes != NULL) {
        (*env)->SetByteArrayRegion(env, bytes, 0, length, (const jbyte *)value);
        if (!(*env)->ExceptionCheck(env))
            result = (*env)->NewObject(env, string_class, constructor, bytes);
        (*env)->DeleteLocalRef(env, bytes);
    }
    return result;
}

static int run_main(JNIEnv *env, const char *name, int argc, char **argv)
{
    jclass main_class, string_class;
    jmethodID main_method, string_constructor;
    int i;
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
    args = (*env)->NewObjectArray(env, argc, string_class, NULL);
    if (args == NULL)
        return 0;
    string_constructor = (*env)->GetMethodID(env, string_class, "<init>", "([B)V");
    if (string_constructor == NULL)
        return 0;
    for (i = 0; i < argc; ++i) {
        jstring arg = platform_string(env, string_class, string_constructor, argv[i]);
        if (arg == NULL)
            return 0;
        (*env)->SetObjectArrayElement(env, args, i, arg);
        (*env)->DeleteLocalRef(env, arg);
        if ((*env)->ExceptionCheck(env))
            return 0;
    }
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

static int run_jar(JNIEnv *env, const char *path, int argc, char **argv)
{
    jclass type = (*env)->FindClass(env, "java/util/jar/JarFile");
    jclass string_class;
    jmethodID open, get_manifest, close, string_constructor;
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
    string_class = (*env)->FindClass(env, "java/lang/String");
    if (string_class == NULL)
        return 0;
    string_constructor = (*env)->GetMethodID(env, string_class, "<init>", "([B)V");
    if (string_constructor == NULL)
        return 0;
    filename = platform_string(env, string_class, string_constructor, path);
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
    result = run_main(env, name, argc, argv);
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

static const char *tool_main(const char *name)
{
    static const struct {
        const char *executable;
        const char *main_class;
    } tools[] = {
        { "jar.exe", "sun.tools.jar.Main" },
        { "jarsigner.exe", "sun.security.tools.JarSigner" },
        { "javac.exe", "com.sun.tools.javac.Main" },
        { "javadoc.exe", "com.sun.tools.javadoc.Main" },
        { "javah.exe", "com.sun.tools.javah.Main" },
        { "javap.exe", "sun.tools.javap.Main" },
        { "keytool.exe", "sun.security.tools.KeyTool" }
    };
    size_t i;
    for (i = 0; i < sizeof(tools) / sizeof(tools[0]); ++i) {
        if (strcasecmp(name, tools[i].executable) == 0)
            return tools[i].main_class;
    }
    return NULL;
}

int main(int argc, char **argv)
{
    int version = 0, jar = 0, arg = 1;
    JavaVM *vm = NULL;
    JNIEnv *env = NULL;
    PFN entry;
    jint rc;
    int passed;
    char path[CCHMAXPATH], jvm[CCHMAXPATH], tools_jar[CCHMAXPATH];
    char app_home[CCHMAXPATH + sizeof("-Dapplication.home=")];
    char *name, *bin;
    const char *main_class, *jar_path = NULL, *cp = ".";
    char *classpath;
    JavaVMOption options[] = {
        { "-Xms8m", NULL },
        { "-Xmx64m", NULL },
        { "-XX:+UseSerialGC", NULL },
        { "-Xint", NULL },
        { NULL, NULL },
        { app_home, NULL }
    };
    JavaVMInitArgs init = { JNI_VERSION_1_6, 5, options, JNI_FALSE };
    FILESTATUS3 status;
    int size;

    if (!launcher_path(path, sizeof(path)))
        return 1;
    name = strrchr(path, '\\');
    if (name == NULL)
        return 1;
    main_class = tool_main(name + 1);
    *name = '\0';
    size = snprintf(jvm, sizeof(jvm), "%s\\client\\jvm.dll", path);
    if (size < 0 || (size_t)size >= sizeof(jvm))
        return 1;

    if (main_class != NULL ||
        DosQueryPathInfo(jvm, FIL_STANDARD, &status, sizeof(status)) != 0) {
        bin = strrchr(path, '\\');
        if (bin == NULL || strcasecmp(bin + 1, "BIN") != 0)
            return 1;
        *bin = '\0';
        size = snprintf(jvm, sizeof(jvm), "%s\\jre\\bin\\client\\jvm.dll", path);
        if (size < 0 || (size_t)size >= sizeof(jvm))
            return 1;
    }

    if (main_class != NULL) {
        size = snprintf(tools_jar, sizeof(tools_jar), "%s\\lib\\tools.jar", path);
        if (size < 0 || (size_t)size >= sizeof(tools_jar))
            return 1;
        cp = tools_jar;
        snprintf(app_home, sizeof(app_home), "-Dapplication.home=%s", path);
        init.nOptions++;
    } else {
        if (arg < argc && strcmp(argv[arg], "-Xint") == 0)
            ++arg;
        if (arg == argc - 1 && strcmp(argv[arg], "-version") == 0) {
            version = 1;
        } else if (arg + 1 < argc && strcmp(argv[arg], "-jar") == 0) {
            jar = 1;
            cp = jar_path = argv[arg + 1];
            arg += 2;
        } else {
            if (arg + 1 < argc &&
                (strcmp(argv[arg], "-cp") == 0 || strcmp(argv[arg], "-classpath") == 0)) {
                cp = argv[arg + 1];
                arg += 2;
            }
            if (arg >= argc || argv[arg][0] == '-' || argv[arg][0] == '\0') {
                fputs("Usage: java [-Xint] [-cp <path>] <main-class> [args] | java [-Xint] -jar <file> [args] | java -version\n", stderr);
                return 2;
            }
            main_class = argv[arg++];
        }
    }

    if (!capture("launcher") || !load_vm(jvm, &entry) || !capture("jvm-loaded"))
        return 1;
    classpath = malloc(sizeof("-Djava.class.path=") + strlen(cp));
    if (classpath == NULL)
        return 1;
    sprintf(classpath, "-Djava.class.path=%s", cp);
    options[4].optionString = classpath;

    _control87(MCW_EM | RC_NEAR | PC_53, MCW_EM | MCW_RC | MCW_PC);
    rc = ((CreateJavaVM)entry)(&vm, (void **)&env, &init);
    free(classpath);
    if (rc != JNI_OK) {
        fprintf(stderr, "JNI_CreateJavaVM returned %d\n", (int)rc);
        return 1;
    }
    passed = capture("vm-started");
    if (passed) {
        if (version)
            passed = print_version(env);
        else if (jar)
            passed = run_jar(env, jar_path, argc - arg, argv + arg);
        else
            passed = run_main(env, main_class, argc - arg, argv + arg);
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

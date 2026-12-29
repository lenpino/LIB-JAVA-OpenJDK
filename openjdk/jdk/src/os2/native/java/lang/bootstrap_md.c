/* Native platform bindings required by the console bootstrap. */
#define INCL_DOSFILEMGR
#define INCL_DOSMISC
#define INCL_DOSNLS
#include <os2.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "jni.h"
#include "jni_util.h"
#include "io_util.h"
#include "java_props.h"
#include "java_io_FileSystem.h"

static jfieldID file_path;

java_props_t *GetJavaProperties(JNIEnv *env)
{
    static java_props_t props;
    static char cwd[CCHMAXPATH], version[32], revision[16], encoding[24];
    ULONG ver[3], cp[3], length;
    char *p;

    if (props.user_dir != NULL)
        return &props;
    if (getcwd(cwd, sizeof(cwd)) == NULL ||
        DosQuerySysInfo(QSV_VERSION_MAJOR, QSV_VERSION_REVISION, ver, sizeof(ver)) != 0 ||
        DosQueryCp(sizeof(cp), cp, &length) != 0 || length < sizeof(cp[0])) {
        JNU_ThrowInternalError(env, "Cannot query OS/2 startup properties");
        return NULL;
    }
    for (p = cwd; *p != '\0'; ++p) {
        if (*p == '/')
            *p = '\\';
    }
    snprintf(version, sizeof(version), "%lu.%lu", ver[0], ver[1]);
    snprintf(revision, sizeof(revision), "%lu", ver[2]);
    snprintf(encoding, sizeof(encoding), "Cp%lu", cp[0]);

    props.os_name = "OS/2";
    props.os_version = version;
    props.patch_level = revision;
    props.os_arch = "x86";
    props.cpu_endian = "little";
    props.unicode_encoding = "UnicodeLittle";
    props.file_separator = "\\";
    props.path_separator = ";";
    props.line_separator = "\r\n";
    props.language = "en";
    props.encoding = cp[0] == 1208 ? "UTF-8" : encoding;
    props.sun_jnu_encoding = props.encoding;
    props.timezone = "";
    props.printerJob = "";
    props.graphics_env = "";
    props.user_name = getenv("USER");
    if (props.user_name == NULL)
        props.user_name = "unknown";
    props.user_home = getenv("HOME");
    if (props.user_home == NULL)
        props.user_home = cwd;
    props.tmp_dir = getenv("TMP");
    if (props.tmp_dir == NULL)
        props.tmp_dir = getenv("TEMP");
    if (props.tmp_dir == NULL)
        props.tmp_dir = cwd;
    props.user_dir = cwd;
    return &props;
}

JNIEXPORT jlong JNICALL Java_sun_io_Win32ErrorMode_setErrorMode
    (JNIEnv *env, jclass cls, jlong mode)
{
    /* The retained GA5 class requests only its critical-error flag at boot. */
    APIRET rc = DosError(mode == 0 ? FERR_ENABLEHARDERR : FERR_DISABLEHARDERR);
    if (rc != 0)
        JNU_ThrowInternalError(env, "Cannot set OS/2 process error mode");
    return 0;
}

JNIEXPORT jobject JNICALL Java_java_io_FileSystem_getFileSystem(JNIEnv *env, jclass cls)
{
    /* Retain the GA5 Java implementation of drive and UNC path parsing. */
    return JNU_NewObjectByName(env, "java/io/WinNTFileSystem", "()V");
}

JNIEXPORT void JNICALL Java_java_io_Win32FileSystem_initIDs(JNIEnv *env, jclass cls)
{
    jclass file = (*env)->FindClass(env, "java/io/File");
    if (file != NULL)
        file_path = (*env)->GetFieldID(env, file, "path", "Ljava/lang/String;");
}

JNIEXPORT void JNICALL Java_java_io_WinNTFileSystem_initIDs(JNIEnv *env, jclass cls)
{
    Java_java_io_Win32FileSystem_initIDs(env, cls);
}

int canonicalize(char *path, char *result, int size)
{
    return DosQueryPathInfo(path, FIL_QUERYFULLNAME, result, size) == 0 ? 0 : -1;
}

JNIEXPORT jstring JNICALL Java_java_io_WinNTFileSystem_canonicalize0
    (JNIEnv *env, jobject self, jstring pathname)
{
    char full[CCHMAXPATH];
    int result;
    const char *path = JNU_GetStringPlatformChars(env, pathname, NULL);
    if (path == NULL)
        return NULL;
    result = canonicalize((char *)path, full, sizeof(full));
    JNU_ReleaseStringPlatformChars(env, pathname, path);
    if (result == 0)
        return JNU_NewStringPlatform(env, full);
    JNU_ThrowIOException(env, "Cannot resolve the fully qualified OS/2 path");
    return NULL;
}

JNIEXPORT jstring JNICALL Java_java_io_WinNTFileSystem_canonicalizeWithPrefix0
    (JNIEnv *env, jobject self, jstring prefix, jstring pathname)
{
    return Java_java_io_WinNTFileSystem_canonicalize0(env, self, pathname);
}

static int file_status(JNIEnv *env, jobject file, FILESTATUS3L *status)
{
    jstring name = (*env)->GetObjectField(env, file, file_path);
    const char *path = JNU_GetStringPlatformChars(env, name, NULL);
    APIRET rc;
    if (path == NULL)
        return 0;
    rc = DosQueryPathInfo(path, FIL_STANDARDL, status, sizeof(*status));
    JNU_ReleaseStringPlatformChars(env, name, path);
    return rc == 0;
}

JNIEXPORT jint JNICALL Java_java_io_WinNTFileSystem_getBooleanAttributes
    (JNIEnv *env, jobject self, jobject file)
{
    FILESTATUS3L status;
    jint result = 0;
    if (file_status(env, file, &status)) {
        result = java_io_FileSystem_BA_EXISTS |
            ((status.attrFile & FILE_DIRECTORY) ? java_io_FileSystem_BA_DIRECTORY : java_io_FileSystem_BA_REGULAR);
        if (status.attrFile & FILE_HIDDEN)
            result |= java_io_FileSystem_BA_HIDDEN;
    }
    return result;
}


JNIEXPORT jlong JNICALL Java_java_io_WinNTFileSystem_getLastModifiedTime
    (JNIEnv *env, jobject self, jobject file)
{
    jlong result = 0;
    WITH_FIELD_PLATFORM_STRING(env, file, file_path, path) {
        struct stat status;
        if (stat(path, &status) == 0)
            result = 1000 * (jlong)status.st_mtime;
    } END_PLATFORM_STRING(env, path);
    return result;
}

JNIEXPORT jobjectArray JNICALL Java_java_io_WinNTFileSystem_list
    (JNIEnv *env, jobject self, jobject file)
{
    DIR *dir = NULL;
    struct dirent *entry;
    jobjectArray entries, result = NULL;
    jsize count = 0;
    jsize capacity = 16;
    jclass string_class;

    WITH_FIELD_PLATFORM_STRING(env, file, file_path, path) {
        dir = opendir(path);
    } END_PLATFORM_STRING(env, path);
    if (dir == NULL)
        return NULL;

    string_class = JNU_ClassString(env);
    if (string_class == NULL)
        goto done;
    entries = (*env)->NewObjectArray(env, capacity, string_class, NULL);
    if (entries == NULL)
        goto done;
    for (;;) {
        jstring name;
        errno = 0;
        entry = readdir(dir);
        if (entry == NULL) {
            if (errno != 0)
                goto done;
            break;
        }
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        if (count == capacity) {
            jobjectArray grown;
            if (capacity > INT_MAX / 2) {
                JNU_ThrowOutOfMemoryError(env, "Too many directory entries");
                goto done;
            }
            capacity *= 2;
            grown = (*env)->NewObjectArray(env, capacity, string_class, NULL);
            if (grown == NULL || JNU_CopyObjectArray(env, grown, entries, count) < 0)
                goto done;
            (*env)->DeleteLocalRef(env, entries);
            entries = grown;
        }
        name = JNU_NewStringPlatform(env, entry->d_name);
        if (name == NULL)
            goto done;
        (*env)->SetObjectArrayElement(env, entries, count++, name);
        (*env)->DeleteLocalRef(env, name);
    }
    result = (*env)->NewObjectArray(env, count, string_class, NULL);
    if (result != NULL && JNU_CopyObjectArray(env, result, entries, count) < 0)
        result = NULL;
done:
    closedir(dir);
    return result;
}

JNIEXPORT jlong JNICALL Java_java_io_WinNTFileSystem_getLength
    (JNIEnv *env, jobject self, jobject file)
{
    FILESTATUS3L status;
    return file_status(env, file, &status) ? (jlong)status.cbFile : 0;
}

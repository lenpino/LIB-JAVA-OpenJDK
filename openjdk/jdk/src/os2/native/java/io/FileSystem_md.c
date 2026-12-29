/* File operations for the GA5 OS/2 path classes. */
#define INCL_DOSFILEMGR
#include <os2.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

#include "jni.h"
#include "jni_util.h"
#include "io_util.h"
#include "java_io_FileSystem.h"

static jfieldID file_path;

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

JNIEXPORT jboolean JNICALL Java_java_io_WinNTFileSystem_checkAccess
    (JNIEnv *env, jobject self, jobject file, jint access_mode)
{
    jboolean allowed = JNI_FALSE;
    int mode;

    switch (access_mode) {
    case java_io_FileSystem_ACCESS_READ:
    case java_io_FileSystem_ACCESS_EXECUTE:
        /* The retained Windows classes use readability for execute access. */
        mode = R_OK;
        break;
    case java_io_FileSystem_ACCESS_WRITE:
        mode = W_OK;
        break;
    default:
        return JNI_FALSE;
    }
    WITH_FIELD_PLATFORM_STRING(env, file, file_path, path) {
        allowed = access(path, mode) == 0;
    } END_PLATFORM_STRING(env, path);
    return allowed;
}

JNIEXPORT jboolean JNICALL Java_java_io_WinNTFileSystem_createFileExclusively
    (JNIEnv *env, jobject self, jstring name, jboolean restrictive)
{
    jboolean created = JNI_FALSE;
    WITH_PLATFORM_STRING(env, name, path) {
        int fd = open(path, O_CREAT | O_EXCL | O_WRONLY | O_BINARY, restrictive ? 0600 : 0666);
        if (fd >= 0) {
            if (close(fd) == 0)
                created = JNI_TRUE;
            else
                JNU_ThrowIOExceptionWithLastError(env, "close after exclusive create");
        } else if (errno != EEXIST) {
            int error = errno;
            struct stat status;
            if (stat(path, &status) != 0 || !S_ISDIR(status.st_mode)) {
                errno = error;
                JNU_ThrowIOExceptionWithLastError(env, "exclusive create");
            }
        }
    } END_PLATFORM_STRING(env, path);
    return created;
}

JNIEXPORT jboolean JNICALL Java_java_io_WinNTFileSystem_createDirectory
    (JNIEnv *env, jobject self, jobject file)
{
    jboolean created = JNI_FALSE;
    WITH_FIELD_PLATFORM_STRING(env, file, file_path, path) {
        created = mkdir(path, 0777) == 0;
    } END_PLATFORM_STRING(env, path);
    return created;
}

JNIEXPORT jboolean JNICALL Java_java_io_WinNTFileSystem_delete0
    (JNIEnv *env, jobject self, jobject file)
{
    jboolean removed = JNI_FALSE;
    WITH_FIELD_PLATFORM_STRING(env, file, file_path, path) {
        removed = remove(path) == 0;
    } END_PLATFORM_STRING(env, path);
    return removed;
}

JNIEXPORT jboolean JNICALL Java_java_io_WinNTFileSystem_rename0
    (JNIEnv *env, jobject self, jobject from, jobject to)
{
    jboolean moved = JNI_FALSE;
    WITH_FIELD_PLATFORM_STRING(env, from, file_path, source) {
        WITH_FIELD_PLATFORM_STRING(env, to, file_path, target) {
            moved = DosMove(source, target) == 0;
        } END_PLATFORM_STRING(env, target);
    } END_PLATFORM_STRING(env, source);
    return moved;
}

JNIEXPORT jboolean JNICALL Java_java_io_WinNTFileSystem_setLastModifiedTime
    (JNIEnv *env, jobject self, jobject file, jlong millis)
{
    jlong seconds = millis / 1000;
    time_t modified = (time_t)seconds;
    jboolean changed = JNI_FALSE;

    if ((jlong)modified != seconds)
        return JNI_FALSE;
    WITH_FIELD_PLATFORM_STRING(env, file, file_path, path) {
        struct stat status;
        if (stat(path, &status) == 0) {
            struct utimbuf times = { status.st_atime, modified };
            changed = utime(path, &times) == 0;
        }
    } END_PLATFORM_STRING(env, path);
    return changed;
}

JNIEXPORT jboolean JNICALL Java_java_io_WinNTFileSystem_setPermission
    (JNIEnv *env, jobject self, jobject file, jint access_mode, jboolean enable, jboolean owner_only)
{
    jboolean changed = JNI_FALSE;
    if (access_mode != java_io_FileSystem_ACCESS_WRITE)
        return enable;
    /* OS/2's read-only attribute applies to all users, as on GA5. */
    WITH_FIELD_PLATFORM_STRING(env, file, file_path, path) {
        FILESTATUS3 status;
        if (DosQueryPathInfo(path, FIL_STANDARD, &status, sizeof(status)) == 0) {
            if (enable)
                status.attrFile &= ~FILE_READONLY;
            else
                status.attrFile |= FILE_READONLY;
            changed = DosSetPathInfo(path, FIL_STANDARD, &status, sizeof(status), 0) == 0;
        }
    } END_PLATFORM_STRING(env, path);
    return changed;
}

JNIEXPORT jboolean JNICALL Java_java_io_WinNTFileSystem_setReadOnly
    (JNIEnv *env, jobject self, jobject file)
{
    return Java_java_io_WinNTFileSystem_setPermission(env, self, file,
            java_io_FileSystem_ACCESS_WRITE, JNI_FALSE, JNI_FALSE);
}

JNIEXPORT jstring JNICALL Java_java_io_WinNTFileSystem_getDriveDirectory
    (JNIEnv *env, jobject self, jint drive)
{
    char path[CCHMAXPATH] = "\\";
    ULONG length = sizeof(path) - 1;
    if (drive < 1 || drive > 26 || DosQueryCurrentDir(drive, path + 1, &length) != 0)
        return NULL;
    return JNU_NewStringPlatform(env, path);
}

JNIEXPORT jint JNICALL Java_java_io_Win32FileSystem_listRoots0(JNIEnv *env, jclass cls)
{
    ULONG current, drives;
    return DosQueryCurrentDisk(&current, &drives) == 0 ? (jint)drives : 0;
}

JNIEXPORT jlong JNICALL Java_java_io_WinNTFileSystem_getSpace0
    (JNIEnv *env, jobject self, jobject file, jint type)
{
    jlong bytes = 0;
    WITH_FIELD_PLATFORM_STRING(env, file, file_path, path) {
        char full[CCHMAXPATH];
        FSALLOCATE allocation;
        if (canonicalize((char *)path, full, sizeof(full)) == 0 &&
            isalpha((unsigned char)full[0]) && full[1] == ':' &&
            DosQueryFSInfo(toupper((unsigned char)full[0]) - 'A' + 1,
                           FSIL_ALLOC, &allocation, sizeof(allocation)) == 0) {
            ULONG units = type == java_io_FileSystem_SPACE_TOTAL ?
                allocation.cUnit : allocation.cUnitAvail;
            bytes = (jlong)units * allocation.cSectorUnit * allocation.cbSector;
        }
    } END_PLATFORM_STRING(env, path);
    return bytes;
}

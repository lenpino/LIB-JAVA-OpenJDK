/* Native platform bindings required by the console bootstrap. */
#define INCL_DOSMISC
#define INCL_DOSNLS
#include <os2.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "jni.h"
#include "jni_util.h"
#include "java_props.h"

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

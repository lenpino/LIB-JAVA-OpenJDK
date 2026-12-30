#!/usr/bin/env bash
# Run on OS/2 with the native GCC environment. Pass the clean F0 OpenJDK
# tree, the staged source tree and an isolated output directory.
set -eu

root=$1
src=$root/jdk/src
staged=$2/jdk/src
out=$3
build=$root/build-product-release
java=$build/tmp/java/java.lang/java
zip=$build/tmp/sun/java.util.zip/zip
shared=$src/share/native
solaris=$staged/solaris/native
os2=$staged/os2/native
zip_src=$shared/java/util/zip

flags=(-O2 -Wall -Wno-unused -Werror=implicit-function-declaration -Zomf -fgnu89-inline
       -DOS2EMX_PLAIN_CHAR -D_LITTLE_ENDIAN -D_EMX_SOURCE -D_LARGEFILE_SOURCE -D_FILE_OFFSET_BITS=64
       "-I$staged/os2/javavm/export" "-I$src/share/javavm/export" "-I$src/windows/javavm/export"
       "-I$os2/common" "-I$shared/common" "-I$src/windows/native/common" "-I$shared/java/lang"
       "-I$shared/java/io" "-I$solaris/java/io" "-I$src/solaris/native/java/util")
cd "$out"

case ${4:-all} in all|java|zip) ;; *) exit 2 ;; esac
if [[ ${4:-all} != zip ]]; then
    java_objects=()
    java_objects_reported=()
    for obj in "$java"/obj/*.obj; do
        case ${obj##*/} in
            *[Mm][Dd].obj|Win32ErrorMode.obj|WindowsPreferences.obj|WinCAPISeedGenerator.obj|logging.obj|io_util.obj|FileInputStream.obj|RandomAccessFile.obj) ;;
            *) java_objects+=("$obj") ;;
        esac
    done
    shared_io_sources=()
    for name in io_util FileInputStream RandomAccessFile; do
        source="$staged/share/native/java/io/$name.c"
        if [[ ! -f $source ]]; then source="$shared/java/io/$name.c"; fi
        shared_io_sources+=("$source")
    done
    for source in "$os2/common/jdk_util_md.c" "$os2/java/lang/bootstrap_md.c" \
                  "$os2/java/io/FileSystem_md.c" "$os2/java/util/TimeZone_md.c" \
                  "${shared_io_sources[@]}" \
                  "$solaris"/java/io/{io_util_md,FileDescriptor_md,FileInputStream_md,FileOutputStream_md,RandomAccessFile_md}.c; do
        name=${source##*/}
        gcc "${flags[@]}" "-I$java/CClassHeaders" -c "$source" -o "${name%.c}.obj"
        java_objects_reported+=("${name%.c}.obj")
    done
    rm -f java.dll
    gcc -Zomf -Zdll -shared -o java.dll "${java_objects[@]}" "${java_objects_reported[@]}" \
        "$build/lib/jvm.lib" "$java/obj/../../../fdlibm/obj/fdlibm.lib" \
        "$java/obj/../../../verify/obj/verify.lib" case-java.def
    test -s java.dll
    echo JAVA_BUILT
fi

if [[ ${4:-all} != java ]]; then
    zip_objects=()
    for obj in "$zip"/obj/*.obj; do
        case ${obj##*/} in ZipFile.obj|zip_util.obj) ;; *) zip_objects+=("$obj") ;; esac
    done
    for name in ZipFile zip_util; do
        gcc "${flags[@]}" "-I$zip/CClassHeaders" "-I$zip_src" "-I$zip_src/zlib-1.1.3" \
            -c "$staged/share/native/java/util/zip/$name.c" -o "$name.obj"
    done
    rm -f jzip.dll
    gcc -Zomf -Zdll -shared -o jzip.dll ZipFile.obj zip_util.obj "${zip_objects[@]}" \
        "$build/lib/jvm.lib" "$build/lib/java.lib" "$zip/obj/zip.def"
    test -s jzip.dll
    echo ZIP_BUILT
fi

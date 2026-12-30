#!/usr/bin/env bash
# Link the OS/2 regular-file NIO library using GA5-compatible JNI headers.
set -eu

root=$1
staged=$2/jdk/src
out=$3
src=$root/jdk/src
build=$root/build-product-release
headers=$build/tmp/java/java.nio/nio/CClassHeaders
native=$staged/solaris/native/sun/nio/ch
flags=(-O2 -Wall -Wno-unused -Werror=implicit-function-declaration -Zomf -fgnu89-inline
       -DOS2EMX_PLAIN_CHAR -D_EMX_SOURCE -D_LARGEFILE_SOURCE -D_FILE_OFFSET_BITS=64
       "-I$headers" "-I$src/share/native/sun/nio/ch" "-I$src/solaris/native/sun/nio/ch"
       "-I$staged/os2/javavm/export" "-I$src/share/javavm/export" "-I$src/windows/javavm/export"
       "-I$src/share/native/common" "-I$src/windows/native/common")
cd "$out"
objects=()
for name in IOUtil FileDispatcher FileChannelImpl FileKey; do
    gcc "${flags[@]}" -c "$native/$name.c" -o "$name.obj"
    objects+=("$name.obj")
done
printf '%s\n' 'LIBRARY jnio INITINSTANCE TERMINSTANCE' > jnio.def
rm -f jnio.dll
gcc -Zomf -Zdll -shared -o jnio.dll "${objects[@]}" "$build/lib/java.lib" jnio.def
test -s jnio.dll
echo JNIO_BUILT

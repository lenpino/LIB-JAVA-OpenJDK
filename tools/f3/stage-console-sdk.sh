#!/usr/bin/env bash
# Stage the console SDK using an unpacked native bootstrap JRE, the native
# java.dll and launcher build, and the Java 6 SDK and FileDescriptor classes.
set -eu

image=$1
# Absolute OS/2 paths are used so the archive stays anchored after cd.
case $image in [a-zA-Z]:/*) ;; *) exit 2 ;; esac
bootstrap_jre=$2
java_dll=$3
launchers=$4
ga5_sdk=$5
descriptor_classes=$6

frozen=ae36d12580d52fffdb9853d9956976b39e73315e94832c7601ad84b264b4a7bd
test "$(sha256sum "$bootstrap_jre/bin/client/jvm.dll" | cut -d ' ' -f 1)" = "$frozen"
mkdir "$image"
mkdir "$image/bin" "$image/lib"
cp -R "$bootstrap_jre" "$image/jre"
cp "$java_dll" "$image/jre/bin/java.dll"
chmod u+w "$image/jre/lib/rt.jar"
cp "$launchers/java.exe" "$launchers/bootlog.exe" "$image/jre/bin/"
for tool in java javac jar javah javap javadoc keytool jarsigner; do
    cp "$launchers/java.exe" "$image/bin/$tool.exe"
done
cp "$ga5_sdk/lib/tools.jar" "$image/lib/"
cp "$ga5_sdk/jre/lib/"{charsets,jce,jsse}.jar "$image/jre/lib/"
cp -R "$ga5_sdk/jre/lib/security" "$ga5_sdk/jre/lib/zi" "$image/jre/lib/"
cp "$ga5_sdk/jre/lib/currency.data" "$image/jre/lib/"
(
    cd "$descriptor_classes"
    zip -q "$image/jre/lib/rt.jar" java/io/FileDescriptor.class 'java/io/FileDescriptor$1.class'
)
test "$(sha256sum "$image/jre/bin/client/jvm.dll" | cut -d ' ' -f 1)" = "$frozen"

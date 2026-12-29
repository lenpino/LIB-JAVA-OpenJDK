@echo off
rem Run from an OS/2 command session with the kit mounted, e.g. S:\F3RUN.CMD S:
if "%1" == "" goto usage
if not exist C:\F3AUDIT\NUL md C:\F3AUDIT
set LIBPATHSTRICT=T
set BEGINLIBPATH=%1\JRE\BIN;%1\JRE\BIN\CLIENT;%1\RUNTIME
set ENDLIBPATH=
set _ALT_JAVA_HOME_DIR=
set JDK_ALTERNATE_VM=
set CLASSPATH=
set JAVA_TOOL_OPTIONS=
set _JAVA_OPTIONS=
%1
cd \
ver /r > C:\F3AUDIT\ENV.LOG
type C:\CONFIG.SYS | find "LIBPATH" >> C:\F3AUDIT\ENV.LOG
echo BEGINLIBPATH=%BEGINLIBPATH% >> C:\F3AUDIT\ENV.LOG
echo ENDLIBPATH=%ENDLIBPATH% >> C:\F3AUDIT\ENV.LOG
echo LIBPATHSTRICT=%LIBPATHSTRICT% >> C:\F3AUDIT\ENV.LOG
%1\LOADJVM.EXE --require-no-odin %1\JRE\BIN\CLIENT\JVM.DLL > C:\F3AUDIT\STRICT.LOG 2>&1
if errorlevel 1 goto failed
%1\JRE\BIN\BOOTLOG.EXE -version > C:\F3AUDIT\VERSION.LOG 2>&1
if errorlevel 1 goto failed
%1\JRE\BIN\BOOTLOG.EXE -Xint -cp %1\CLASSES Hello > C:\F3AUDIT\HELLO.LOG 2>&1
if errorlevel 1 goto failed
%1\JRE\BIN\BOOTLOG.EXE -Xint -jar %1\F3HELLO.JAR > C:\F3AUDIT\JAR.LOG 2>&1
if errorlevel 1 goto failed
echo F3 STRICT BOOTSTRAP PASSED > C:\F3AUDIT\RESULT.LOG
type C:\F3AUDIT\RESULT.LOG
goto end

:usage
echo Usage: X:\F3RUN.CMD X:
goto end

:failed
echo F3 STRICT BOOTSTRAP FAILED > C:\F3AUDIT\RESULT.LOG
type C:\F3AUDIT\RESULT.LOG
:end

@echo off
rem Run with the F0 native GCC environment and JAVA6_HEADERS set.
rem Stage the launcher and the F1 module snapshot sources in the current directory.
if "%JAVA6_HEADERS%" == "" exit 2
gcc -std=gnu99 -fgnu89-inline -Wall -Wextra -Werror -O2 -Zomf -DOS2EMX_PLAIN_CHAR -I"%JAVA6_HEADERS%" -I"%JAVA6_HEADERS%/os2" java_bootstrap.c -o java.exe
if errorlevel 1 exit 1
gcc -std=gnu99 -fgnu89-inline -Wall -Wextra -Werror -O2 -Zomf -DOS2EMX_PLAIN_CHAR -I"%JAVA6_HEADERS%" -I"%JAVA6_HEADERS%/os2" -DF3_CAPTURE_MODULES java_bootstrap.c modulos-f1.c -o bootlog.exe
if errorlevel 1 exit 1
exit 0

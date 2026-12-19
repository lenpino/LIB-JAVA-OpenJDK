/* REXX. Run from the isolated directory containing LocalEnv.cmd. */
'@echo off'
'call LocalEnv.cmd'
if rc <> 0 then exit rc
'ver /r'
if rc <> 0 then exit rc
'ilink /?'
'gcc -v -std=c99 -fgnu89-inline -Wall -Wextra -Werror -O2 -Zomf hilos-tls.c modulos-f1.c -o hilostls.exe'
if rc <> 0 then exit rc
do iteration = 1 to 3
    say 'iteration='iteration
    'hilostls.exe'
    if rc <> 0 then exit rc
end
exit 0

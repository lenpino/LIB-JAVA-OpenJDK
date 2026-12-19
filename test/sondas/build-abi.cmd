/* REXX. Run from the isolated directory containing LocalEnv.cmd. */
'@echo off'
'call LocalEnv.cmd'
if rc <> 0 then exit rc
'ver /r'
if rc <> 0 then exit rc
'ilink /?'
'gcc -v -std=c99 -Wall -Wextra -Werror -O2 -Zomf -Zdll -shared f1abidll.c f1abidll.def -o f1abidll.dll'
if rc <> 0 then exit rc
'gcc -v -std=c99 -fgnu89-inline -Wall -Wextra -Werror -O2 -Zomf abi.c modulos-f1.c -o abi.exe'
if rc <> 0 then exit rc
do iteration = 1 to 3
    say 'iteration='iteration
    'abi.exe'
    if rc <> 0 then exit rc
end
exit 0

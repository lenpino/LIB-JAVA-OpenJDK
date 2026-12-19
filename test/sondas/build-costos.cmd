/* REXX. Run from the isolated directory containing LocalEnv.cmd. */
'@echo off'
'call LocalEnv.cmd'
if rc <> 0 then exit rc
'ver /r'
if rc <> 0 then exit rc
'ilink /?'
'gcc -v -std=c99 -Wall -Wextra -Werror -O2 -Zomf costos.c -o costos.exe'
if rc <> 0 then exit rc
'costos.exe'
exit rc

/* REXX. Run from the isolated directory containing LocalEnv.cmd. */
'@echo off'
parse upper arg group
select
    when group = '' then scenarios = 'placement exact write read'
    when group = 'ORDINARY' then scenarios = 'placement exact'
    otherwise do
        say 'Usage: build-memoria.cmd [ordinary]'
        exit 2
    end
end
'call LocalEnv.cmd'
if rc <> 0 then exit rc
'ver /r'
if rc <> 0 then exit rc
'ilink /?'
/* ILINK displays its version and exits nonzero when called without objects. */
'gcc -v -std=c99 -fgnu89-inline -Wall -Wextra -Werror -O2 -Zomf memoria.c modulos-f1.c -o memoria.exe'
if rc <> 0 then exit rc
'gcc -v -std=c99 -fgnu89-inline -Wall -Wextra -Werror -O2 -Zomf memcasos.c modulos-f1.c -o memcasos.exe'
if rc <> 0 then exit rc
status = 0
do iteration = 1 to 3
    say 'iteration='iteration
    'memoria.exe'
    if rc <> 0 then status = rc
    do index = 1 to words(scenarios)
        scenario = word(scenarios, index)
        'memcasos.exe' scenario
        say 'scenario='scenario 'rc='rc
        if rc <> 0 then status = rc
    end
end
exit status

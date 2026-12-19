/* REXX. Run from the isolated directory containing LocalEnv.cmd. */
'@echo off'
parse upper arg group
select
    when group = '' then scenarios = 'chain thread guard stack-control unhandled stack'
    when group = 'ROUTINE' then scenarios = 'chain thread stack-control'
    when group = 'GUARD' then scenarios = 'guard'
    when group = 'UNHANDLED' then scenarios = 'unhandled'
    when group = 'STACK' then scenarios = 'stack-control stack'
    otherwise do
        say 'Usage: build-excepciones.cmd [routine|guard|unhandled|stack]'
        exit 2
    end
end
'call LocalEnv.cmd'
if rc <> 0 then exit rc
'ver /r'
if rc <> 0 then exit rc
'ilink /?'
'gcc -v -std=c99 -Wall -Wextra -Werror -O2 -Zomf excepciones.c -o except.exe'
if rc <> 0 then exit rc
status = 0
do iteration = 1 to 3
    say 'iteration='iteration
    do index = 1 to words(scenarios)
        scenario = word(scenarios, index)
        'except.exe' scenario
        say 'scenario='scenario 'rc='rc
        if rc <> 0 then status = rc
    end
end
exit status

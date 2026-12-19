/* Execute from the exported source root in a fresh CMD.EXE process. */
parse upper arg phase extra
if (phase <> 'SANITY' & phase <> 'ALL') | extra <> '' then do
    say 'Usage: tools\f0\build.cmd sanity|all'
    exit 2
end
if stream('LocalEnv.cmd', 'C', 'QUERY EXISTS') = '' then do
    say 'LocalEnv.cmd is required'
    exit 2
end
target = translate(phase, xrange('a','z'), xrange('A','Z'))
logfile = 'build.log'
if phase = 'SANITY' then logfile = 'sanity.log'
start = time('N')
call time 'R'
call value 'OPENJDK_ENV_CMD_DONE', '', 'OS2ENVIRONMENT'
call value 'SE_CMD_RUNNING', '', 'OS2ENVIRONMENT'
call value 'SE_CMD_ARGS', '-R make -C openjdk 'target, 'OS2ENVIRONMENT'
address CMD 'call env.cmd'
if rc <> 0 then exit rc
/* Reconstruct the command to keep make's status even if LocalEnv enables tee. */
address CMD 'make -C openjdk' target '>'logfile '2>&1'
buildrc = rc
say date('S') start 'make' target 'elapsed_seconds='time('E') 'rc='buildrc
exit buildrc

set pagination off
set confirm off
set debuginfod enabled off
set print thread-events off
set disable-randomization on
handle SIGSEGV nostop noprint pass
handle SIGTRAP nostop noprint nopass
handle SIGBUS nostop noprint pass
handle SIGABRT stop print nopass
handle SIGILL stop print nopass
break *0x555557fa9420
commands
silent
printf "=== UNREACHABLE HIT pc=%p ===\n", $pc
bt 12
continue
end
run
echo \n=== STOPPED ===\n
bt 12

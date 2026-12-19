string(RANDOM LENGTH 24 run)
execute_process(COMMAND "${PROGRAM}" "n5-${run}" COMMAND_ERROR_IS_FATAL ANY)
